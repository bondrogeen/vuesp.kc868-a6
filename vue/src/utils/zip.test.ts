import test from 'node:test';
import assert from 'node:assert/strict';

import { createZip, crc32, MAX_ZIP_BYTES } from './zip.ts';

interface IReadEntry {
  name: string;
  data: Uint8Array;
  crc: number;
}

const readZip = (archive: Uint8Array): IReadEntry[] => {
  const view = new DataView(archive.buffer, archive.byteOffset, archive.byteLength);
  const eocd = archive.byteLength - 22;
  assert.equal(view.getUint32(eocd, true), 0x06054b50);
  const count = view.getUint16(eocd + 10, true);
  let offset = view.getUint32(eocd + 16, true);
  const decoder = new TextDecoder();
  const entries: IReadEntry[] = [];

  for (let i = 0; i < count; i++) {
    assert.equal(view.getUint32(offset, true), 0x02014b50);
    const crc = view.getUint32(offset + 16, true);
    const size = view.getUint32(offset + 24, true);
    const nameLength = view.getUint16(offset + 28, true);
    const localOffset = view.getUint32(offset + 42, true);
    const name = decoder.decode(archive.slice(offset + 46, offset + 46 + nameLength));

    assert.equal(view.getUint32(localOffset, true), 0x04034b50);
    assert.equal(view.getUint16(localOffset + 8, true), 0);
    const localNameLength = view.getUint16(localOffset + 26, true);
    const dataStart = localOffset + 30 + localNameLength;
    entries.push({ name, data: archive.slice(dataStart, dataStart + size), crc });

    offset += 46 + nameLength;
  }
  return entries;
};

test('crc32 matches the standard check value', () => {
  assert.equal(crc32(new TextEncoder().encode('123456789')), 0xcbf43926);
  assert.equal(crc32(new Uint8Array()), 0);
});

test('createZip stores files with names, data and central directory', () => {
  const encoder = new TextEncoder();
  const archive = createZip(
    [
      { name: 'readme.txt', data: encoder.encode('hello') },
      { name: 'папка/data.bin', data: new Uint8Array([0, 1, 2, 255]) },
    ],
    new Date('2026-12-23T12:00:00')
  );

  const entries = readZip(archive);
  assert.deepEqual(
    entries.map((entry) => entry.name),
    ['readme.txt', 'папка/data.bin']
  );
  assert.equal(new TextDecoder().decode(entries[0].data), 'hello');
  assert.deepEqual([...entries[1].data], [0, 1, 2, 255]);
  assert.equal(entries[0].crc, crc32(encoder.encode('hello')));
});

test('createZip writes an empty archive and rejects oversized input', () => {
  const empty = createZip([]);
  assert.equal(empty.byteLength, 22);
  assert.deepEqual(readZip(empty), []);

  assert.throws(() => createZip([{ name: 'huge.bin', data: { length: MAX_ZIP_BYTES + 1 } as Uint8Array }]), /too large/);
});
