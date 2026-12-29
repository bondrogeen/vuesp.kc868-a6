import test, { type TestContext } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { registerHooks } from 'node:module';
import { fileURLToPath, pathToFileURL } from 'node:url';

import { createRenderer, type Ref } from 'vue';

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
 * type stripping does not. The composable and store modules are therefore
 * loaded through the same small resolver used by WebSocket.test.ts.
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
const { useWebSocket, CONNECTION_STALE_MS, resetDeviceClient, getDeviceClient } = await import('./WebSocket.ts');
const { useSocket } = await import('../composables/useSocket.ts');
const { resetDeviceTransport } = await import('../device/transport/registry.ts');

const schema = JSON.parse(fs.readFileSync(path.join(projectRoot, 'public/default.json'), 'utf8')) as {
  struct: Parameters<typeof struct.init>[0];
};
struct.init(schema.struct);

interface ICloseCall {
  code?: number;
  reason?: string;
}

class FakeWebSocket {
  static readonly CONNECTING = 0;
  static readonly OPEN = 1;
  static readonly CLOSING = 2;
  static readonly CLOSED = 3;
  static instances: FakeWebSocket[] = [];

  readonly url: string;
  readyState = FakeWebSocket.CONNECTING;
  binaryType = 'blob';
  sent: ArrayBuffer[] = [];
  closeCalls: ICloseCall[] = [];
  onopen: ((event: Event) => void) | null = null;
  onmessage: ((event: MessageEvent) => void) | null = null;
  onclose: ((event: CloseEvent) => void) | null = null;
  onerror: ((event: Event) => void) | null = null;

  constructor(url: string) {
    this.url = url;
    FakeWebSocket.instances.push(this);
  }

  send(data: ArrayBuffer) {
    this.sent.push(data);
  }

  close(code?: number, reason?: string) {
    this.readyState = FakeWebSocket.CLOSED;
    this.closeCalls.push({ code, reason });
  }

  open() {
    this.readyState = FakeWebSocket.OPEN;
    this.onopen?.(new Event('open'));
  }

  emitClose(code: number) {
    this.readyState = FakeWebSocket.CLOSED;
    this.onclose?.({ code } as CloseEvent);
  }

  emitError() {
    this.onerror?.(new Event('error'));
  }
}

const realWebSocket = globalThis.WebSocket;

const renderer = createRenderer({
  patchProp() {},
  insert() {},
  remove() {},
  createElement() {
    return {};
  },
  createText() {
    return {};
  },
  createComment() {
    return {};
  },
  setText() {},
  setElementText() {},
  parentNode() {
    return null;
  },
  nextSibling() {
    return null;
  },
});

const mountSocket = (composable: () => { isConnect: Ref<boolean> }) => {
  let api: { isConnect: Ref<boolean> } | null = null;
  const app = renderer.createApp({
    setup() {
      api = composable();
      return () => null;
    },
  });
  app.mount({});
  return {
    api: api as unknown as { isConnect: Ref<boolean> },
    unmount: () => app.unmount(),
  };
};

const setup = (t: TestContext) => {
  FakeWebSocket.instances = [];
  resetDeviceClient();
  resetDeviceTransport();
  const store = useWebSocket();
  store.$reset();
  globalThis.WebSocket = FakeWebSocket as unknown as typeof WebSocket;

  t.mock.timers.enable({ apis: ['setTimeout', 'setInterval', 'Date'] });
  t.after(() => {
    globalThis.WebSocket = realWebSocket;
    t.mock.timers.reset();
    resetDeviceClient();
    resetDeviceTransport();
    store.$reset();
  });

  const mounted = mountSocket(useSocket);
  return { store, mounted };
};

const collectStates = (store: ReturnType<typeof useWebSocket>): string[] => {
  const states: string[] = [];
  store.$subscribe(
    (_mutation, state) => {
      states.push(state.connectionState);
    },
    { flush: 'sync' },
  );
  return states;
};

test('useSocket: initial connect goes connecting -> connected and exposes isConnect', (t) => {
  const { store, mounted } = setup(t);

  assert.equal(store.connectionState, 'idle');
  assert.equal(mounted.api.isConnect.value, false);

  t.mock.timers.tick(99);
  assert.equal(FakeWebSocket.instances.length, 0);
  assert.equal(store.connectionState, 'idle');

  t.mock.timers.tick(1);
  assert.equal(FakeWebSocket.instances.length, 1);
  const ws = FakeWebSocket.instances[0];
  assert.equal(ws.url, '/esp');
  assert.equal(ws.binaryType, 'arraybuffer');
  assert.equal(store.connectionState, 'connecting');
  assert.equal(mounted.api.isConnect.value, false);
  assert.equal(getDeviceClient().state, 'connecting');

  ws.open();
  assert.equal(store.connectionState, 'connected');
  assert.equal(mounted.api.isConnect.value, true);
  assert.ok(ws.sent.length > 0, 'onopen should send the initial INFO/VARS frames');

  mounted.unmount();
  assert.equal(store.connectionState, 'disconnected');
  assert.equal(mounted.api.isConnect.value, false);
});

