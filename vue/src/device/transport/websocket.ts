import type { IDeviceTransport, ITransportCloseEvent, ITransportErrorEvent, TDeviceFrameHandler, TTransportState } from './types';
import { SubscriptionSet } from './subscriptions';

export const DEVICE_SOCKET_URL = '/esp';

/**
 * Native WebSocket transport for `/esp`.
 *
 * Reconnect, ping and watchdog logic lives in `useSocket`; this class only
 * opens one socket per `connect()` call and exposes its lifecycle as events.
 * An explicit `disconnect()` closes the socket without emitting `onClose`, so
 * the caller's own reconnect logic can't react to a close it requested.
 */
export class WebSocketTransport implements IDeviceTransport {
  private readonly url: string;
  private socket: WebSocket | null = null;
  private currentState: TTransportState = 'idle';
  private readonly frames = new SubscriptionSet<[ArrayBuffer]>();
  private readonly opens = new SubscriptionSet<[]>();
  private readonly closes = new SubscriptionSet<[ITransportCloseEvent]>();
  private readonly errors = new SubscriptionSet<[ITransportErrorEvent]>();
  private readonly states = new SubscriptionSet<[TTransportState]>();

  constructor(url: string = DEVICE_SOCKET_URL) {
    this.url = url;
  }

  get state(): TTransportState {
    return this.currentState;
  }

  get isOpen(): boolean {
    return this.currentState === 'open';
  }

  connect(): void {
    if (this.currentState === 'connecting' || this.currentState === 'open') return;

    this.setState('connecting');

    const instance = new WebSocket(this.url);
    instance.binaryType = 'arraybuffer';
    this.socket = instance;

    instance.onopen = () => {
      if (this.socket !== instance) return;
      this.setState('open');
      this.opens.emit();
    };

    instance.onmessage = (event: MessageEvent) => {
      if (this.socket !== instance) return;
      if (event.data instanceof ArrayBuffer) this.frames.emit(event.data);
    };

    instance.onclose = (event: CloseEvent) => {
      if (this.socket !== instance) return;
      this.socket = null;
      this.setState('closed');
      this.closes.emit(this.toCloseEvent(event));
    };

    instance.onerror = (event: Event) => {
      if (this.socket !== instance) return;
      this.errors.emit({ error: event });
    };
  }

  disconnect(code = 1000, reason = ''): void {
    const instance = this.socket;
    this.socket = null;
    this.setState('closed');
    instance?.close(code, reason);
  }

  send(frame: ArrayBuffer): void {
    if (this.currentState !== 'open' || !this.socket) return;
    this.socket.send(frame);
  }

  subscribe(handler: TDeviceFrameHandler): () => void {
    return this.frames.add(handler);
  }

  onOpen(listener: () => void): () => void {
    return this.opens.add(listener);
  }

  onClose(listener: (event: ITransportCloseEvent) => void): () => void {
    return this.closes.add(listener);
  }

  onError(listener: (event: ITransportErrorEvent) => void): () => void {
    return this.errors.add(listener);
  }

  onStateChange(listener: (state: TTransportState) => void): () => void {
    return this.states.add(listener);
  }

  private setState(state: TTransportState): void {
    if (this.currentState === state) return;
    this.currentState = state;
    this.states.emit(state);
  }

  private toCloseEvent(event: CloseEvent): ITransportCloseEvent {
    return {
      code: typeof event?.code === 'number' ? event.code : 1000,
      reason: typeof event?.reason === 'string' ? event.reason : '',
      wasClean: Boolean(event?.wasClean),
    };
  }
}
