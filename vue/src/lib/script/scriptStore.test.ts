import test from 'node:test';
import assert from 'node:assert/strict';

import { compile, configureScriptCore, crc32 } from 'vuesp-components/script/core';
import { decodeScriptFile, encodeScriptFile } from './scriptFile.ts';
import { decodeScriptStore, encodeScriptStore, SCRIPT_STORE_VERSION } from './scriptStore.ts';
import { DEFAULT_MANIFEST, EVENT_ARG_NAMES } from './profile.ts';

configureScriptCore({ manifest: DEFAULT_MANIFEST, eventArgNames: EVENT_ARG_NAMES });

const MAX_CODE = DEFAULT_MANIFEST.maxCodeBytes;

const compileOk = (source: string): Uint8Array => {
  const result = compile(source, { manifest: DEFAULT_MANIFEST });
  assert.ok(result.ok && result.bytecode, 'compile failed');
  return result.bytecode;
};

const makeFile = (source: string): { file: Uint8Array; bytes: Uint8Array } => {
  const bytes = compileOk(source);
  return { file: encodeScriptFile(bytes, source, MAX_CODE), bytes };
};

const toBase64 = (bytes: Uint8Array): string => Buffer.from(bytes).toString('base64');

const storeWithFile = (file: Uint8Array, name = 'ok'): string => JSON.stringify({ v: SCRIPT_STORE_VERSION, scripts: [{ name, file: toBase64(file) }] });

const expectInvalid = (raw: string): void => {
  assert.throws(() => decodeScriptStore(raw, MAX_CODE), Error);
};

test('encode/decode round-trips several scripts with cyrillic, comments and CRLF', () => {
  const sourceA = '// Привет\r\n\r\n$u0 = 1; // хвост\r\n';
  const sourceB = '// Второй скрипт\r\n$u0 = $u0 + 1; // комментарий\r\n';
  const a = makeFile(sourceA);
  const b = makeFile(sourceB);

  const raw = encodeScriptStore([
    { name: 'zeta', file: a.file },
    { name: 'alpha', file: b.file },
  ]);
  const decoded = decodeScriptStore(raw, MAX_CODE);

  assert.deepEqual(
    decoded.map((entry) => entry.name),
    ['alpha', 'zeta']
  );
  assert.deepEqual(decoded[0], { name: 'alpha', file: b.file });
  assert.deepEqual(decoded[1], { name: 'zeta', file: a.file });
  assert.deepEqual(decoded[0].file, b.file);
  assert.deepEqual(decoded[1].file, a.file);

  const decodedB = decodeScriptFile(decoded[0].file, MAX_CODE);
  assert.deepEqual(decodedB.bytes, b.bytes);
  assert.equal(decodedB.source, sourceB);
  const decodedA = decodeScriptFile(decoded[1].file, MAX_CODE);
  assert.deepEqual(decodedA.bytes, a.bytes);
  assert.equal(decodedA.source, sourceA);
  assert.deepEqual(
    [...decoded[1].file.subarray(0, 4)],
    [...'VSF3'].map((c) => c.charCodeAt(0))
  );
});

test('empty store round-trips as an empty array', () => {
  const raw = encodeScriptStore([]);
  const parsed = JSON.parse(raw);
  assert.equal(parsed.v, SCRIPT_STORE_VERSION);
  assert.deepEqual(parsed.scripts, []);
  assert.deepEqual(decodeScriptStore(raw, MAX_CODE), []);
});

test('encode is deterministic for the same entries in a different order', () => {
  const a = makeFile('$u0 = 1;');
  const b = makeFile('$u0 = 2;');
  const c = makeFile('$u0 = 3;');
  const entries = [
    { name: 'mid', file: b.file },
    { name: 'alpha', file: a.file },
    { name: 'zeta', file: c.file },
  ];

  const raw = encodeScriptStore(entries);
  assert.equal(raw, encodeScriptStore([...entries].reverse()));
  assert.equal(raw, encodeScriptStore([entries[1], entries[2], entries[0]]));
  assert.deepEqual(
    decodeScriptStore(raw, MAX_CODE).map((entry) => entry.name),
    ['alpha', 'mid', 'zeta']
  );
});

