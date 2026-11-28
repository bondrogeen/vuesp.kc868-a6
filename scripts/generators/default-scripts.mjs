#!/usr/bin/env node
// Compiles scripts/defaults/*.js into the VSP1 pack embedded in the firmware.
// Run: node scripts/generators/default-scripts.mjs [--check]
import { readFileSync, readdirSync, writeFileSync, existsSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { compile } from '../../vue/src/lib/script/compiler.ts';
import { DEFAULT_MANIFEST } from '../../vue/src/lib/script/types.ts';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const defaultsDir = path.join(root, 'scripts/defaults');
const outputPath = path.join(root, 'src/generated/defaultScripts.h');
const check = process.argv.includes('--check');

const PACK_HEADER_SIZE = 14;
const PACK_ENTRY_SIZE = 25;
const PACK_NAME_LEN = 16;
const PACK_MAX_ENTRIES = DEFAULT_MANIFEST.maxScripts;
const PACK_MAX_CODE = DEFAULT_MANIFEST.maxCodeBytes;
const PACK_VERSION = 1;

const crcTable = new Uint32Array(256);
for (let i = 0; i < 256; i++) {
  let value = i;
  for (let bit = 0; bit < 8; bit++) {
    value = value & 1 ? (value >>> 1) ^ 0xedb88320 : value >>> 1;
  }
  crcTable[i] = value >>> 0;
}

const crc32 = (data) => {
  let crc = 0xffffffff;
  for (const byte of data) crc = crcTable[(crc ^ byte) & 0xff] ^ (crc >>> 8);
  return (crc ^ 0xffffffff) >>> 0;
};

const fail = (message) => {
  console.error(`[default-scripts] ${message}`);
  process.exit(1);
};

const files = readdirSync(defaultsDir)
  .filter((name) => name.endsWith('.js'))
  .sort();

if (files.length > PACK_MAX_ENTRIES) {
  fail(`too many scripts: ${files.length}, max ${PACK_MAX_ENTRIES}`);
}

const scripts = files.map((file) => {
  const name = path.basename(file, '.js');
  if (!/^[a-z_][a-z0-9_-]{0,14}$/.test(name)) {
    fail(`${file}: name must be 1–15 chars: a-z, 0-9, _ or -`);
  }

  const source = readFileSync(path.join(defaultsDir, file), 'utf8');
  const result = compile(source, { manifest: DEFAULT_MANIFEST });
  if (!result.ok || !result.bytecode) {
    for (const error of result.errors) {
      console.error(`${file}:${error.pos.line}:${error.pos.column} ${error.code}: ${error.message}`);
    }
    process.exit(1);
  }
  if (result.bytecode.length > PACK_MAX_CODE) {
    fail(`${file}: ${result.bytecode.length} bytes, max ${PACK_MAX_CODE}`);
  }
  return { name, code: Buffer.from(result.bytecode) };
});

const tocSize = scripts.length * PACK_ENTRY_SIZE;
const toc = Buffer.alloc(tocSize);
let codeOffset = PACK_HEADER_SIZE + tocSize;

for (let index = 0; index < scripts.length; index++) {
  const script = scripts[index];
  const offset = index * PACK_ENTRY_SIZE;
  toc.write(script.name, offset, PACK_NAME_LEN - 1, 'ascii');
  toc.writeUInt8(0, offset + 16); // flags
  toc.writeUInt16LE(codeOffset, offset + 17);
  toc.writeUInt16LE(script.code.length, offset + 19);
  toc.writeUInt32LE(crc32(script.code), offset + 21);
  codeOffset += script.code.length;
}

const header = Buffer.alloc(PACK_HEADER_SIZE);
header.write('VSP1', 0, 'ascii');
header.writeUInt8(PACK_VERSION, 4);
header.writeUInt8(scripts.length, 5);
header.writeUInt8(0, 6); // pack flags
header.writeUInt8(0, 7); // reserved
header.writeUInt16LE(tocSize, 8);
header.writeUInt32LE(crc32(toc), 10);

const pack = Buffer.concat([header, toc, ...scripts.map((script) => script.code)]);

const bytes = Array.from(pack);
const rows = [];
for (let i = 0; i < bytes.length; i += 12) {
  rows.push(`  ${bytes.slice(i, i + 12).map((value) => `0x${value.toString(16).padStart(2, '0')}`).join(', ')}`);
}

const content = `#ifndef VUESP_DEFAULT_SCRIPTS_H
#define VUESP_DEFAULT_SCRIPTS_H

#include <stdint.h>

// AUTO-GENERATED from scripts/defaults/*.js — do not edit by hand.
// Run: node scripts/generators/default-scripts.mjs

static const uint8_t kDefaultScriptPack[] = {
${rows.join(',\n')}
};
static const uint16_t kDefaultScriptPackSize = ${pack.length};

#endif
`;

if (check) {
  const current = existsSync(outputPath) ? readFileSync(outputPath, 'utf8') : '';
  if (current !== content) {
    fail(`${path.relative(root, outputPath)} is out of date`);
  }
  console.log(`[default-scripts] ${scripts.length} scripts, ${pack.length} bytes, up to date`);
} else {
  writeFileSync(outputPath, content);
  console.log(`[default-scripts] ${scripts.length} scripts, ${pack.length} bytes -> ${path.relative(root, outputPath)}`);
}
