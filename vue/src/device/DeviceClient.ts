import type { TKey, TMessage } from '@/generated/protocol';
import { encodeFrame, encodeMessage, encodeRequest } from './protocol/codec';
import type { TMessageKeyValue, TTypedMessageArgs } from './protocol/codec';
import { createProtocolDispatcher } from './protocol/dispatch';
import type { IProtocolDispatcher } from './protocol/dispatch';
import { SubscriptionSet } from './transport/subscriptions';
import type { IDeviceTransport, ITransportCloseEvent, ITransportErrorEvent, TTransportState } from './transport/types';

export type TDeviceClientState = TTransportState;
export type TDeviceMessageListener = (message: TMessage) => void;

export interface IDeviceClientOptions {
  getDeviceModules(): readonly string[];
  onSchemaMismatch(details: string): void;
}

/**
 * Thin client over a device transport and the binary protocol codec.
 * Knows nothing about Vue or Pinia, so it can be tested with any transport.
 */
export class DeviceClient {
  private readonly transport: IDeviceTransport;
  private readonly dispatcher: IProtocolDispatcher;
  private readonly messages = new SubscriptionSet<[TMessage]>();
  private readonly opens = new SubscriptionSet<[]>();
  private readonly closes = new SubscriptionSet<[ITransportCloseEvent]>();
  private readonly errors = new SubscriptionSet<[ITransportErrorEvent]>();
  private readonly states = new SubscriptionSet<[TDeviceClientState]>();

  constructor(transport: IDeviceTransport, options: IDeviceClientOptions) {
    this.transport = transport;
    this.dispatcher = createProtocolDispatcher(options);

    this.transport.subscribe((frame) => {
      const message = this.dispatcher.dispatch(frame);
      if (message) this.messages.emit(message);
    });
    this.transport.onOpen(() => this.opens.emit());
    this.transport.onClose((event) => this.closes.emit(event));
    this.transport.onError((event) => this.errors.emit(event));
    this.transport.onStateChange((state) => this.states.emit(state));
  }

  get state(): TDeviceClientState {
    return this.transport.state;
  }

  get isOpen(): boolean {
    return this.transport.isOpen;
  }

  connect(): void {
    this.transport.connect();
  }

  disconnect(code = 1000, reason = ''): void {
    this.transport.disconnect(code, reason);
  }

  /** Typed send derived from the generated protocol: `send(KEY.PORT, payload)`. */
  send(...args: TTypedMessageArgs): boolean {
    if (!this.transport.isOpen) return false;
    return this.write(encodeMessage(...args));
  }

  /** Typed key-only request frame: `request(KEY.INFO)`. */
  request(key: TMessageKeyValue): boolean {
    if (!this.transport.isOpen) return false;
    return this.write(encodeRequest(key));
  }

  /** Loose send for existing `onSend(key, object?)` callers and service helpers. */
  sendFrame(key: TKey | number, object?: object): boolean {
    if (!this.transport.isOpen) return false;
    return this.write(encodeFrame(key, object));
  }

  subscribe(listener: TDeviceMessageListener): () => void {
    return this.messages.add(listener);
  }

  onOpen(listener: () => void): () => void {
    return this.opens.add(listener);
  }

  onClose(listener: (event: ITransportCloseEvent) => void): () => void {
    return this.closes.add(listener);
  }

  onError(listener: (event: ITransportErrorEvent) => void): () => void {
    return this.errors.add(listener);
  }

  onStateChange(listener: (state: TDeviceClientState) => void): () => void {
    return this.states.add(listener);
  }

  private write(frame: ArrayBuffer): boolean {
    if (!this.transport.isOpen) return false;
    this.transport.send(frame);
    return true;
  }
}