test('JSON format is pinned: v 1 and base64 file field', () => {
  const source = '$u0 = 1;';
  const { file } = makeFile(source);
  const raw = encodeScriptStore([{ name: 'demo', file }]);
  const parsed = JSON.parse(raw) as {
    v: unknown;
    scripts: Array<{ name: unknown; file: unknown }>;
  };

  assert.equal(parsed.v, SCRIPT_STORE_VERSION);
  assert.equal(parsed.v, 1);
  assert.equal(parsed.scripts.length, 1);
  assert.equal(parsed.scripts[0].name, 'demo');
  const fileRaw = parsed.scripts[0].file;
  assert.equal(typeof fileRaw, 'string');
  assert.match(fileRaw as string, /^[A-Za-z0-9+/]*={0,2}$/);
  assert.equal((fileRaw as string).length % 4, 0);
  assert.deepEqual(new Uint8Array(Buffer.from(fileRaw as string, 'base64')), file);
});

test('decode rejects malformed JSON, wrong version and missing scripts', () => {
  expectInvalid('{not json');
  expectInvalid('');
  expectInvalid('null');
  expectInvalid('[]');
  expectInvalid(JSON.stringify({ v: 2, scripts: [] }));
  expectInvalid(JSON.stringify({ v: '1', scripts: [] }));
  expectInvalid(JSON.stringify({ scripts: [] }));
  expectInvalid(JSON.stringify({ v: SCRIPT_STORE_VERSION }));
  expectInvalid(JSON.stringify({ v: SCRIPT_STORE_VERSION, scripts: {} }));
  expectInvalid(JSON.stringify({ v: SCRIPT_STORE_VERSION, scripts: [null] }));
});

test('decode rejects invalid script names', () => {
  const { file } = makeFile('$u0 = 1;');
  const encoded = toBase64(file);
  const withName = (name: unknown): string => JSON.stringify({ v: SCRIPT_STORE_VERSION, scripts: [{ name, file: encoded }] });

  for (const name of ['Upper', 'bad name', 'a'.repeat(16), '1bad', '', 'bad.name', 'я', null, 42]) {
    expectInvalid(withName(name));
  }
  assert.equal(decodeScriptStore(withName('a'.repeat(15)), MAX_CODE).length, 1);
  assert.equal(decodeScriptStore(withName('_ok-1'), MAX_CODE).length, 1);
});

test('decode rejects broken base64 and missing or non-string file fields', () => {
  const entry = (fields: Record<string, unknown>): string => JSON.stringify({ v: SCRIPT_STORE_VERSION, scripts: [{ name: 'ok', ...fields }] });

  for (const fileRaw of [undefined, null, 123, true, ['AA=='], {}]) {
    expectInvalid(entry({ file: fileRaw }));
  }
  for (const fileRaw of ['abc', '!!!!', 'AA=A', 'A===', 'AAA=AAAA', 'AA==\n']) {
    expectInvalid(entry({ file: fileRaw }));
  }
  // Valid base64 that does not contain a valid VSF3 file.
  for (const fileRaw of ['', 'AAAA']) {
    expectInvalid(entry({ file: fileRaw }));
  }
});

test('decode rejects files that are not valid VSF3 containers', () => {
  const bytes = compileOk('$u0 = 1;');
  const file = encodeScriptFile(bytes, 'x', MAX_CODE);

  const badMagic = Uint8Array.from(file);
  badMagic[0] = 'X'.charCodeAt(0);

  const badCrc = Uint8Array.from(file);
  badCrc[badCrc.length - 1] = 'y'.charCodeAt(0);

  const badUtf8 = Uint8Array.from(file);
  badUtf8[badUtf8.length - 1] = 0x80;
  new DataView(badUtf8.buffer, badUtf8.byteOffset, badUtf8.byteLength).setUint32(8, crc32(Uint8Array.of(0x80)), true);

  for (const candidate of [new Uint8Array(40), file.subarray(0, 8), badMagic, badCrc, badUtf8]) {
    assert.throws(() => decodeScriptFile(candidate, MAX_CODE), Error);
    expectInvalid(storeWithFile(candidate));
  }
});
