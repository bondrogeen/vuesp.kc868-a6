import type { IDeviceTransport } from './types';
import { WebSocketTransport } from './websocket';

export type TDeviceTransportFactory = () => IDeviceTransport;

const defaultFactory: TDeviceTransportFactory = () => new WebSocketTransport();

let transportFactory: TDeviceTransportFactory = defaultFactory;

/** Selects the transport used by the device client (WebSocket by default, DemoTransport in demo mode). */
export const registerDeviceTransport = (factory: TDeviceTransportFactory): void => {
  transportFactory = factory;
};

export const resetDeviceTransport = (): void => {
  transportFactory = defaultFactory;
};

export const createDeviceTransport = (): IDeviceTransport => transportFactory();
