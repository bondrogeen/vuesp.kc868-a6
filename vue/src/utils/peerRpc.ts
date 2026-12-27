// Studio client for GET /api/peer/rpc?peer=<id>&cmd=events.list[&page=].
// The device sends the request over discovery UDP on demand and answers later
// with a small JSON envelope. Pagination is collected here into one event map.
import type { TRemoteEvents } from 'vuesp-components/script/core';

export const PEER_RPC_PATH = '/api/peer/rpc';
export const PEER_EVENTS_COMMAND = 'events.list';
export const PEER_RPC_CACHE_TTL_MS = 15000;
export const PEER_RPC_REQUEST_TIMEOUT_MS = 2500;
const PEER_EVENTS_MAX_PAGES = 16;

export interface IPeerRpcOkPayload {
  readonly state: true;
  readonly status: 'ok';
  readonly more: boolean;
  readonly nextPage?: number;
  readonly payload: string;
}

export interface IPeerRpcErrPayload {
  readonly state: false;
  readonly status: 'err';
  readonly code: string;
  readonly text?: string;
}

export interface IPeerRpcHttpErrorPayload {
  readonly state: false;
  readonly error: string;
}

export type TPeerRpcPayload =
  | IPeerRpcOkPayload
  | IPeerRpcErrPayload
  | IPeerRpcHttpErrorPayload;

export interface IPeerRpcClientOptions {
  readonly fetchImpl?: typeof fetch;
  readonly now?: () => number;
  readonly cacheTtlMs?: number;
  readonly timeoutMs?: number;
}

export interface IPeerRpcFetchOptions {
  readonly force?: boolean;
}

export interface IPeerRpcClient {
  queryPage(peerId: number, cmd: string, page?: number): Promise<IPeerRpcOkPayload>;
  fetchEventsList(peerId: number, options?: IPeerRpcFetchOptions): Promise<TRemoteEvents>;
  getCachedEventsList(peerId: number): TRemoteEvents | null;
  clearCache(): void;
}

export class PeerRpcError extends Error {
  readonly code: string;
  readonly status: number;

  constructor(message: string, code: string, status = 0) {
    super(message);
    this.name = 'PeerRpcError';
    this.code = code;
    this.status = status;
  }
}

const HTTP_ERROR_MESSAGES: Readonly<Record<string, string>> = {
  offline: 'Device is offline',
  timeout: 'Peer did not respond',
  busy: 'Peer RPC is busy',
  peer: 'Peer not found',
  cmd: 'Command is not allowed',
  request: 'Invalid RPC request',
  send: 'Failed to send RPC request',
};

const RPC_ERROR_MESSAGES: Readonly<Record<string, string>> = {
  badreq: 'Invalid RPC request',
  unknown: 'Unknown command',
  range: 'Page out of range',
  rate: 'Too many requests',
  toolarge: 'Request too large',
};

const peerErrorMessage = (code: string, fallback?: string): string => {
  if (fallback) return fallback;
  return HTTP_ERROR_MESSAGES[code] ?? `Peer RPC failed: ${code}`;
};

const rpcErrorMessage = (code: string, text?: string): string => {
  if (text) return text;
  return RPC_ERROR_MESSAGES[code] ?? `Peer RPC error: ${code}`;
};

const assertPeerId = (peerId: number): void => {
  if (!Number.isInteger(peerId) || peerId <= 0 || peerId > 0xfffffffe) {
    throw new PeerRpcError('Invalid peer id', 'peer');
  }
};

export const peerRpcUrl = (peerId: number, cmd: string, page?: number): string => {
  assertPeerId(peerId);
  const params = new URLSearchParams();
  params.set('peer', String(peerId));
  params.set('cmd', cmd);
  if (page !== undefined) params.set('page', String(page));
  return `${PEER_RPC_PATH}?${params.toString()}`;
};

export const parseEventsListPayload = (payload: string): Record<string, string[]> => {
  const events: Record<string, string[]> = {};
  for (const rawLine of payload.split('\n')) {
    const line = rawLine.trim();
    if (!line) continue;
    const body = line.startsWith('+') ? line.slice(1) : line;
    const separator = body.indexOf(':');
    const name = (separator < 0 ? body : body.slice(0, separator)).trim();
    if (!name) continue;
    const args =
      separator < 0
        ? []
        : body
            .slice(separator + 1)
            .split(',')
            .map((item) => item.trim())
            .filter(Boolean);
    events[name] = args;
  }
  return events;
};

const isRecord = (value: unknown): value is Record<string, unknown> =>
  typeof value === 'object' && value !== null;

const parseJson = async (response: Response): Promise<unknown> => {
  const contentType = response.headers.get('content-type') ?? '';
  if (!contentType.includes('application/json')) return null;
  try {
    return await response.json();
  } catch {
    return null;
  }
};

