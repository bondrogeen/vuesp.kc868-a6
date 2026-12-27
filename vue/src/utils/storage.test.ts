import test from 'node:test';
import assert from 'node:assert/strict';

import { dirPath, filePath, isPathInside, resolveMoveTarget } from '../composables/storage/paths.ts';
import { reconcileSelection, selectAllFiles, storageArchiveName, toggleSelection } from './storage.ts';

test('browser paths build folders and full item paths', () => {
  assert.equal(dirPath(['root']), '/');
  assert.equal(dirPath(['root', 'docs']), '/docs/');
  assert.equal(filePath(['root', 'docs'], { name: 'readme.md' }), '/docs/readme.md');
  assert.equal(filePath(['SD'], { name: 'log.txt' }), '/log.txt');
});

test('isPathInside matches nested browser paths only', () => {
  assert.equal(isPathInside(['root', 'www'], ['root', 'www', 'js']), true);
  assert.equal(isPathInside(['root', 'www'], ['root', 'www']), true);
  assert.equal(isPathInside(['root', 'www'], ['SD', 'www']), false);
  assert.equal(isPathInside(['root', 'www'], ['root', 'www2']), false);
});

test('resolveMoveTarget filters same-folder, foreign and recursive moves', () => {
  assert.equal(resolveMoveTarget(['root', 'docs', 'a.txt'], ['root', 'docs'], false), 'same');
  assert.equal(resolveMoveTarget(['root', 'docs', 'a.txt'], ['root', 'backup'], false), 'move');
  assert.equal(resolveMoveTarget(['root', 'docs'], ['root', 'backup'], true), 'move');
  assert.equal(resolveMoveTarget(['root', 'docs'], ['root', 'docs'], true), 'invalid');
  assert.equal(resolveMoveTarget(['root', 'docs'], ['root', 'docs', 'nested'], true), 'invalid');
  assert.equal(resolveMoveTarget(['root', 'docs'], ['SD', 'docs'], true), 'invalid');
  assert.equal(resolveMoveTarget([], ['root'], true), 'invalid');
});

test('selection helpers toggle, select all and reconcile names', () => {
  assert.deepEqual(toggleSelection([], 'a.txt'), ['a.txt']);
  assert.deepEqual(toggleSelection(['a.txt'], 'a.txt'), []);
  assert.deepEqual(toggleSelection(['a.txt'], 'b.txt'), ['a.txt', 'b.txt']);
  assert.deepEqual(toggleSelection(['a.txt'], 'a.txt', true), ['a.txt']);
  assert.deepEqual(toggleSelection(['a.txt', 'b.txt'], 'a.txt', false), ['b.txt']);

  const files = [{ name: 'a.txt' }, { name: 'b.txt' }];
  assert.deepEqual(selectAllFiles(files), ['a.txt', 'b.txt']);
  assert.deepEqual(reconcileSelection(['b.txt', 'gone.txt'], files), ['b.txt']);
});

test('archive name uses the current folder or storage fallback', () => {
  assert.equal(storageArchiveName(['root'], 'fs'), 'fs.zip');
  assert.equal(storageArchiveName(['SD', 'logs'], 'sd'), 'logs.zip');
  assert.equal(storageArchiveName(['root', 'my files?'], 'fs'), 'my-files.zip');
});
