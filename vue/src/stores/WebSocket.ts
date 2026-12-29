import type { IWebSocket } from '../types/types.ts';
import { KEY } from '@/generated/protocol';
import type { TKey, TMessage } from '@/generated/protocol';
import type { TTypedMessageArgs } from '@/device/protocol/codec';
import { DeviceClient } from '@/device/DeviceClient';
import { createDeviceTransport } from '@/device/transport/registry';

import { defineStore } from 'pinia';
import { useWebSocketStore } from './WebSocketStore.ts';
import { useAppStore } from './AppStore.ts';

import { event } from '@/assets/js/';

const log = (...arg: any) => (process.env.NODE_ENV === 'development' ? console.log(arg) : null);

let deviceClient: DeviceClient | null = null;

const createAppDeviceClient = (): DeviceClient =>
  new DeviceClient(createDeviceTransport(), {
    getDeviceModules: () => useAppStore().modules,
    onSchemaMismatch: (details) => {
      const app = useAppStore();
      if (typeof app.setNotification === 'function') {
        app.setNotification({ color: 2, text: `Схема протокола не совпадает с прошивкой (${details}).` });
      }
    },
  });

/** Shared transport + protocol client for the current page. */
export const getDeviceClient = (): DeviceClient => {
  if (!deviceClient) deviceClient = createAppDeviceClient();
  return deviceClient;
};

export const resetDeviceClient = (): void => {
  deviceClient = null;
};

export const CONNECTION_STALE_MS = 30000;

const initialState = (): IWebSocket => ({
  connectionState: 'idle',
  pingClient: 0,
  pingDevice: 0,
  isInit: false,
  infoLoaded: false,
});

export const useWebSocket = defineStore('webSocket', {
  state: initialState,
  actions: {
    init() {
      this.infoLoaded = false;
      this.onSend(KEY.INFO);
      this.onSend(KEY.VARS);
      event.emit('init');
      this.isInit = true;
    },
    requestInfo() {
      const client = getDeviceClient();
      if (!client.isOpen) return;
      client.request(KEY.INFO);
    },
    onConnecting() {
      this.connectionState = 'connecting';
    },
    onReconnecting() {
      this.connectionState = 'reconnecting';
    },
    onStale() {
      if (this.connectionState !== 'connected') return;
      this.connectionState = 'stale';
      event.emit('connected', false);
    },
    disconnect() {
      this.connectionState = 'disconnected';
      event.emit('connected', false);
    },
    onopen() {
      this.connectionState = 'connected';
      this.pingDevice = Date.now();
      this.pingClient = Date.now();
      this.init();
      event.emit('connected', true);
    },
    onmessage(message: TMessage) {
      this.pingDevice = Date.now();
      const { object, key } = message;
      if (key !== KEY.PING) log(object, key);
      if (key === KEY.INFO) this.infoLoaded = true;
      useWebSocketStore().onMessage(message);
    },
    onclose(data: unknown) {
      this.disconnect();
      log(data);
    },
    onerror(data: unknown) {
      this.disconnect();
      log(data);
    },
    onSend(key: TKey | number, object?: object) {
      log(key, object);
      const client = getDeviceClient();
      if (client.isOpen && this.isConnect) client.sendFrame(key, object);
    },
    sendMessage(...args: TTypedMessageArgs): boolean {
      log(args[0], args[1]);
      const client = getDeviceClient();
      if (!client.isOpen || !this.isConnect) return false;
      return client.send(...args);
    },
    onPing() {
      this.pingClient = Date.now();
    },
  },
  getters: {
    isStale: (state) =>
      state.connectionState === 'connected' && state.pingClient - state.pingDevice >= CONNECTION_STALE_MS,
    isConnect: (state) =>
      state.connectionState === 'connected' && state.pingClient - state.pingDevice < CONNECTION_STALE_MS,
  },
});
