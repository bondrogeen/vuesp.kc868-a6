import type { IListItem, IPort } from '@/types';

export type TGpioRole = 'input' | 'output' | 'pwm' | 'adc' | 'dac' | 'onewire' | 'disabled' | 'none';

export type TGpioBadgeColor = 'gray' | 'cyan' | 'green' | 'amber' | 'red';

export type TGpioBadgeVariant = 'soft' | 'outline';

export interface IGpioMenuEntry extends IListItem<number> {
  icon: string;
}

export interface IGpioMode {
  name: string;
  value: number;
  descriptionKey: string;
}

export interface IGpioInterrupt {
  name: string;
  value: number;
}

export interface IGpioRoleStyle {
  bar: string;
  badgeColor: TGpioBadgeColor;
  badgeVariant: TGpioBadgeVariant;
}

export interface IGpioModeBadgesProps {
  port: IPort;
  compact?: boolean;
}

export interface IGpioPortValueProps {
  port: IPort;
}

export interface IGpioPortValueEmits {
  value: [port: IPort, value: number];
}

export interface IGpioPortRowProps {
  port: IPort;
  isExpanded?: boolean;
}

export interface IGpioPortRowEmits {
  toggle: [gpio: number];
  value: [port: IPort, value: number];
  mode: [port: IPort, value: number];
  interrupt: [port: IPort, value: number];
  isButton: [port: IPort, value: boolean];
}
