import test from 'node:test';
import assert from 'node:assert/strict';

import {
  PeerRpcError,
  createPeerRpcClient,
  parseEventsListPayload,
  peerRpcUrl,
} from './peerRpc.ts';

const PEER_ID = 0x00c49279;

const jsonResponse = (data: unknown, status = 200): Response =>
  new Response(JSON.stringify(data), {
    status,
    headers: { 'Content-Type': 'application/json' },
  });

test('events.list payload parses names and argument lists', () => {
  const events = parseEventsListPayload(
    '+btn:gpio,value\n+btn_c:gpio,value,count\n+heartbeat\n\n+time:hours,minutes\n',
  );
  assert.deepEqual(events, {
    btn: ['gpio', 'value'],
    btn_c: ['gpio', 'value', 'count'],
    heartbeat: [],
    time: ['hours', 'minutes'],
  });
});

test('peerRpcUrl builds decimal peer, command and optional page query', () => {
  assert.equal(
    peerRpcUrl(PEER_ID, 'events.list'),
    '/api/peer/rpc?peer=12882553&cmd=events.list',
  );
  assert.equal(
    peerRpcUrl(PEER_ID, 'events.list', 2),
    '/api/peer/rpc?peer=12882553&cmd=events.list&page=2',
  );
  assert.throws(() => peerRpcUrl(0, 'events.list'), PeerRpcError);
});

test('fetchEventsList collects a single page and exposes it through the cache', async () => {
  const requests: string[] = [];
  const client = createPeerRpcClient({
    fetchImpl: async (input) => {
      requests.push(String(input));
      return jsonResponse({
        state: true,
        status: 'ok',
        more: false,
        payload: '+btn:gpio,value\n+btn_c:gpio,value,count\n',
      });
    },
  });

  const events = await client.fetchEventsList(PEER_ID);
  assert.deepEqual(events, {
    btn: ['gpio', 'value'],
    btn_c: ['gpio', 'value', 'count'],
  });
  assert.deepEqual(requests, [
    `/api/peer/rpc?peer=${PEER_ID}&cmd=events.list`,
  ]);
  assert.deepEqual(client.getCachedEventsList(PEER_ID), events);
});

test('fetchEventsList follows more/nextPage and merges all pages', async () => {
  const requests: string[] = [];
  const client = createPeerRpcClient({
    fetchImpl: async (input) => {
      const url = String(input);
      requests.push(url);
      if (url.includes('page=1')) {
        return jsonResponse({
          state: true,
          status: 'ok',
          more: false,
          payload: '+time:hours,minutes\n',
        });
      }
      return jsonResponse({
        state: true,
        status: 'ok',
        more: true,
        nextPage: 1,
        payload: '+btn:gpio,value\n',
      });
    },
  });

  const events = await client.fetchEventsList(PEER_ID);
  assert.deepEqual(events, {
    btn: ['gpio', 'value'],
    time: ['hours', 'minutes'],
  });
  assert.deepEqual(requests, [
    `/api/peer/rpc?peer=${PEER_ID}&cmd=events.list`,
    `/api/peer/rpc?peer=${PEER_ID}&cmd=events.list&page=1`,
  ]);
});

test('RPC err reply maps the error code to a readable message', async () => {
  const client = createPeerRpcClient({
    fetchImpl: async () =>
      jsonResponse({
        state: false,
        status: 'err',
        code: 'range',
        text: 'page out of range',
      }),
  });
  await assert.rejects(
    () => client.fetchEventsList(PEER_ID),
    (error: unknown) => {
      assert.ok(error instanceof PeerRpcError);
      assert.equal(error.code, 'range');
      assert.equal(error.message, 'page out of range');
      return true;
    },
  );
});

test('RPC err reply without text uses the code mapping', async () => {
  const client = createPeerRpcClient({
    fetchImpl: async () =>
      jsonResponse({ state: false, status: 'err', code: 'unknown' }),
  });
  await assert.rejects(
    () => client.fetchEventsList(PEER_ID),
    (error: unknown) => {
      assert.ok(error instanceof PeerRpcError);
      assert.equal(error.message, 'Unknown command');
      return true;
    },
  );
});

