import { onMounted, onUnmounted } from 'vue';

import { storeToRefs } from 'pinia';
import { getDeviceClient, useWebSocket } from '@/stores/WebSocket';

const STALE_CLOSE_CODE = 4000;
const STALE_CLOSE_REASON = 'stale';
const PING_INTERVAL_MS = 1000;
const INFO_RETRY_MS = 2000;
const INITIAL_CONNECT_DELAY_MS = 100;

export const reconnectDelay = (attempt: number): number => Math.min(30000, 1000 * 2 ** attempt);

export const useSocket = () => {
  const webSocket = useWebSocket();
  const { isConnect } = storeToRefs(webSocket);
  const client = getDeviceClient();

  let ping: ReturnType<typeof setInterval> | null = null;
  let lastInfoRequest = 0;
  let reconnectTimer: ReturnType<typeof setTimeout> | null = null;
  let reconnectAttempt = 0;
  let stopped = false;
  let unsubscribe: Array<() => void> = [];

  const clearReconnect = () => {
    if (reconnectTimer) {
      clearTimeout(reconnectTimer);
      reconnectTimer = null;
    }
  };

  const scheduleReconnect = () => {
    if (stopped) return;

    const delay = reconnectDelay(reconnectAttempt);
    reconnectAttempt += 1;
    clearReconnect();
    webSocket.onReconnecting();
    reconnectTimer = setTimeout(() => {
      reconnectTimer = null;
      connect();
    }, delay);
  };

  const connect = () => {
    if (stopped) return;

    if (reconnectAttempt > 0) webSocket.onReconnecting();
    else webSocket.onConnecting();

    client.connect();
  };

  const forceReconnect = () => {
    if (stopped) return;

    webSocket.onStale();
    // The transport drops the stale socket's late events after disconnect, so
    // its close cannot schedule a second reconnect.
    client.disconnect(STALE_CLOSE_CODE, STALE_CLOSE_REASON);
    scheduleReconnect();
  };

  onMounted(() => {
    stopped = false;
    unsubscribe = [
      client.onOpen(() => {
        if (stopped) return;
        reconnectAttempt = 0;
        webSocket.onopen();
      }),
      client.subscribe((message) => {
        if (!stopped) webSocket.onmessage(message);
      }),
      client.onClose((event) => {
        if (stopped) return;
        webSocket.onclose(event);
        if (event.code === 1000) return;
        scheduleReconnect();
      }),
      client.onError((event) => {
        if (!stopped) webSocket.onerror(event);
      }),
    ];

    ping = setInterval(() => {
      webSocket.onPing();

      if (webSocket.isStale && client.isOpen) {
        forceReconnect();
      }

      if (client.isOpen && !webSocket.infoLoaded && Date.now() - lastInfoRequest > INFO_RETRY_MS) {
        lastInfoRequest = Date.now();
        webSocket.requestInfo();
      }
    }, PING_INTERVAL_MS);
    reconnectTimer = setTimeout(() => {
      reconnectTimer = null;
      connect();
    }, INITIAL_CONNECT_DELAY_MS);
  });

  onUnmounted(() => {
    stopped = true;
    clearReconnect();
    if (ping) clearInterval(ping);
    for (const off of unsubscribe) off();
    unsubscribe = [];
    client.disconnect(1000);
    webSocket.disconnect();
  });
  return { isConnect };
};
