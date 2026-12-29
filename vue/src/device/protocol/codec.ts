import { struct } from '@/assets/js/';
import { KEY } from '@/generated/protocol';
import type { IMessageMap, TKey, TMessage } from '@/generated/protocol';

/** Message names from the generated protocol (all keys of `IMessageMap`). */
export type TMessageName = keyof IMessageMap;

/** Numeric wire keys that have a message struct in the generated protocol. */
export type TMessageKeyValue = (typeof KEY)[TMessageName];

/** Typed `(key, payload?)` arguments derived from `IMessageMap`. */
export type TTypedMessageArgs = {
  [K in TMessageName]: [key: (typeof KEY)[K], payload?: Partial<IMessageMap[K]>];
}[TMessageName];

/** Loose frame encoder kept for existing `onSend(key, object?)` callers. */
export const encodeFrame = (key: TKey | number, object?: object): ArrayBuffer =>
  struct.set(key, object as Record<string, unknown> | undefined);

/** Typed frame encoder: payload shape is derived from the generated `IMessageMap`. */
export const encodeMessage = (...args: TTypedMessageArgs): ArrayBuffer => {
  const [key, payload] = args;
  return struct.set(key, payload as Record<string, unknown> | undefined);
};

/** Key-only request frame (1 byte, no struct padding). */
export const encodeRequest = (key: TMessageKeyValue): ArrayBuffer => struct.set(key);

export const decodeMessage = (frame: ArrayBuffer): TMessage | null => struct.get(frame) as TMessage | null;