const isOkPayload = (value: unknown): value is IPeerRpcOkPayload =>
  isRecord(value) &&
  value.state === true &&
  value.status === 'ok' &&
  typeof value.payload === 'string';

const isErrPayload = (value: unknown): value is IPeerRpcErrPayload =>
  isRecord(value) &&
  value.state === false &&
  value.status === 'err' &&
  typeof value.code === 'string';

const isTimeoutError = (error: unknown): boolean =>
  error instanceof Error && (error.name === 'AbortError' || error.name === 'TimeoutError');

export const createPeerRpcClient = (options: IPeerRpcClientOptions = {}): IPeerRpcClient => {
  const fetchImpl: typeof fetch =
    options.fetchImpl ?? ((input, init) => globalThis.fetch(input, init));
  const now = options.now ?? Date.now;
  const cacheTtlMs = options.cacheTtlMs ?? PEER_RPC_CACHE_TTL_MS;
  const timeoutMs = options.timeoutMs ?? PEER_RPC_REQUEST_TIMEOUT_MS;
  const cache = new Map<string, { expiresAt: number; value: TRemoteEvents }>();

  const queryPage = async (
    peerId: number,
    cmd: string,
    page?: number,
  ): Promise<IPeerRpcOkPayload> => {
    const url = peerRpcUrl(peerId, cmd, page);
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), timeoutMs);
    let response: Response;
    try {
      response = await fetchImpl(url, { signal: controller.signal });
    } catch (error) {
      if (isTimeoutError(error)) {
        throw new PeerRpcError(peerErrorMessage('timeout'), 'timeout');
      }
      throw new PeerRpcError(peerErrorMessage('offline'), 'offline');
    } finally {
      clearTimeout(timer);
    }

    const data = await parseJson(response);
    if (!response.ok) {
      const token =
        isRecord(data) && typeof data.error === 'string'
          ? data.error
          : `HTTP ${response.status}`;
      const message =
        isRecord(data) && typeof data.error === 'string'
          ? peerErrorMessage(data.error)
          : `HTTP ${response.status}`;
      throw new PeerRpcError(message, token, response.status);
    }
    if (isOkPayload(data)) return data;
    if (isErrPayload(data)) {
      throw new PeerRpcError(rpcErrorMessage(data.code, data.text), data.code, response.status);
    }
    if (isRecord(data) && typeof data.error === 'string') {
      throw new PeerRpcError(peerErrorMessage(data.error), data.error, response.status);
    }
    throw new PeerRpcError('Invalid RPC response', 'protocol', response.status);
  };

  const fetchEventsList = async (
    peerId: number,
    fetchOptions: IPeerRpcFetchOptions = {},
  ): Promise<TRemoteEvents> => {
    assertPeerId(peerId);
    const key = `${peerId}:${PEER_EVENTS_COMMAND}`;
    if (!fetchOptions.force) {
      const cached = cache.get(key);
      if (cached && cached.expiresAt > now()) return cached.value;
      if (cached) cache.delete(key);
    }

    const events: Record<string, readonly string[]> = {};
    const visited = new Set<number>();
    let page: number | undefined;
    for (let index = 0; index < PEER_EVENTS_MAX_PAGES; index++) {
      const reply = await queryPage(peerId, PEER_EVENTS_COMMAND, page);
      Object.assign(events, parseEventsListPayload(reply.payload));
      if (!reply.more) {
        cache.set(key, { expiresAt: now() + cacheTtlMs, value: events });
        return events;
      }
      const nextPage = reply.nextPage;
      if (
        nextPage === undefined ||
        !Number.isInteger(nextPage) ||
        nextPage < 0 ||
        visited.has(nextPage)
      ) {
        throw new PeerRpcError('Invalid RPC page sequence', 'protocol');
      }
      visited.add(nextPage);
      page = nextPage;
    }
    throw new PeerRpcError('Too many RPC pages', 'protocol');
  };

  const getCachedEventsList = (peerId: number): TRemoteEvents | null => {
    const key = `${peerId}:${PEER_EVENTS_COMMAND}`;
    const cached = cache.get(key);
    if (!cached) return null;
    if (cached.expiresAt <= now()) {
      cache.delete(key);
      return null;
    }
    return cached.value;
  };

  const clearCache = (): void => {
    cache.clear();
  };

  return { queryPage, fetchEventsList, getCachedEventsList, clearCache };
};

const defaultClient = createPeerRpcClient();

export const queryPeerRpcPage = (peerId: number, cmd: string, page?: number) =>
  defaultClient.queryPage(peerId, cmd, page);

export const fetchPeerEventsList = (peerId: number, options?: IPeerRpcFetchOptions) =>
  defaultClient.fetchEventsList(peerId, options);

export const getCachedPeerEventsList = (peerId: number) =>
  defaultClient.getCachedEventsList(peerId);

export const clearPeerRpcCache = (): void => defaultClient.clearCache();
