import test from 'node:test';
import assert from 'node:assert/strict';

import { createDeviceBlockStorage } from 'vuesp-components/components';

const withFetch = async (
  fetchImpl: () => Promise<Response>,
  run: () => Promise<void>,
): Promise<void> => {
  const original = globalThis.fetch;
  globalThis.fetch = fetchImpl;
  try {
    await run();
  } finally {
    globalThis.fetch = original;
  }
};

test('createDeviceBlockStorage reads the current device block format', async () => {
  const storage = createDeviceBlockStorage('/tmp/blocks.json');

  await withFetch(
    async () =>
      new Response(JSON.stringify({ v: 1, b: [{ i: 'b1', t: 'energy', m: {} }] }), { status: 200 }),
    async () => {
      const blocks = await storage.read();

      assert.equal(blocks.length, 1);
      assert.equal(blocks[0]?.id, 'b1');
      assert.equal(blocks[0]?.type, 'energy');
      assert.deepEqual(blocks[0]?.bindings, {});
    },
  );
});

test('createDeviceBlockStorage rejects the legacy array format', async () => {
  const storage = createDeviceBlockStorage('/tmp/blocks.json');

  await withFetch(
    async () =>
      new Response(JSON.stringify([{ id: 'b1', type: 'energy', bindings: {} }]), {
        status: 200,
      }),
    async () => {
      assert.deepEqual(await storage.read(), []);
    },
  );
});

test('createDeviceBlockStorage returns an empty list on a non-ok response', async () => {
  const storage = createDeviceBlockStorage('/tmp/blocks.json');

  await withFetch(
    async () => new Response('error', { status: 500 }),
    async () => {
      assert.deepEqual(await storage.read(), []);
    },
  );
});

test('createDeviceBlockStorage returns an empty list when fetch rejects', async () => {
  const storage = createDeviceBlockStorage('/tmp/blocks.json');

  await withFetch(
    async () => {
      throw new Error('network error');
    },
    async () => {
      assert.deepEqual(await storage.read(), []);
    },
  );
});
