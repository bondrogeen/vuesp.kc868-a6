import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { registerHooks } from 'node:module';
import { fileURLToPath, pathToFileURL } from 'node:url';

import type { TMessage } from '../generated/protocol.ts';
import type { IDeviceTransport, ITransportCloseEvent, ITransportErrorEvent, TTransportState } from './transport/types.ts';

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

const { struct } = await import('../assets/js/index.ts');
const { CMD, KEY, MODULES } = await import('../generated/protocol.ts');
const { encodeMessage, decodeMessage, encodeRequest } = await import('./protocol/codec.ts');
const { createProtocolDispatcher } = await import('./protocol/dispatch.ts');
const { DeviceClient } = await import('./DeviceClient.ts');
const { SubscriptionSet } = await import('./transport/subscriptions.ts');

const schema = JSON.parse(fs.readFileSync(path.join(projectRoot, 'public/default.json'), 'utf8')) as {
  struct: Parameters<typeof struct.init>[0];
};
struct.init(schema.struct);

const typedApiCompiles = (): void => {
  encodeMessage(KEY.PORT, { gpio: 1, command: CMD.SET, value: 1 });
  // @ts-expect-error payload fields come from IMessageMap[PORT]
  encodeMessage(KEY.PORT, { wifiSsid: 'demo' });
};

test('codec encodes typed messages and key-only requests from the generated protocol', () => {
  assert.ok(typedApiCompiles);

  const request = encodeRequest(KEY.INFO);
  assert.equal(request.byteLength, 1);
  assert.equal(new DataView(request).getUint8(0), KEY.INFO);

  const frame = encodeMessage(KEY.PORT, { gpio: 5, value: 1, command: CMD.SET });
  const decoded = decodeMessage(frame);
  assert.equal(decoded?.key, KEY.PORT);
  assert.equal((decoded?.object as { gpio: number }).gpio, 5);
  assert.equal((decoded?.object as { value: number }).value, 1);

  assert.throws(() => decodeMessage(new Uint8Array([250]).buffer));
});

test('protocol dispatcher warns once about mask mismatch and ignores broken frames', () => {
  const mismatches: string[] = [];
  const warnings: unknown[][] = [];
  const originalWarn = console.warn;
  console.warn = (...args: unknown[]) => {
    warnings.push(args);
  };

  try {
    const dispatcher = createProtocolDispatcher({
      getDeviceModules: () => ['storage'],
      onSchemaMismatch: (details) => mismatches.push(details),
    });
    const frame = encodeMessage(KEY.INFO, { id: 42 });

    const first = dispatcher.dispatch(frame);
    assert.equal(first?.key, KEY.INFO);
    assert.equal(mismatches.length, 1);
    assert.match(mismatches[0], /dashboard/);

    dispatcher.dispatch(frame);
    assert.equal(mismatches.length, 1, 'mask mismatch is reported once');

    const broken = new Uint8Array([250]).buffer;
    assert.equal(dispatcher.dispatch(broken), null);
    assert.equal(dispatcher.dispatch(broken), null);
    assert.equal(warnings.length, 2, 'mask warning and decode warning are each reported once');

    dispatcher.resetWarnings();
    dispatcher.dispatch(broken);
    assert.equal(warnings.length, 4, 'resetWarnings re-enables the mask and decode warnings');
  } finally {
    console.warn = originalWarn;
  }
});

const createFakeTransport = () => {
  let state: TTransportState = 'idle';
  const frames = new SubscriptionSet<[ArrayBuffer]>();
  const opens = new SubscriptionSet<[]>();
  const closes = new SubscriptionSet<[ITransportCloseEvent]>();
  const errors = new SubscriptionSet<[ITransportErrorEvent]>();
  const states = new SubscriptionSet<[TTransportState]>();
  const sent: ArrayBuffer[] = [];
  let disconnectArgs: { code?: number; reason?: string } | null = null;

  const setState = (next: TTransportState): void => {
    state = next;
    states.emit(next);
  };

  const transport: IDeviceTransport = {
    get state() {
      return state;
    },
    get isOpen() {
      return state === 'open';
    },
    connect() {
      setState('connecting');
      setState('open');
      opens.emit();
    },
    disconnect(code, reason) {
      disconnectArgs = { code, reason };
      setState('closed');
    },
    send(frame) {
      sent.push(frame);
    },
    subscribe(handler) {
      return frames.add(handler);
    },
    onOpen(listener) {
      return opens.add(listener);
    },
    onClose(listener) {
      return closes.add(listener);
    },
    onError(listener) {
      return errors.add(listener);
    },
    onStateChange(listener) {
      return states.add(listener);
    },
  };

  return {
    transport,
    sent,
    get disconnectArgs() {
      return disconnectArgs;
    },
    emitFrame(frame: ArrayBuffer) {
      frames.emit(frame);
    },
    emitClose() {
      setState('closed');
      closes.emit({ code: 1006, reason: '', wasClean: false });
    },
    emitError(error: unknown) {
      errors.emit({ error });
    },
  };
};

test('DeviceClient connects, sends typed frames, emits decoded messages and disconnects', () => {
  const fake = createFakeTransport();
  const messages: TMessage[] = [];
  const opens: number[] = [];
  const states: TTransportState[] = [];
  const client = new DeviceClient(fake.transport, {
    getDeviceModules: () => MODULES,
    onSchemaMismatch: () => {},
  });
  client.subscribe((message) => messages.push(message));
  client.onOpen(() => opens.push(1));
  client.onStateChange((state) => states.push(state));

  assert.equal(client.isOpen, false);
  assert.equal(client.request(KEY.INFO), false);

  client.connect();
  assert.equal(client.isOpen, true);
  assert.equal(client.state, 'open');
  assert.deepEqual(opens, [1]);
  assert.deepEqual(states, ['connecting', 'open']);

  assert.equal(client.request(KEY.INFO), true);
  assert.equal(client.send(KEY.PORT, { gpio: 5, command: CMD.SET, value: 1 }), true);
  assert.equal(fake.sent.length, 2);
  assert.equal(fake.sent[0].byteLength, 1);
  assert.equal((decodeMessage(fake.sent[1])?.object as { gpio: number }).gpio, 5);

  fake.emitFrame(encodeMessage(KEY.INFO, { id: 42 }));
  assert.equal(messages.length, 1);
  assert.equal(messages[0].key, KEY.INFO);
  assert.equal((messages[0].object as { id: number }).id, 42);

  const originalWarn = console.warn;
  console.warn = () => {};
  try {
    fake.emitFrame(new Uint8Array([250]).buffer);
  } finally {
    console.warn = originalWarn;
  }
  assert.equal(messages.length, 1);

  client.disconnect(4000, 'stale');
  assert.deepEqual(fake.disconnectArgs, { code: 4000, reason: 'stale' });
  assert.equal(client.isOpen, false);
});
