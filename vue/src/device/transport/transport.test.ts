import test, { type TestContext } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { registerHooks } from 'node:module';
import { fileURLToPath, pathToFileURL } from 'node:url';

import type { IDemoSessionSink } from './demo.ts';

const here = path.dirname(fileURLToPath(import.meta.url));
const srcRoot = path.resolve(here, '../..');

const fileCandidate = (target: string): string | null => {
  if (fs.existsSync(target) && fs.statSync(target).isFile()) return target;
  if (fs.existsSync(`${target}.ts`)) return `${target}.ts`;
  const index = path.join(target, 'index.ts');
  return fs.existsSync(index) ? index : null;
};

const insideSrc = (url?: string): boolean => Boolean(url && url.startsWith(pathToFileURL(srcRoot).href));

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

const { WebSocketTransport, DEVICE_SOCKET_URL } = await import('./websocket.ts');
const { DemoTransport, DEMO_OPEN_DELAY_MS } = await import('./demo.ts');
const { registerDeviceTransport, resetDeviceTransport, createDeviceTransport } = await import('./registry.ts');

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

  send(frame: ArrayBuffer) {
    this.sent.push(frame);
  }

  close(code?: number, reason?: string) {
    this.readyState = FakeWebSocket.CLOSED;
    this.closeCalls.push({ code, reason });
  }

  open() {
    this.readyState = FakeWebSocket.OPEN;
    this.onopen?.(new Event('open'));
  }

  emitMessage(frame: ArrayBuffer) {
    this.onmessage?.(new MessageEvent('message', { data: frame }));
  }

  emitClose(code: number, reason = '') {
    this.readyState = FakeWebSocket.CLOSED;
    this.onclose?.({ code, reason } as CloseEvent);
  }

  emitError() {
    this.onerror?.(new Event('error'));
  }
}

const realWebSocket = globalThis.WebSocket;

test('WebSocketTransport wraps /esp without reconnect logic', (t) => {
  FakeWebSocket.instances = [];
  globalThis.WebSocket = FakeWebSocket as unknown as typeof WebSocket;
  t.after(() => {
    globalThis.WebSocket = realWebSocket;
  });

  const transport = new WebSocketTransport();
  const frames: ArrayBuffer[] = [];
  const events: string[] = [];
  transport.subscribe((frame) => frames.push(frame));
  transport.onOpen(() => events.push('open'));
  transport.onClose((event) => events.push(`close:${event.code}`));
  transport.onError(() => events.push('error'));
  transport.onStateChange((state) => events.push(`state:${state}`));

  assert.equal(transport.state, 'idle');
  transport.connect();
  assert.equal(transport.state, 'connecting');
  assert.equal(FakeWebSocket.instances.length, 1);
  const socket = FakeWebSocket.instances[0];
  assert.equal(socket.url, DEVICE_SOCKET_URL);
  assert.equal(socket.binaryType, 'arraybuffer');
  assert.equal(transport.isOpen, false);

  socket.open();
  assert.equal(transport.isOpen, true);
  assert.equal(transport.state, 'open');

  const frame = new Uint8Array([2]).buffer;
  socket.emitMessage(frame);
  assert.equal(frames.length, 1);
  assert.equal(frames[0], frame);

  transport.send(frame);
  assert.equal(socket.sent.length, 1);

  socket.emitError();
  assert.deepEqual(events.filter((event) => event === 'error'), ['error']);

  socket.emitClose(1006, 'gone');
  assert.equal(transport.state, 'closed');
  assert.equal(transport.isOpen, false);
  assert.ok(events.includes('close:1006'));
  assert.equal(FakeWebSocket.instances.length, 1, 'transport must not reconnect on its own');
});

test('WebSocketTransport explicit disconnect ignores late socket events', (t) => {
  FakeWebSocket.instances = [];
  globalThis.WebSocket = FakeWebSocket as unknown as typeof WebSocket;
  t.after(() => {
    globalThis.WebSocket = realWebSocket;
  });

  const transport = new WebSocketTransport();
  const closes: number[] = [];
  transport.onClose((event) => closes.push(event.code));

  transport.connect();
  const first = FakeWebSocket.instances[0];
  first.open();
  transport.disconnect(4000, 'stale');
  assert.deepEqual(first.closeCalls[0], { code: 4000, reason: 'stale' });
  assert.equal(transport.isOpen, false);

  first.emitClose(4000);
  assert.equal(closes.length, 0, 'close requested by the caller is not reported as a remote close');

  transport.connect();
  assert.equal(FakeWebSocket.instances.length, 2);
});

test('DemoTransport opens after the demo delay and delegates frames to the session', (t: TestContext) => {
  t.mock.timers.enable({ apis: ['setTimeout', 'setInterval'] });

  const frames: ArrayBuffer[] = [];
  const sessionFrames: ArrayBuffer[] = [];
  let closed = 0;
  let opened = 0;
  const sinkRef: { sink: IDemoSessionSink | null } = { sink: null };
  const backend = {
    open(sink: IDemoSessionSink) {
      sinkRef.sink = sink;
      opened += 1;
      return {
        handleFrame(frame: ArrayBuffer) {
          sessionFrames.push(frame);
        },
        close() {
          closed += 1;
        },
      };
    },
  };

  const transport = new DemoTransport(backend);
  const events: string[] = [];
  transport.subscribe((frame) => frames.push(frame));
  transport.onOpen(() => events.push('open'));
  transport.onError(() => events.push('error'));

  transport.connect();
  assert.equal(transport.state, 'connecting');
  t.mock.timers.tick(DEMO_OPEN_DELAY_MS - 1);
  assert.equal(opened, 0);
  assert.equal(transport.isOpen, false);

  t.mock.timers.tick(1);
  assert.equal(transport.state, 'open');
  assert.equal(transport.isOpen, true);
  assert.equal(opened, 1);
  assert.deepEqual(events, ['open']);

  const fromDevice = new Uint8Array([2]).buffer;
  sinkRef.sink?.emitFrame(fromDevice);
  assert.equal(frames.length, 1);
  assert.equal(frames[0], fromDevice);

  const fromClient = new Uint8Array([3]).buffer;
  transport.send(fromClient);
  assert.equal(sessionFrames.length, 1);
  assert.equal(sessionFrames[0], fromClient);

  transport.disconnect(1000);
  assert.equal(closed, 1);
  assert.equal(transport.isOpen, false);

  // Frames after disconnect are ignored and a pending open timer is cancelled.
  sinkRef.sink?.emitFrame(fromDevice);
  assert.equal(frames.length, 1);

  transport.connect();
  t.mock.timers.tick(DEMO_OPEN_DELAY_MS - 1);
  transport.disconnect();
  t.mock.timers.tick(1);
  assert.equal(opened, 1, 'disconnect cancels the pending demo open');
});

test('transport registry defaults to WebSocketTransport and supports overrides', () => {
  const original = createDeviceTransport();
  assert.ok(original instanceof WebSocketTransport);

  const fake = new DemoTransport({
    open() {
      return { handleFrame() {}, close() {} };
    },
  });
  registerDeviceTransport(() => fake);
  assert.equal(createDeviceTransport(), fake);

  resetDeviceTransport();
  const restored = createDeviceTransport();
  assert.ok(restored instanceof WebSocketTransport);
});
