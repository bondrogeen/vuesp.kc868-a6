import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { registerHooks } from 'node:module';
import { fileURLToPath, pathToFileURL } from 'node:url';

import Queue from '../assets/js/queue.ts';
import type { TMessage } from '../generated/protocol.ts';
import type { IDeviceTransport } from '../device/transport/types.ts';

const here = path.dirname(fileURLToPath(import.meta.url));
const srcRoot = path.resolve(here, '..');
const projectRoot = path.resolve(srcRoot, '..');

const fileCandidate = (target: string): string | null => {
  if (fs.existsSync(target) && fs.statSync(target).isFile()) return target;
  if (fs.existsSync(`${target}.ts`)) return `${target}.ts`;
  const index = path.join(target, 'index.ts');
  return fs.existsSync(index) ? index : null;
};

const insideSrc = (url?: string): boolean => Boolean(url && url.startsWith(pathToFileURL(srcRoot).href));

/**
 * Vite resolves the `@/` alias and extensionless imports, while Node's native
 * type stripping does not. The store modules are therefore loaded through a
 * small resolver that only rewrites paths inside `src/`.
 */
registerHooks({
  resolve(specifier, context, nextResolve) {
    const base = specifier.startsWith('@/')
      ? path.join(srcRoot, specifier.slice(2))
      : specifier.startsWith('.') && insideSrc(context.parentURL)
        ? fileURLToPath(new URL(specifier, context.parentURL))
        : null;
    if (base) {
      const resolved = fileCandidate(base);
      if (resolved) return { url: pathToFileURL(resolved).href, shortCircuit: true };
    }
    return nextResolve(specifier, context);
  },
});

const { createPinia, setActivePinia } = await import('pinia');
setActivePinia(createPinia());

const { struct } = await import('../assets/js/index.ts');
const { KEY } = await import('../generated/protocol.ts');
const { useWebSocketStore } = await import('./WebSocketStore.ts');
const { useWebSocket, resetDeviceClient } = await import('./WebSocket.ts');
const { reconnectDelay } = await import('../composables/useSocket.ts');
const { registerDeviceTransport, resetDeviceTransport } = await import('../device/transport/registry.ts');

const schema = JSON.parse(fs.readFileSync(path.join(projectRoot, 'public/default.json'), 'utf8')) as {
  struct: Parameters<typeof struct.init>[0];
};
struct.init(schema.struct);

test.afterEach(() => {
  resetDeviceClient();
  resetDeviceTransport();
});

const message = (key: number, object: object): TMessage => ({ key, object }) as unknown as TMessage;

interface IFakeTransport extends IDeviceTransport {
  state: 'idle' | 'connecting' | 'open' | 'closed';
  readonly isOpen: boolean;
  sent: ArrayBuffer[];
  connect(): void;
  disconnect(): void;
  send(frame: ArrayBuffer): void;
  subscribe(): () => void;
  onOpen(): () => void;
  onClose(): () => void;
  onError(): () => void;
  onStateChange(): () => void;
}

const fakeTransport = (state: IFakeTransport['state'] = 'open'): IFakeTransport => {
  const transport: IFakeTransport = {
    state,
    get isOpen() {
      return this.state === 'open';
    },
    sent: [],
    connect() {
      this.state = 'open';
    },
    disconnect() {
      this.state = 'closed';
    },
    send(frame: ArrayBuffer) {
      this.sent.push(frame);
    },
    subscribe() {
      return () => {};
    },
    onOpen() {
      return () => {};
    },
    onClose() {
      return () => {};
    },
    onError() {
      return () => {};
    },
    onStateChange() {
      return () => {};
    },
  };
  return transport;
};

test('struct encodes and decodes protocol frames', () => {
  const buffer = struct.set(KEY.INFO, { id: 42 });
  assert.ok(buffer instanceof ArrayBuffer);

  const decoded = struct.get(buffer);
  assert.equal(decoded?.key, KEY.INFO);
  assert.equal((decoded?.object as { id: number }).id, 42);
});

