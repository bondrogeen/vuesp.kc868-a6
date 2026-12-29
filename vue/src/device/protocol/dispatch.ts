import { MODULES } from '@/generated/protocol';
import type { TMessage } from '@/generated/protocol';
import { compareSchemaMask } from '@/utils/schemaMask';
import { decodeMessage } from './codec';

const listOrDash = (modules: readonly string[]): string => (modules.length ? modules.join(', ') : '—');

export interface IProtocolDispatchContext {
  getDeviceModules(): readonly string[];
  onSchemaMismatch(details: string): void;
}

export interface IProtocolDispatcher {
  dispatch(frame: ArrayBuffer): TMessage | null;
  resetWarnings(): void;
}

/**
 * Decodes incoming frames and reports schema problems once per dispatcher.
 * A mismatched web build keeps sending the same frames, so repeating the
 * warning would only flood the console; undecodable frames are ignored.
 */
export const createProtocolDispatcher = (context: IProtocolDispatchContext): IProtocolDispatcher => {
  let maskReported = false;
  let decodeReported = false;

  return {
    dispatch(frame: ArrayBuffer): TMessage | null {
      if (!maskReported) {
        maskReported = true;
        const deviceModules = context.getDeviceModules();
        const check = compareSchemaMask(MODULES, Array.isArray(deviceModules) ? deviceModules : []);
        if (check.missing.length || check.extra.length) {
          const details = `нет в прошивке: ${listOrDash(check.missing)}; лишние: ${listOrDash(check.extra)}`;
          console.warn(
            `[ws] маска модулей не совпадает: веб-сборка ждёт [${listOrDash(MODULES)}], устройство отдаёт другую конфигурацию (${details}). Кадры могут не декодироваться.`,
          );
          context.onSchemaMismatch(details);
        }
      }

      try {
        return decodeMessage(frame);
      } catch (error) {
        if (!decodeReported) {
          decodeReported = true;
          console.warn(
            '[ws] кадр не декодирован: схема протокола не совпадает с прошивкой/веб-сборкой. Кадры пропускаются до совпадения версий.',
            error,
          );
        }
        return null;
      }
    },
    resetWarnings(): void {
      maskReported = false;
      decodeReported = false;
    },
  };
};
