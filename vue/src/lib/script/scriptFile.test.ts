import test from 'node:test';
import assert from 'node:assert/strict';

import { compile, configureScriptCore, crc32, readContainer } from 'vuesp-components/script/core';
import { decodeScriptFile, encodeScriptFile, MAX_SOURCE_BYTES } from './scriptFile.ts';
import { DEFAULT_MANIFEST, EVENT_ARG_NAMES } from './profile.ts';

configureScriptCore({ manifest: DEFAULT_MANIFEST, eventArgNames: EVENT_ARG_NAMES });

const MAX_CODE = DEFAULT_MANIFEST.maxCodeBytes;

const compileOk = (source: string): Uint8Array => {
  const result = compile(source, { manifest: DEFAULT_MANIFEST });
  assert.ok(result.ok && result.bytecode, 'compile failed');
  return result.bytecode;
};

const SOURCE = '// Проверка\r\n\r\n$u0 = 1; // хвост\r\n';

test('encode/decode round-trips exact source and bytes', () => {
  const bytes = compileOk(SOURCE);
  const file = encodeScriptFile(bytes, SOURCE, MAX_CODE);
  assert.equal(file.length, 12 + bytes.length + new TextEncoder().encode(SOURCE).length);
  assert.deepEqual([...file.subarray(0, 4)], [...'VSF3'].map((c) => c.charCodeAt(0)));
  const decoded = decodeScriptFile(file, MAX_CODE);
  assert.equal(decoded.source, SOURCE);
  assert.deepEqual(decoded.bytes, bytes);
});

test('decode accepts a file wrapped in a larger buffer', () => {
  const bytes = compileOk(SOURCE);
  const file = encodeScriptFile(bytes, SOURCE, MAX_CODE);
  const wrapped = new Uint8Array(file.length + 8);
  wrapped.set(file, 4);
  const decoded = decodeScriptFile(wrapped.subarray(4, 4 + file.length), MAX_CODE);
  assert.equal(decoded.source, SOURCE);
  assert.deepEqual(decoded.bytes, bytes);
});

test('header layout pinned: u16 code size, u16 source size, u32 source crc', () => {
  const bytes = compileOk('$u0 = 1;');
  const file = encodeScriptFile(bytes, '123456789', MAX_CODE);
  const view = new DataView(file.buffer);
  assert.equal(view.getUint32(0, true), 0x33465356);
  assert.equal(view.getUint16(4, true), bytes.length);
  assert.equal(view.getUint16(6, true), 9);
  assert.equal(view.getUint32(8, true), 0xcbf43926); // crc32('123456789')
  assert.deepEqual(file.subarray(12, 12 + bytes.length), bytes);
  assert.equal(new TextDecoder().decode(file.subarray(12 + bytes.length)), '123456789');
});

test('empty source is valid', () => {
  const bytes = compileOk('$u0 = 1;');
  const file = encodeScriptFile(bytes, '', MAX_CODE);
  assert.equal(file.length, 12 + bytes.length);
  const decoded = decodeScriptFile(file, MAX_CODE);
  assert.equal(decoded.source, '');
});

test('source at 2048 bytes ok, 2049 rejected', () => {
  const bytes = compileOk('$u0 = 1;');
  const cyrillic = 'я'.repeat(1024); // 2048 UTF-8 bytes
  assert.equal(new TextEncoder().encode(cyrillic).length, MAX_SOURCE_BYTES);
  const file = encodeScriptFile(bytes, cyrillic, MAX_CODE);
  assert.equal(decodeScriptFile(file, MAX_CODE).source, cyrillic);
  assert.throws(() => encodeScriptFile(bytes, cyrillic + 'x', MAX_CODE), RangeError);
});

test('encode rejects bad bytecode sizes', () => {
  assert.throws(() => encodeScriptFile(new Uint8Array(10), 'x', MAX_CODE), Error);
  assert.throws(() => encodeScriptFile(new Uint8Array(MAX_CODE + 1), 'x', MAX_CODE), Error);
});

test('decode rejects invalid utf-8 source even with correct crc', () => {
  const bytes = compileOk('$u0 = 1;');
  const file = encodeScriptFile(bytes, 'x', MAX_CODE);
  // Replace the single source byte with a lone continuation byte and fix CRC.
  const bad = Uint8Array.of(0x80);
  const view = new DataView(file.buffer);
  view.setUint32(8, crc32(bad), true);
  file[file.length - 1] = 0x80;
  assert.throws(() => decodeScriptFile(file, MAX_CODE), Error);
});

test('decode rejects bad magic', () => {
  const file = encodeScriptFile(compileOk('$u0 = 1;'), 'x', MAX_CODE);
  file[0] = 'X'.charCodeAt(0);
  assert.throws(() => decodeScriptFile(file, MAX_CODE), Error);
});

test('decode rejects wrong sizes and trailing bytes', () => {
  const bytes = compileOk('$u0 = 1;');
  const file = encodeScriptFile(bytes, 'x', MAX_CODE);
  assert.throws(() => decodeScriptFile(file.subarray(0, 8), MAX_CODE), Error);
  const view = new DataView(file.buffer, file.byteOffset, file.byteLength);
  view.setUint16(4, bytes.length + 1, true);
  assert.throws(() => decodeScriptFile(new Uint8Array(file), MAX_CODE), Error);
  view.setUint16(4, bytes.length, true);
  const trailing = new Uint8Array(file.length + 1);
  trailing.set(file);
  assert.throws(() => decodeScriptFile(trailing, MAX_CODE), Error);
  const overSource = new Uint8Array(file);
  new DataView(overSource.buffer).setUint16(6, MAX_SOURCE_BYTES + 1, true);
  assert.throws(() => decodeScriptFile(overSource, MAX_CODE), Error);
});

test('decode rejects source crc mismatch', () => {
  const file = encodeScriptFile(compileOk('$u0 = 1;'), 'x', MAX_CODE);
  file[file.length - 1] = 'y'.charCodeAt(0);
  assert.throws(() => decodeScriptFile(file, MAX_CODE), Error);
});

test('decode rejects corrupt container', () => {
  const bytes = compileOk('$u0 = 1;');
  const file = encodeScriptFile(bytes, 'x', MAX_CODE);
  const container = readContainer(bytes);
  const codeOffset = container.code.byteOffset - bytes.byteOffset;
  // Corrupt a code byte inside the VBC while keeping the source CRC valid.
  file[12 + codeOffset] ^= 0x5a;
  assert.throws(() => decodeScriptFile(file, MAX_CODE), Error);
});
