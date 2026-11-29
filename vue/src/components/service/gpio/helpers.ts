import { PORT } from '@/generated/protocol';
import type { IPort } from '@/types';
import type { IGpioInterrupt, IGpioMode, IGpioRoleStyle, TGpioRole } from './types';

export const GPIO_PWM_MAX = 255;
export const GPIO_ADC_MAX = 4095;

export const GPIO_INTERRUPT_CHANGE = 3;

export const GPIO_MODES: IGpioMode[] = [
  { name: 'INPUT', value: PORT.INPUT, descriptionKey: 'gpio.mode.input' },
  { name: 'INPUT_PULLUP', value: PORT.INPUT_PULLUP, descriptionKey: 'gpio.mode.inputPullup' },
  { name: 'OUTPUT', value: PORT.OUTPUT, descriptionKey: 'gpio.mode.output' },
  { name: 'OUTPUT_OPEN_DRAIN', value: PORT.OUTPUT_OPEN_DRAIN, descriptionKey: 'gpio.mode.outputOpenDrain' },
  { name: 'PWM', value: PORT.PWM, descriptionKey: 'gpio.mode.pwm' },
  { name: 'ONEWIRE', value: PORT.ONEWIRE, descriptionKey: 'gpio.mode.onewire' },
  { name: 'ADC', value: PORT.ADC, descriptionKey: 'gpio.mode.adc' },
  { name: 'DAC', value: PORT.DAC, descriptionKey: 'gpio.mode.dac' },
];

export const GPIO_INTERRUPTS: IGpioInterrupt[] = [
  { name: 'OFF', value: 0 },
  { name: 'RISING', value: 1 },
  { name: 'FALLING', value: 2 },
  { name: 'CHANGE', value: 3 },
];

const ROLE_STYLES: Record<TGpioRole, IGpioRoleStyle> = {
  input: { bar: 'bg-cyan-main', badgeColor: 'cyan', badgeVariant: 'soft' },
  output: { bar: 'bg-green-main', badgeColor: 'green', badgeVariant: 'soft' },
  pwm: { bar: 'bg-amber-main/80', badgeColor: 'amber', badgeVariant: 'soft' },
  adc: { bar: 'bg-amber-main/60', badgeColor: 'amber', badgeVariant: 'outline' },
  dac: { bar: 'bg-amber-main', badgeColor: 'amber', badgeVariant: 'soft' },
  onewire: { bar: 'bg-green-main/60', badgeColor: 'green', badgeVariant: 'outline' },
  disabled: { bar: 'bg-gray-main/30', badgeColor: 'gray', badgeVariant: 'soft' },
  none: { bar: 'bg-gray-main/30', badgeColor: 'gray', badgeVariant: 'soft' },
};

export const getPortRole = (port: IPort): TGpioRole => {
  if (port.disabled) return 'disabled';

  switch (port.mode) {
    case PORT.INPUT:
    case PORT.INPUT_PULLUP:
      return 'input';
    case PORT.OUTPUT:
    case PORT.OUTPUT_OPEN_DRAIN:
      return 'output';
    case PORT.PWM:
      return 'pwm';
    case PORT.ADC:
      return 'adc';
    case PORT.DAC:
      return 'dac';
    case PORT.ONEWIRE:
      return 'onewire';
    default:
      return 'none';
  }
};

export const getRoleStyle = (role: TGpioRole): IGpioRoleStyle => ROLE_STYLES[role];

export const getAvailableModes = (port: IPort): IGpioMode[] =>
  GPIO_MODES.filter((mode) => ((port.list || 0) & mode.value) !== 0);

export const getModeLabel = (port: IPort): string => GPIO_MODES.find((mode) => mode.value === port.mode)?.name ?? '';

export const getModeDescriptionKey = (port: IPort): string =>
  GPIO_MODES.find((mode) => mode.value === port.mode)?.descriptionKey ?? '';

export const getInterruptLabel = (port: IPort): string =>
  GPIO_INTERRUPTS.find((interrupt) => interrupt.value === port.interrupt)?.name ?? 'OFF';

export const isInputPort = (port: IPort): boolean => port.mode === PORT.INPUT || port.mode === PORT.INPUT_PULLUP;

export const isPwmPort = (port: IPort): boolean => port.mode === PORT.PWM;

export const isAdcPort = (port: IPort): boolean => port.mode === PORT.ADC;

export const isDacPort = (port: IPort): boolean => port.mode === PORT.DAC;

export const isOneWirePort = (port: IPort): boolean => port.mode === PORT.ONEWIRE;

export const isAnalogOutput = (port: IPort): boolean => isPwmPort(port) || isDacPort(port);

export const isValueVisible = (port: IPort): boolean =>
  !port.disabled && !isOneWirePort(port) && getPortRole(port) !== 'none';

export const hasPortSettings = (port: IPort): boolean => {
  if (port.disabled) return false;
  if (isInputPort(port)) return true;

  return getAvailableModes(port).length > 1;
};

export const getSingleModeCapabilityKey = (port: IPort): string => {
  if (port.disabled || getAvailableModes(port).length !== 1) return '';

  const role = getPortRole(port);

  if (role === 'adc' || role === 'input') return 'gpio.onlyInput';
  if (role === 'dac' || role === 'pwm' || role === 'output') return 'gpio.onlyOutput';

  return '';
};

export const getLedClass = (port: IPort): string => {
  const role = getPortRole(port);

  if (role === 'disabled' || role === 'none') return 'bg-gray-main/40';
  if (role === 'adc') return 'bg-amber-main ring-2 ring-amber-main/20';
  if (role === 'onewire') return 'bg-green-main/70 ring-2 ring-green-main/10';

  if (!port.value) return 'bg-gray-main/50';
  if (role === 'pwm' || role === 'dac') return 'bg-amber-main ring-2 ring-amber-main/20';

  return 'bg-green-main ring-2 ring-green-main/20';
};

const clampPercent = (value: number, max: number): number => {
  if (!Number.isFinite(value) || value <= 0) return 0;
  if (value >= max) return 100;

  return (value / max) * 100;
};

export const getPercent = (value: number, max: number): number => clampPercent(value, max);

export const getValueMax = (port: IPort): number => (isAdcPort(port) ? GPIO_ADC_MAX : GPIO_PWM_MAX);
