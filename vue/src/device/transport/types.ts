export type TTransportState = 'idle' | 'connecting' | 'open' | 'closed';

export type TDeviceFrameHandler = (frame: ArrayBuffer) => void;

export interface ITransportCloseEvent {
  code: number;
  reason: string;
  wasClean: boolean;
}

export interface ITransportErrorEvent {
  error: unknown;
}

export interface IDeviceTransport {
  readonly state: TTransportState;
  readonly isOpen: boolean;
  connect(): void;
  disconnect(code?: number, reason?: string): void;
  send(frame: ArrayBuffer): void;
  subscribe(handler: TDeviceFrameHandler): () => void;
  onOpen(listener: () => void): () => void;
  onClose(listener: (event: ITransportCloseEvent) => void): () => void;
  onError(listener: (event: ITransportErrorEvent) => void): () => void;
  onStateChange(listener: (state: TTransportState) => void): () => void;
}