test('useSocket: onclose disconnects and reconnects with exponential backoff', (t) => {
  const { store, mounted } = setup(t);
  t.mock.timers.tick(100);
  const first = FakeWebSocket.instances[0];
  first.open();
  assert.equal(store.isConnect, true);

  const states = collectStates(store);

  first.emitClose(1006);
  assert.equal(store.isConnect, false);
  assert.equal(mounted.api.isConnect.value, false);
  assert.ok(states.includes('disconnected'), 'onclose must pass through disconnected');
  assert.equal(store.connectionState, 'reconnecting');

  // First retry waits 1s.
  t.mock.timers.tick(999);
  assert.equal(FakeWebSocket.instances.length, 1);
  t.mock.timers.tick(1);
  assert.equal(FakeWebSocket.instances.length, 2);
  assert.equal(store.connectionState, 'reconnecting');

  // Closing before the socket opens doubles the delay to 2s.
  const second = FakeWebSocket.instances[1];
  second.emitClose(1006);
  t.mock.timers.tick(1999);
  assert.equal(FakeWebSocket.instances.length, 2);
  t.mock.timers.tick(1);
  assert.equal(FakeWebSocket.instances.length, 3);

  // A successful open resets the backoff to 1s.
  const third = FakeWebSocket.instances[2];
  third.open();
  assert.equal(store.connectionState, 'connected');
  assert.equal(store.isConnect, true);

  third.emitClose(1006);
  t.mock.timers.tick(999);
  assert.equal(FakeWebSocket.instances.length, 3);
  t.mock.timers.tick(1);
  assert.equal(FakeWebSocket.instances.length, 4);

  mounted.unmount();
});

test('useSocket: onerror disconnects without reconnect, non-1000 close reconnects, 1000 close does not', (t) => {
  const { store, mounted } = setup(t);
  t.mock.timers.tick(100);
  let ws = FakeWebSocket.instances[0];
  ws.open();
  assert.equal(store.isConnect, true);

  ws.emitError();
  assert.equal(store.connectionState, 'disconnected');
  assert.equal(store.isConnect, false);
  assert.equal(mounted.api.isConnect.value, false);

  t.mock.timers.tick(5000);
  assert.equal(FakeWebSocket.instances.length, 1, 'onerror alone must not schedule a reconnect');

  // An abnormal close still triggers the reconnect path.
  ws.emitClose(1006);
  assert.equal(store.connectionState, 'reconnecting');
  t.mock.timers.tick(1000);
  assert.equal(FakeWebSocket.instances.length, 2);

  ws = FakeWebSocket.instances[1];
  ws.open();
  assert.equal(store.isConnect, true);

  // A clean close with code 1000 is final and must not reconnect.
  ws.emitClose(1000);
  assert.equal(store.connectionState, 'disconnected');
  assert.equal(store.isConnect, false);
  t.mock.timers.tick(60000);
  assert.equal(FakeWebSocket.instances.length, 2);

  mounted.unmount();
});

test('useSocket: stale watchdog closes with 4000 and reconnects exactly once', (t) => {
  const { store, mounted } = setup(t);
  t.mock.timers.tick(100);
  const first = FakeWebSocket.instances[0];
  first.open();
  assert.equal(store.isConnect, true);

  const states = collectStates(store);

  // No device messages for 29s: the connection is still considered fresh.
  t.mock.timers.tick(CONNECTION_STALE_MS - 1000);
  assert.equal(first.closeCalls.length, 0);
  assert.equal(FakeWebSocket.instances.length, 1);

  // Crossing the stale threshold forces a close with the stale code.
  t.mock.timers.tick(2000);
  assert.equal(first.closeCalls.length, 1);
  assert.deepEqual(first.closeCalls[0], { code: 4000, reason: 'stale' });
  assert.ok(states.includes('stale'));
  assert.equal(store.isConnect, false);
  assert.equal(getDeviceClient().isOpen, false);

  // The stale socket's asynchronous onclose must be ignored.
  first.emitClose(4000);
  assert.notEqual(store.connectionState, 'disconnected');

  // Reconnect is scheduled once with the initial 1s delay.
  t.mock.timers.tick(1000);
  assert.equal(FakeWebSocket.instances.length, 2);
  assert.equal(store.connectionState, 'reconnecting');

  // No duplicate timer/socket appears afterwards.
  t.mock.timers.tick(5000);
  assert.equal(FakeWebSocket.instances.length, 2);

  mounted.unmount();
});

test('useSocket: unmount closes with 1000 and stops reconnecting', (t) => {
  const { store, mounted } = setup(t);
  t.mock.timers.tick(100);
  const ws = FakeWebSocket.instances[0];
  ws.open();
  assert.equal(store.isConnect, true);

  mounted.unmount();
  assert.equal(ws.closeCalls.length, 1);
  assert.equal(ws.closeCalls[0].code, 1000);
  assert.equal(store.connectionState, 'disconnected');
  assert.equal(getDeviceClient().isOpen, false);
  assert.equal(mounted.api.isConnect.value, false);

  // A late close notification after unmount must not restart anything.
  ws.emitClose(1000);
  t.mock.timers.tick(60000);
  assert.equal(FakeWebSocket.instances.length, 1);
  assert.equal(store.connectionState, 'disconnected');
});
