export interface IZipEntry {
  name: string;
  data: Uint8Array;
}

interface IZipCentralEntry {
  crc: number;
  nameLength: number;
  localOffset: number;
  length: number;
}

// Store-only ZIP keeps bulk downloads dependency-free on the client. The
// limit protects browser memory; device files are much smaller in practice.
export const MAX_ZIP_BYTES = 64 * 1024 * 1024;

const CRC_TABLE = (() => {
  const table = new Uint32Array(256);
  for (let i = 0; i < 256; i++) {
    let value = i;
    for (let bit = 0; bit < 8; bit++) {
      value = value & 1 ? 0xedb88320 ^ (value >>> 1) : value >>> 1;
    }
    table[i] = value >>> 0;
  }
  return table;
})();

export const crc32 = (data: Uint8Array): number => {
  let crc = 0xffffffff;
  for (let i = 0; i < data.length; i++) {
    crc = CRC_TABLE[(crc ^ data[i]) & 0xff] ^ (crc >>> 8);
  }
  return (crc ^ 0xffffffff) >>> 0;
};

const encodeName = (name: string): Uint8Array => new TextEncoder().encode(name);

const dosDateTime = (date: Date): { time: number; date: number } => {
  const year = Math.max(1980, date.getFullYear());
  return {
    time: (date.getHours() << 11) | (date.getMinutes() << 5) | (date.getSeconds() >> 1),
    date: ((year - 1980) << 9) | ((date.getMonth() + 1) << 5) | date.getDate(),
  };
};

export const createZip = (entries: readonly IZipEntry[], now = new Date()): Uint8Array<ArrayBuffer> => {
  const encoded = entries.map((entry) => ({ ...entry, nameBytes: encodeName(entry.name) }));
  const total = encoded.reduce((sum, entry) => sum + entry.data.length, 0);
  if (total > MAX_ZIP_BYTES) {
    throw new RangeError('ZIP archive is too large');
  }
  if (encoded.length > 0xffff) {
    throw new RangeError('Too many files in ZIP archive');
  }

  const localSize = encoded.reduce((sum, entry) => sum + 30 + entry.nameBytes.length + entry.data.length, 0);
  const centralSize = encoded.reduce((sum, entry) => sum + 46 + entry.nameBytes.length, 0);
  const size = localSize + centralSize + 22;
  if (size > 0xffffffff) {
    throw new RangeError('ZIP archive is too large');
  }

  const buffer = new ArrayBuffer(size);
  const bytes = new Uint8Array(buffer);
  const view = new DataView(buffer);
  const stamp = dosDateTime(now);
  let offset = 0;

  const central: IZipCentralEntry[] = [];

  for (const entry of encoded) {
    const crc = crc32(entry.data);
    const nameLength = entry.nameBytes.length;
    const localOffset = offset;

    view.setUint32(offset, 0x04034b50, true);
    view.setUint16(offset + 4, 20, true);
    view.setUint16(offset + 6, 0x0800, true);
    view.setUint16(offset + 8, 0, true);
    view.setUint16(offset + 10, stamp.time, true);
    view.setUint16(offset + 12, stamp.date, true);
    view.setUint32(offset + 14, crc, true);
    view.setUint32(offset + 18, entry.data.length, true);
    view.setUint32(offset + 22, entry.data.length, true);
    view.setUint16(offset + 26, nameLength, true);
    view.setUint16(offset + 28, 0, true);
    offset += 30;
    bytes.set(entry.nameBytes, offset);
    offset += nameLength;
    bytes.set(entry.data, offset);
    offset += entry.data.length;

    central.push({ crc, nameLength, localOffset, length: entry.data.length });
  }

  const centralOffset = offset;
  for (let i = 0; i < encoded.length; i++) {
    const entry = encoded[i];
    const info = central[i];

    view.setUint32(offset, 0x02014b50, true);
    view.setUint16(offset + 4, 20, true);
    view.setUint16(offset + 6, 20, true);
    view.setUint16(offset + 8, 0x0800, true);
    view.setUint16(offset + 10, 0, true);
    view.setUint16(offset + 12, stamp.time, true);
    view.setUint16(offset + 14, stamp.date, true);
    view.setUint32(offset + 16, info.crc, true);
    view.setUint32(offset + 20, info.length, true);
    view.setUint32(offset + 24, info.length, true);
    view.setUint16(offset + 28, info.nameLength, true);
    view.setUint16(offset + 30, 0, true);
    view.setUint16(offset + 32, 0, true);
    view.setUint16(offset + 34, 0, true);
    view.setUint16(offset + 36, 0, true);
    view.setUint32(offset + 38, 0, true);
    view.setUint32(offset + 42, info.localOffset, true);
    offset += 46;
    bytes.set(entry.nameBytes, offset);
    offset += info.nameLength;
  }

  const centralSizeActual = offset - centralOffset;

  view.setUint32(offset, 0x06054b50, true);
  view.setUint16(offset + 4, 0, true);
  view.setUint16(offset + 6, 0, true);
  view.setUint16(offset + 8, encoded.length, true);
  view.setUint16(offset + 10, encoded.length, true);
  view.setUint32(offset + 12, centralSizeActual, true);
  view.setUint32(offset + 16, centralOffset, true);
  view.setUint16(offset + 20, 0, true);

  return bytes;
};
