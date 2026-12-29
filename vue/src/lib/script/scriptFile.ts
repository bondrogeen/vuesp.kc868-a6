import { crc32, readContainer } from 'vuesp-components/script/core';

export const SCRIPT_FILE_VERSION = 3;
export const MAX_SOURCE_BYTES = 2048;

const HEADER_BYTES = 12;
const VBC_HEADER_BYTES = 24;
const MAGIC = 0x33465356; // 'VSF3' little-endian

export function encodeScriptFile(bytes: Uint8Array, source: string, maxCodeBytes: number): Uint8Array {
  const sourceBytes = new TextEncoder().encode(source);
  if (sourceBytes.byteLength > MAX_SOURCE_BYTES) {
    throw new RangeError(`script source is ${sourceBytes.byteLength} bytes, max ${MAX_SOURCE_BYTES}`);
  }
  if (bytes.byteLength < VBC_HEADER_BYTES || bytes.byteLength > maxCodeBytes) {
    throw new Error('invalid bytecode size');
  }
  const file = new Uint8Array(HEADER_BYTES + bytes.byteLength + sourceBytes.byteLength);
  const view = new DataView(file.buffer);
  view.setUint32(0, MAGIC, true);
  view.setUint16(4, bytes.byteLength, true);
  view.setUint16(6, sourceBytes.byteLength, true);
  view.setUint32(8, crc32(sourceBytes), true);
  file.set(bytes, HEADER_BYTES);
  file.set(sourceBytes, HEADER_BYTES + bytes.byteLength);
  return file;
}

export function decodeScriptFile(file: Uint8Array, maxCodeBytes: number): { bytes: Uint8Array; source: string } {
  const fail = (): never => {
    throw new Error('invalid script file');
  };
  if (file.byteLength < HEADER_BYTES) fail();
  const view = new DataView(file.buffer, file.byteOffset, file.byteLength);
  if (view.getUint32(0, true) !== MAGIC) fail();
  const codeSize = view.getUint16(4, true);
  const sourceSize = view.getUint16(6, true);
  const sourceCrc = view.getUint32(8, true);
  if (codeSize < VBC_HEADER_BYTES || codeSize > maxCodeBytes || sourceSize > MAX_SOURCE_BYTES) fail();
  if (file.byteLength !== HEADER_BYTES + codeSize + sourceSize) fail();
  const bytes = file.subarray(HEADER_BYTES, HEADER_BYTES + codeSize);
  const sourceBytes = file.subarray(HEADER_BYTES + codeSize);
  if (crc32(sourceBytes) !== sourceCrc) fail();
  try {
    readContainer(bytes);
  } catch {
    fail();
  }
  const source = new TextDecoder('utf-8', { fatal: true, ignoreBOM: true }).decode(sourceBytes);
  return { bytes, source };
}
