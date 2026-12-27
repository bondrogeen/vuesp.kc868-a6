export {
  findUartChannel,
  getActiveModbusUartChannel,
  getActiveSerialUartChannel,
  getAssignedUartChannels,
  isModbusUartActive,
  isSerialUartActive,
  isUartChannelBusy,
  UART_OWNER_FREE,
  UART_OWNER_I2C,
  UART_OWNER_USB_BRIDGE,
  UART_ROLE_DE,
  UART_ROLE_RX,
  UART_ROLE_TX,
} from 'vuesp-components/helpers';
export type {
  IUartChannel,
  IUartModbusState,
  IUartPort,
  IUartSerialState,
} from 'vuesp-components/helpers';
