import test from 'node:test';
import assert from 'node:assert/strict';

import {
  UART_OWNER_FREE,
  UART_OWNER_USB_BRIDGE,
  UART_ROLE_DE,
  UART_ROLE_RX,
  UART_ROLE_TX,
  findUartChannel,
  getActiveModbusUartChannel,
  getActiveSerialUartChannel,
  getAssignedUartChannels,
  isUartChannelBusy,
} from './uart.ts';

test('getAssignedUartChannels groups shared owner=0 UART pins by channel', () => {
  const channels = getAssignedUartChannels([
    { gpio: 16, role: UART_ROLE_RX, channel: 1, owner: UART_OWNER_FREE },
    { gpio: 17, role: UART_ROLE_TX, channel: 1, owner: UART_OWNER_FREE },
    { gpio: 4, role: UART_ROLE_DE, channel: 1, owner: UART_OWNER_FREE },
    { gpio: 18, role: UART_ROLE_RX, channel: 2, owner: UART_OWNER_FREE },
    { gpio: 19, role: UART_ROLE_TX, channel: 2, owner: UART_OWNER_FREE },
  ]);

  assert.deepEqual(channels, [
    { channel: 1, rxPin: 16, txPin: 17, dePin: 4 },
    { channel: 2, rxPin: 18, txPin: 19, dePin: null },
  ]);
});

test('getAssignedUartChannels skips incomplete, duplicate, invalid owner and USB bridge channels', () => {
  const channels = getAssignedUartChannels([
    { gpio: 16, role: UART_ROLE_RX, channel: 1, owner: UART_OWNER_FREE },
    { gpio: 17, role: UART_ROLE_TX, channel: 2, owner: 1 },
    { gpio: 18, role: UART_ROLE_RX, channel: 2, owner: 1 },
    { gpio: 19, role: UART_ROLE_TX, channel: 2, owner: UART_OWNER_USB_BRIDGE },
    { gpio: 20, role: UART_ROLE_RX, channel: 2, owner: UART_OWNER_FREE },
  ]);

  assert.deepEqual(channels, []);
});

test('getAssignedUartChannels rejects a channel with duplicate role pins', () => {
  const channels = getAssignedUartChannels([
    { gpio: 16, role: UART_ROLE_RX, channel: 1, owner: UART_OWNER_FREE },
    { gpio: 17, role: UART_ROLE_RX, channel: 1, owner: UART_OWNER_FREE },
    { gpio: 18, role: UART_ROLE_TX, channel: 1, owner: UART_OWNER_FREE },
  ]);

  assert.deepEqual(channels, []);
});

test('findUartChannel resolves only assigned channels', () => {
  const ports = [
    { gpio: 16, role: UART_ROLE_RX, channel: 1, owner: UART_OWNER_FREE },
    { gpio: 17, role: UART_ROLE_TX, channel: 1, owner: UART_OWNER_FREE },
  ];

  assert.deepEqual(findUartChannel(ports, 1), {
    channel: 1,
    rxPin: 16,
    txPin: 17,
    dePin: null,
  });
  assert.equal(findUartChannel(ports, 2), undefined);
  assert.equal(findUartChannel(ports, 0), undefined);
});

test('isUartChannelBusy detects a channel selected by another module', () => {
  assert.equal(isUartChannelBusy(1, 1), true);
  assert.equal(isUartChannelBusy(1, 2), false);
  assert.equal(isUartChannelBusy(1, null), false);
  assert.equal(isUartChannelBusy(0, 0), false);
});

test('getActiveSerialUartChannel requires enabled and running serial', () => {
  assert.equal(getActiveSerialUartChannel({ channel: 1, enabled: 1, status: 1 }), 1);
  assert.equal(getActiveSerialUartChannel({ channel: 1, enabled: 0, status: 0 }), null);
  assert.equal(getActiveSerialUartChannel({ channel: 1, enabled: 1, status: 0 }), null);
  assert.equal(getActiveSerialUartChannel({ channel: 0, enabled: 1, status: 1 }), null);
  assert.equal(getActiveSerialUartChannel(undefined), null);
});

test('getActiveModbusUartChannel requires a non-zero role', () => {
  assert.equal(getActiveModbusUartChannel({ channel: 2, role: 1 }), 2);
  assert.equal(getActiveModbusUartChannel({ channel: 2, role: 2 }), 2);
  assert.equal(getActiveModbusUartChannel({ channel: 2, role: 0 }), null);
  assert.equal(getActiveModbusUartChannel({ channel: 0, role: 1 }), null);
  assert.equal(getActiveModbusUartChannel(undefined), null);
});

test('disabled module does not block a channel and released channel switches to the other module', () => {
  const serialOff = { channel: 1, enabled: 0, status: 0 };
  const modbusOff = { channel: 1, role: 0 };

  assert.equal(isUartChannelBusy(1, getActiveModbusUartChannel(modbusOff)), false);
  assert.equal(isUartChannelBusy(1, getActiveSerialUartChannel(serialOff)), false);

  const serialOn = { channel: 1, enabled: 1, status: 1 };
  assert.equal(isUartChannelBusy(1, getActiveSerialUartChannel(serialOn)), true);

  // After Serial disconnects, Modbus can occupy the same channel.
  const serialReleased = { channel: 1, enabled: 0, status: 0 };
  const modbusOn = { channel: 1, role: 2 };
  assert.equal(isUartChannelBusy(1, getActiveSerialUartChannel(serialReleased)), false);
  assert.equal(isUartChannelBusy(1, getActiveModbusUartChannel(modbusOn)), true);

  // After Modbus disconnects, the channel is free for Serial again.
  const modbusReleased = { channel: 1, role: 0 };
  assert.equal(isUartChannelBusy(1, getActiveModbusUartChannel(modbusReleased)), false);
});
