import assert from 'node:assert/strict';
import test from 'node:test';

import {
  SCRIPT_EVENTS_PAGE_SIZE,
  formatEventLine,
  formatPublishedEventLines,
  sliceEventPages,
} from './events-text.mjs';

test('formatEventLine formats args and events without args', () => {
  assert.equal(formatEventLine({ name: 'btn', args: ['gpio', 'value'] }), '+btn:gpio,value');
  assert.equal(formatEventLine({ name: 'remote', args: [] }), '+remote');
  assert.equal(formatEventLine({ name: 'ping' }), '+ping');
});

test('formatPublishedEventLines keeps order and excludes internal events', () => {
  const events = [
    { name: 'btn', args: ['gpio', 'value'] },
    { name: 'udp', args: ['peer', 'type', 'size'] },
    { name: 'remote' },
    { name: 'time', args: ['hours', 'minutes'] },
  ];
  assert.deepEqual(formatPublishedEventLines(events), ['+btn:gpio,value', '+time:hours,minutes']);
});

test('sliceEventPages fits exact boundary and moves overflowing line to next page', () => {
  // '+a\n' and '+b\n' are 3 bytes each.
  assert.deepEqual(sliceEventPages(['+a', '+b'], 6), ['+a\n+b\n']);
  assert.deepEqual(sliceEventPages(['+a', '+b'], 5), ['+a\n', '+b\n']);
});

test('sliceEventPages splits default pages on line boundaries', () => {
  // 479 chars + newline = exactly 480 bytes.
  const exact = `+${'a'.repeat(478)}`;
  const pagesExact = sliceEventPages([exact], SCRIPT_EVENTS_PAGE_SIZE);
  assert.equal(pagesExact.length, 1);
  assert.equal(Buffer.byteLength(pagesExact[0]), SCRIPT_EVENTS_PAGE_SIZE);
  assert.equal(pagesExact[0], `${exact}\n`);

  const lines = Array.from({ length: 60 }, (_, index) => `+event_${index}:a,b`);
  const pages = sliceEventPages(lines);
  assert.ok(pages.length > 1);
  for (const page of pages) {
    assert.ok(Buffer.byteLength(page) <= SCRIPT_EVENTS_PAGE_SIZE);
    assert.ok(page.endsWith('\n'));
  }
  assert.equal(pages.join(''), lines.map((line) => `${line}\n`).join(''));
});

test('sliceEventPages rejects a single line larger than the page', () => {
  assert.throws(() => sliceEventPages([`+${'x'.repeat(480)}`], 480), /exceeds page size 480/);
});
