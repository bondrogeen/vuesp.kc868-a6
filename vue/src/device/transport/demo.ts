import type { IDeviceTransport, ITransportCloseEvent, ITransportErrorEvent, TDeviceFrameHandler, TTransportState } from './types';
import { SubscriptionSet } from './subscriptions';

export const DEMO_OPEN_DELAY_MS = 60;

export interface IDemoSessionSink {
  emitFrame(frame: ArrayBuffer): void;
}

export interface IDemoSession {
  handleFrame(frame: ArrayBuffer): void;
  close(): void;
}

export interface IDemoTransportBackend {
  open(sink: IDemoSessionSink): IDemoSession;
}

/**
 * In-browser demo transport. It follows the same contract as
 * `WebSocketTransport` and delegates protocol behavior to the demo backend.
 */
export class DemoTransport implements IDeviceTransport {
  private readonly backend: IDemoTransportBackend;
  private currentState: TTransportState = 'idle';
  private session: IDemoSession | null = null;
  private openTimer: ReturnType<typeof setTimeout> | null = null;
  private generation = 0;
  private readonly frames = new SubscriptionSet<[ArrayBuffer]>();
  private readonly opens = new SubscriptionSet<[]>();
  private readonly closes = new SubscriptionSet<[ITransportCloseEvent]>();
  private readonly errors = new SubscriptionSet<[ITransportErrorEvent]>();
  private readonly states = new SubscriptionSet<[TTransportState]>();

  constructor(backend: IDemoTransportBackend) {
    this.backend = backend;
  }

  get state(): TTransportState {
    return this.currentState;
  }

  get isOpen(): boolean {
    return this.currentState === 'open';
  }

  connect(): void {
    if (this.currentState === 'connecting' || this.currentState === 'open') return;

    const generation = ++this.generation;
    this.setState('connecting');
    this.openTimer = setTimeout(() => {
      this.openTimer = null;
      if (generation !== this.generation || this.currentState !== 'connecting') return;

      this.setState('open');
      this.opens.emit();
      if (generation !== this.generation || !this.isOpen) return;

      const sink: IDemoSessionSink = {
        emitFrame: (frame) => {
          if (generation !== this.generation || !this.isOpen) return;
          this.frames.emit(frame);
        },
      };

      try {
        this.session = this.backend.open(sink);
      } catch (error) {
        this.errors.emit({ error });
      }
    }, DEMO_OPEN_DELAY_MS);
  }

  disconnect(_code = 1000, _reason = ''): void {
    this.generation += 1;
    if (this.openTimer) {
      clearTimeout(this.openTimer);
      this.openTimer = null;
    }
    const session = this.session;
    this.session = null;
    this.setState('closed');
    session?.close();
  }

  send(frame: ArrayBuffer): void {
    if (this.currentState !== 'open' || !this.session) return;
    try {
      this.session.handleFrame(frame);
    } catch (error) {
      this.errors.emit({ error });
    }
  }

  subscribe(handler: TDeviceFrameHandler): () => void {
    return this.frames.add(handler);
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

  onStateChange(listener: (state: TTransportState) => void): () => void {
    return this.states.add(listener);
  }

  private setState(state: TTransportState): void {
    if (this.currentState === state) return;
    this.currentState = state;
    this.states.emit(state);
  }
}
