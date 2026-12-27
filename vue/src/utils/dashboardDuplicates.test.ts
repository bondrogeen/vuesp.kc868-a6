import test from 'node:test';
import assert from 'node:assert/strict';

import { findDuplicateIds } from './dashboardDuplicates.ts';

test('findDuplicateIds returns empty list when all tile ids are unique', () => {
  assert.deepEqual(findDuplicateIds([{ id: 'a' }, { id: 'b' }, { id: 'c' }]), []);
});

test('findDuplicateIds reports each duplicated id once in first-seen order', () => {
  const items = [{ id: 'b' }, { id: 'a' }, { id: 'b' }, { id: 'c' }, { id: 'a' }, { id: 'b' }];

  assert.deepEqual(findDuplicateIds(items), ['b', 'a']);
});

test('findDuplicateIds handles empty lists and repeated empty ids', () => {
  assert.deepEqual(findDuplicateIds([]), []);
  assert.deepEqual(findDuplicateIds([{ id: '' }, { id: '' }]), ['']);
});