test('struct encodes and decodes shared script variables', () => {
  const buffer = struct.set(KEY.VARS, {
    command: 2,
    u0: 42,
    i0: -5,
    f0: 1.5,
    s0: 'hello',
    s1: 'world',
  });
  const decoded = struct.get(buffer);
  assert.equal(decoded?.key, KEY.VARS);
  const vars = decoded?.object as Record<string, unknown>;
  assert.equal(vars.command, 2);
  assert.equal(vars.u0, 42);
  assert.equal(vars.i0, -5);
  assert.equal(vars.f0, 1.5);
  assert.equal(vars.s0, 'hello');
  assert.equal(vars.s1, 'world');
});

test('struct rejects truncated and unknown frames', () => {
  // Mirrors the protocol dispatcher: a web build paired with older
  // firmware must ignore frames it cannot decode instead of crashing.
  assert.throws(() => struct.get(new Uint8Array([KEY.INFO]).buffer));
  assert.throws(() => struct.get(new Uint8Array([250]).buffer));
});

test('reconnectDelay backs off exponentially and caps at 30s', () => {
  assert.equal(reconnectDelay(0), 1000);
  assert.equal(reconnectDelay(1), 2000);
  assert.equal(reconnectDelay(4), 16000);
  assert.equal(reconnectDelay(5), 30000);
  assert.equal(reconnectDelay(50), 30000);
});

test('Queue rate-limits outbound frames instead of buffering until OPEN', async () => {
  const calls: number[] = [];
  const started = Date.now();
  const queue = new Queue<number>(30, (value) => calls.push(value));

  queue.add(1);
  queue.add(2);
  queue.add(3);
  // The first frame goes out immediately, the rest are spaced by the interval.
  assert.deepEqual(calls, [1]);

  await new Promise((resolve) => setTimeout(resolve, 120));
  assert.deepEqual(calls, [1, 2, 3]);
  assert.ok(Date.now() - started >= 60);
});

test('WebSocket.onSend writes one encoded frame to an open transport', () => {
  const transport = fakeTransport('open');
  resetDeviceClient();
  registerDeviceTransport(() => transport as IDeviceTransport);
  const store = useWebSocket();
  store.$reset();
  store.connectionState = 'connected';
  store.pingDevice = 1;
  store.pingClient = 2;

  store.onSend(KEY.INFO);

  assert.equal(transport.sent.length, 1);
  // A key-only frame is a request: one byte with the protocol index.
  assert.equal(transport.sent[0].byteLength, 1);
  assert.equal(new DataView(transport.sent[0]).getUint8(0), KEY.INFO);
});

test('WebSocket.onSend skips a closed transport and a stale connection', () => {
  const transport = fakeTransport('closed');
  resetDeviceClient();
  registerDeviceTransport(() => transport as IDeviceTransport);
  const store = useWebSocket();
  store.$reset();

  store.onSend(KEY.INFO);
  assert.equal(transport.sent.length, 0);

  transport.state = 'open';
  store.connectionState = 'connected';
  store.pingDevice = 0;
  store.pingClient = 60000; // a minute without a pong counts as disconnected
  store.onSend(KEY.INFO);
  assert.equal(transport.sent.length, 0);
});

test('WebSocket connection state drives isConnect immediately on close and error', () => {
  const store = useWebSocket();
  store.$reset();
  assert.equal(store.connectionState, 'idle');
  assert.equal(store.isConnect, false);

  store.onConnecting();
  assert.equal(store.connectionState, 'connecting');
  assert.equal(store.isConnect, false);

  store.onopen();
  assert.equal(store.connectionState, 'connected');
  assert.equal(store.isConnect, true);

  store.onclose({});
  assert.equal(store.connectionState, 'disconnected');
  assert.equal(store.isConnect, false);

  store.onopen();
  store.onerror({});
  assert.equal(store.connectionState, 'disconnected');
  assert.equal(store.isConnect, false);
});

test('WebSocket stale state follows missed device activity and reconnects explicitly', () => {
  const store = useWebSocket();
  store.$reset();
  store.onopen();
  store.pingDevice = 0;
  store.pingClient = 30000;

  assert.equal(store.isStale, true);
  assert.equal(store.isConnect, false);

  store.onStale();
  assert.equal(store.connectionState, 'stale');
  assert.equal(store.isConnect, false);

  store.onReconnecting();
  assert.equal(store.connectionState, 'reconnecting');
  assert.equal(store.isConnect, false);
});

