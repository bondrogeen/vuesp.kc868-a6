import assert from 'node:assert/strict';
import test from 'node:test';
import { gzipSync } from 'node:zlib';

import {
  estimateWebGzipBytes,
  formatSize,
  parseReadelfSections,
  renderMarkdownReport,
  sumAllocWriteSections,
} from './report-resources.mjs';

const READELF_SAMPLE = `
There are 6 section headers, starting at offset 0x0:

  [ 0]                   NULL            00000000 000000 000000 00      0   0  0
  [ 1] .data             PROGBITS        3ffbdb60 02ab60 0068cc 00  WA  0   0 16
  [ 2] .bss              NOBITS          3ffc4430 03142c 00a270 00  WA  0   0  8
  [ 3] .text             PROGBITS        400d0020 046020 0b2d7f 00  AX  0   0  4
  [ 4] .rodata           PROGBITS        3f400120 001120 028a9c 00  A   0   0 16
  [ 5] .empty            PROGBITS        00000000 000000 000010 00      0   0  1
`;

test('parseReadelfSections parses named sections and flags', () => {
  const sections = parseReadelfSections(READELF_SAMPLE);
  assert.deepEqual(
    sections.map((section) => section.name),
    ['.data', '.bss', '.text', '.rodata', '.empty'],
  );
  assert.equal(sections[0].flags, 'WA');
  assert.equal(sections[0].sizeBytes, 0x68cc);
  assert.equal(sections[4].flags, '');
});

test('sumAllocWriteSections sums only ALLOC+WRITE sections', () => {
  const sections = parseReadelfSections(READELF_SAMPLE);
  assert.equal(sumAllocWriteSections(sections), 0x68cc + 0xa270);
});

test('estimateWebGzipBytes counts .gz as-is and gzips other files', () => {
  const alreadyGzipped = Buffer.alloc(10);
  const plain = Buffer.from('console.log("hello")');
  const total = estimateWebGzipBytes([
    { name: 'app.js.gz', data: alreadyGzipped },
    { name: 'index.html', data: plain },
  ]);
  assert.equal(total, alreadyGzipped.length + gzipSync(plain).length);
});

test('formatSize prints bytes and KiB, and n/a for missing values', () => {
  assert.equal(formatSize(null), 'n/a');
  assert.equal(formatSize(undefined), 'n/a');
  assert.equal(formatSize(0), '0 B (0.0 KiB)');
  assert.equal(formatSize(1536), '1536 B (1.5 KiB)');
});

test('renderMarkdownReport prints table with n/a cells', () => {
  const report = renderMarkdownReport([
    {
      env: 'esp32',
      flashBytes: 1024,
      ramBytes: 2048,
      littlefsBytes: null,
      webGzipBytes: 512,
    },
  ]);
  assert.equal(
    report,
    [
      '| Platform / Environment | Flash | RAM (static) | LittleFS | Web gzip |',
      '| --- | --- | --- | --- | --- |',
      '| esp32 | 1024 B (1.0 KiB) | 2048 B (2.0 KiB) | n/a | 512 B (0.5 KiB) |',
    ].join('\n'),
  );
});