test('HTTP proxy errors map offline, timeout, busy and peer to readable messages', async () => {
  const cases: ReadonlyArray<[number, string, string]> = [
    [503, 'offline', 'Device is offline'],
    [504, 'timeout', 'Peer did not respond'],
    [409, 'busy', 'Peer RPC is busy'],
    [404, 'peer', 'Peer not found'],
    [400, 'cmd', 'Command is not allowed'],
  ];
  for (const [status, token, message] of cases) {
    const client = createPeerRpcClient({
      fetchImpl: async () => jsonResponse({ state: false, error: token }, status),
    });
    await assert.rejects(
      () => client.fetchEventsList(PEER_ID),
      (error: unknown) => {
        assert.ok(error instanceof PeerRpcError);
        assert.equal(error.code, token);
        assert.equal(error.status, status);
        assert.equal(error.message, message);
        return true;
      },
    );
  }
});

test('aborted request reports a timeout message', async () => {
  const client = createPeerRpcClient({
    fetchImpl: async () => {
      const error = new Error('aborted');
      error.name = 'AbortError';
      throw error;
    },
  });
  await assert.rejects(
    () => client.fetchEventsList(PEER_ID),
    (error: unknown) => {
      assert.ok(error instanceof PeerRpcError);
      assert.equal(error.code, 'timeout');
      assert.equal(error.message, 'Peer did not respond');
      return true;
    },
  );
});

test('network failure reports the device as offline', async () => {
  const client = createPeerRpcClient({
    fetchImpl: async () => {
      throw new TypeError('fetch failed');
    },
  });
  await assert.rejects(
    () => client.fetchEventsList(PEER_ID),
    (error: unknown) => {
      assert.ok(error instanceof PeerRpcError);
      assert.equal(error.code, 'offline');
      assert.equal(error.message, 'Device is offline');
      return true;
    },
  );
});

test('malformed JSON and page loops are rejected as protocol errors', async () => {
  const malformed = createPeerRpcClient({
    fetchImpl: async () =>
      new Response('not json', {
        status: 200,
        headers: { 'Content-Type': 'application/json' },
      }),
  });
  await assert.rejects(
    () => malformed.fetchEventsList(PEER_ID),
    (error: unknown) => error instanceof PeerRpcError && error.code === 'protocol',
  );

  const looping = createPeerRpcClient({
    fetchImpl: async () =>
      jsonResponse({
        state: true,
        status: 'ok',
        more: true,
        nextPage: 1,
        payload: '+btn:gpio,value\n',
      }),
  });
  await assert.rejects(
    () => looping.fetchEventsList(PEER_ID),
    (error: unknown) => error instanceof PeerRpcError && error.code === 'protocol',
  );
});

test('short cache serves repeat lookups and refetches after TTL or force', async () => {
  let now = 1000;
  let calls = 0;
  const client = createPeerRpcClient({
    now: () => now,
    cacheTtlMs: 5000,
    fetchImpl: async () => {
      calls += 1;
      return jsonResponse({
        state: true,
        status: 'ok',
        more: false,
        payload: `+btn:${calls > 1 ? 'gpio' : 'pin'},value\n`,
      });
    },
  });

  const first = await client.fetchEventsList(PEER_ID);
  assert.deepEqual(first.btn, ['pin', 'value']);
  now += 1000;
  const cached = await client.fetchEventsList(PEER_ID);
  assert.deepEqual(cached.btn, ['pin', 'value']);
  assert.equal(calls, 1);

  const forced = await client.fetchEventsList(PEER_ID, { force: true });
  assert.deepEqual(forced.btn, ['gpio', 'value']);
  assert.equal(calls, 2);

  now += 6000;
  assert.equal(client.getCachedEventsList(PEER_ID), null);
  const expired = await client.fetchEventsList(PEER_ID);
  assert.deepEqual(expired.btn, ['gpio', 'value']);
  assert.equal(calls, 3);
});