test('WebSocketStore.onMessage applies the expected state slice for each key', () => {
  const store = useWebSocketStore();
  store.$reset();

  store.onMessage(message(KEY.SETTINGS, { wifiSsid: 'lab' }));
  assert.equal(store.settings.wifiSsid, 'lab');

  store.onMessage(message(KEY.PORT, { gpio: 5, value: 1 }));
  assert.equal(store.main.ports['5'].value, 1);

  store.onMessage(message(KEY.MODBUSBANK, { start: 10, count: 2, quality: 1, cells: [7, 8] }));
  assert.equal(store.main.bank[10], 7);
  assert.equal(store.main.bank[11], 8);

  store.onMessage(message(KEY.MESSAGE, { type: 2, index: 3, text: 'hello' }));
  assert.equal(store.message.text, 'hello');
  assert.equal(store.main.slots[3].text, 'hello');

  store.onMessage(message(KEY.INFO, { id: 99 }));
  assert.equal(store.main.info.id, 99);
});

test('WebSocketStore stores I2C frames in main.i2c', () => {
  const store = useWebSocketStore();
  store.$reset();

  store.onMessage(
    message(KEY.I2C, {
      command: 8,
      status: 0,
      address: 0,
      reg: 0,
      flags: 0,
      length: 2,
      reserved: 0,
      elapsed: 12,
      data: [0x18, 0x20],
    }),
  );

  assert.equal(store.main.i2c.command, 8);
  assert.equal(store.main.i2c.status, 0);
  assert.equal(store.main.i2c.elapsed, 12);
  assert.deepEqual(store.main.i2c.data.slice(0, store.main.i2c.length), [0x18, 0x20]);
});

test('WebSocketStore stores KEY.VARS separately from Modbus vars', () => {
  const store = useWebSocketStore();
  store.$reset();
  const modbusVars = store.main.vars;

  store.onMessage(
    message(KEY.VARS, {
      command: 0,
      u0: 42,
      i0: -5,
      f0: 1.5,
      s0: 'ok',
      s1: 'bye',
    }),
  );

  assert.equal(store.main.vars, modbusVars);
  assert.equal(store.main.scriptVars.u0, 42);
  assert.equal(store.main.scriptVars.i0, -5);
  assert.equal(store.main.scriptVars.f0, 1.5);
  assert.equal(store.main.scriptVars.s0, 'ok');
  assert.equal(store.main.scriptVars.s1, 'bye');
});

test('WebSocketStore.onMessage tolerates keys outside the store switch', () => {
  const store = useWebSocketStore();
  store.$reset();
  const before = store.main.info.id;

  assert.doesNotThrow(() => {
    store.onMessage(message(KEY.SCRIPTSTATUS, { requestId: 1, result: 0 }));
    store.onMessage(message(KEY.FILES, { count: 0 }));
    store.onMessage(message(KEY.SCAN, {}));
  });
  assert.equal(store.main.info.id, before);
});

test('WebSocketStore.subscribe delivers raw messages until unsubscribed', () => {
  const store = useWebSocketStore();
  store.$reset();
  const received: TMessage[] = [];
  const unsubscribe = store.subscribe((value) => received.push(value));

  const status = message(KEY.SCRIPTSTATUS, { requestId: 1, result: 0 });
  store.onMessage(status);
  store.onMessage(message(KEY.FILES, { count: 0 }));
  store.onMessage(message(KEY.SCAN, {}));

  assert.equal(received.length, 3);
  // Consumers get the decoded frame untouched, including keys the store ignores.
  assert.equal(received[0], status);
  assert.equal(received[1].key, KEY.FILES);
  assert.equal(received[2].key, KEY.SCAN);

  unsubscribe();
  store.onMessage(message(KEY.SCRIPTSTATUS, { requestId: 2, result: 0 }));
  assert.equal(received.length, 3);
});
