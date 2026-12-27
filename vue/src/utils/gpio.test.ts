import test from 'node:test';
import assert from 'node:assert/strict';

import {
  PORT_MODES,
  PORT_OWNERS,
  PORT_ROLES,
  buildPortModePatch,
  decodeServiceModeValue,
  getPinOrdinaryModeValues,
  getPinServiceModes,
  getServiceModeValue,
  isHiddenReservedReason,
  validateGpioServicePorts,
} from './gpio.ts';
import type {
  IGpioPinInfo,
  IGpioPinMap,
  IGpioServicePort,
  IGpioUartInfo,
} from './gpio.ts';

const pin = (
  gpio: number,
  capabilities: string[],
  options: { reserved?: boolean; reason?: string | null } = {},
): IGpioPinInfo => ({
  gpio,
  capabilities,
  reserved: options.reserved ?? false,
  reason: options.reason ?? null,
});

const uart = (id: number, overrides: Partial<IGpioUartInfo> = {}): IGpioUartInfo => ({
  id,
  name: `UART${id}`,
  system: false,
  rx: true,
  tx: true,
  txOnly: false,
  ...overrides,
});

const makePinMap = (overrides: Partial<IGpioPinMap> = {}): IGpioPinMap => ({
  i2c: { supported: true, frequencies: [100000, 400000] },
  uarts: [uart(0, { system: true }), uart(1), uart(2)],
  pins: [],
  ...overrides,
});

const port = (
  gpio: number,
  overrides: Partial<IGpioServicePort> = {},
): IGpioServicePort => ({
  gpio,
  mode: PORT_MODES.NONE,
  role: PORT_ROLES.GPIO,
  owner: PORT_OWNERS.FREE,
  channel: 0,
  disabled: 0,
  list: 0,
  interrupt: 0,
  isButton: 0,
  ...overrides,
});

const ALL_MODES =
  PORT_MODES.INPUT |
  PORT_MODES.INPUT_PULLUP |
  PORT_MODES.OUTPUT |
  PORT_MODES.OUTPUT_OPEN_DRAIN |
  PORT_MODES.PWM |
  PORT_MODES.ONEWIRE |
  PORT_MODES.ADC |
  PORT_MODES.DAC;

test('ordinary modes combine port.list and pin capabilities', () => {
  const map = makePinMap({
    pins: [
      pin(2, ['input', 'output', 'bidirectional', 'adc', 'dac', 'pwm', 'onewire']),
      pin(3, ['input', 'adc']),
      pin(4, ['input'], { reserved: true, reason: 'rtc' }),
    ],
  });

  assert.deepEqual(getPinOrdinaryModeValues(port(2, { list: ALL_MODES }), map), [
    PORT_MODES.INPUT,
    PORT_MODES.INPUT_PULLUP,
    PORT_MODES.OUTPUT,
    PORT_MODES.OUTPUT_OPEN_DRAIN,
    PORT_MODES.PWM,
    PORT_MODES.ONEWIRE,
    PORT_MODES.ADC,
    PORT_MODES.DAC,
  ]);

  assert.deepEqual(getPinOrdinaryModeValues(port(3, { list: ALL_MODES }), map), [
    PORT_MODES.INPUT,
    PORT_MODES.INPUT_PULLUP,
    PORT_MODES.ADC,
  ]);

  assert.deepEqual(getPinOrdinaryModeValues(port(4, { list: ALL_MODES }), map), []);
});

test('ordinary modes fall back to port.list without a pin map', () => {
  const p = port(2, { list: PORT_MODES.INPUT | PORT_MODES.OUTPUT | PORT_MODES.PWM });
  assert.deepEqual(getPinOrdinaryModeValues(p, undefined), [
    PORT_MODES.INPUT,
    PORT_MODES.OUTPUT,
    PORT_MODES.PWM,
  ]);
});

test('service modes respect UART capabilities, I2C and USB bridge channels', () => {
  const map = makePinMap({
    pins: [
      pin(2, [
        'input',
        'output',
        'bidirectional',
        'interrupt',
        'uart_rx',
        'uart_tx',
        'i2c_sda',
        'i2c_scl',
      ]),
      pin(3, ['input', 'adc', 'interrupt', 'uart_rx']),
      pin(4, ['input', 'output', 'uart_tx', 'i2c_sda'], { reserved: true, reason: 'system-uart' }),
    ],
  });

  assert.deepEqual(
    getPinServiceModes(2, map).map((mode) => [mode.role, mode.channel]),
    [
      [PORT_ROLES.I2C_SDA, 0],
      [PORT_ROLES.I2C_SCL, 0],
      [PORT_ROLES.UART_TX, 1],
      [PORT_ROLES.UART_RX, 1],
      [PORT_ROLES.UART_DE, 1],
      [PORT_ROLES.UART_TX, 2],
      [PORT_ROLES.UART_RX, 2],
      [PORT_ROLES.UART_DE, 2],
    ],
  );

  assert.deepEqual(
    getPinServiceModes(3, map).map((mode) => [mode.role, mode.channel]),
    [
      [PORT_ROLES.UART_RX, 1],
      [PORT_ROLES.UART_RX, 2],
    ],
  );

  assert.deepEqual(
    getPinServiceModes(2, map, { i2cEnabled: false, usbChannels: [1] }).map((mode) => [
      mode.role,
      mode.channel,
    ]),
    [
      [PORT_ROLES.UART_TX, 2],
      [PORT_ROLES.UART_RX, 2],
      [PORT_ROLES.UART_DE, 2],
    ],
  );

  assert.deepEqual(getPinServiceModes(4, map), []);
});

test('tx-only UART controller exposes TX and no RX or DE', () => {
  const map = makePinMap({
    uarts: [
      uart(0, { system: true }),
      uart(1, { rx: false, txOnly: true }),
    ],
    pins: [pin(2, ['input', 'output', 'bidirectional', 'uart_tx', 'i2c_sda', 'i2c_scl'])],
  });

  assert.deepEqual(
    getPinServiceModes(2, map).map((mode) => [mode.role, mode.channel]),
    [
      [PORT_ROLES.I2C_SDA, 0],
      [PORT_ROLES.I2C_SCL, 0],
      [PORT_ROLES.UART_TX, 1],
    ],
  );
});

test('service mode values encode role and channel and select the right port fields', () => {
  const i2cSda = getServiceModeValue(PORT_ROLES.I2C_SDA, 0);
  const i2cScl = getServiceModeValue(PORT_ROLES.I2C_SCL, 0);
  const uart1Tx = getServiceModeValue(PORT_ROLES.UART_TX, 1);
  const uart2Rx = getServiceModeValue(PORT_ROLES.UART_RX, 2);
  const uart2De = getServiceModeValue(PORT_ROLES.UART_DE, 2);

  assert.deepEqual(decodeServiceModeValue(i2cSda), { role: PORT_ROLES.I2C_SDA, channel: 0 });
  assert.deepEqual(decodeServiceModeValue(i2cScl), { role: PORT_ROLES.I2C_SCL, channel: 0 });
  assert.deepEqual(decodeServiceModeValue(uart1Tx), { role: PORT_ROLES.UART_TX, channel: 1 });
  assert.deepEqual(decodeServiceModeValue(uart2Rx), { role: PORT_ROLES.UART_RX, channel: 2 });
  assert.deepEqual(decodeServiceModeValue(uart2De), { role: PORT_ROLES.UART_DE, channel: 2 });
  assert.equal(decodeServiceModeValue(PORT_MODES.PWM), null);

  const plain = port(2, { mode: PORT_MODES.INPUT });

  assert.deepEqual(buildPortModePatch(plain, i2cSda), {
    role: PORT_ROLES.I2C_SDA,
    owner: PORT_OWNERS.I2C,
    channel: 0,
    mode: PORT_MODES.NONE,
    disabled: 1,
    interrupt: 0,
    isButton: 0,
  });

  assert.deepEqual(buildPortModePatch(plain, i2cScl), {
    role: PORT_ROLES.I2C_SCL,
    owner: PORT_OWNERS.I2C,
    channel: 0,
    mode: PORT_MODES.NONE,
    disabled: 1,
    interrupt: 0,
    isButton: 0,
  });

  assert.deepEqual(buildPortModePatch(plain, uart2De), {
    role: PORT_ROLES.UART_DE,
    owner: PORT_OWNERS.FREE,
    channel: 2,
    mode: PORT_MODES.NONE,
    disabled: 1,
    interrupt: 0,
    isButton: 0,
  });

  const servicePort = port(2, {
    role: PORT_ROLES.I2C_SDA,
    owner: PORT_OWNERS.I2C,
    channel: 0,
    mode: PORT_MODES.NONE,
    disabled: 1,
  });

  assert.deepEqual(buildPortModePatch(servicePort, PORT_MODES.OUTPUT), {
    role: PORT_ROLES.GPIO,
    owner: PORT_OWNERS.FREE,
    channel: 0,
    mode: PORT_MODES.OUTPUT,
    disabled: 0,
    interrupt: 0,
    isButton: 0,
  });

  assert.deepEqual(buildPortModePatch(servicePort, 0), {
    role: PORT_ROLES.GPIO,
    owner: PORT_OWNERS.FREE,
    channel: 0,
    mode: PORT_MODES.INPUT,
    disabled: 0,
    interrupt: 0,
    isButton: 0,
  });
});

test('hidden reserved reasons skip flash, PSRAM and unavailable pins only', () => {
  assert.equal(isHiddenReservedReason('flash'), true);
  assert.equal(isHiddenReservedReason('psram'), true);
  assert.equal(isHiddenReservedReason('unavailable'), true);
  assert.equal(isHiddenReservedReason('system-uart'), false);
  assert.equal(isHiddenReservedReason('usb'), false);
  assert.equal(isHiddenReservedReason('rtc'), false);
  assert.equal(isHiddenReservedReason(null), false);
});

const validationMap = (): IGpioPinMap =>
  makePinMap({
    pins: [
      pin(4, ['input', 'output', 'bidirectional', 'i2c_sda'], { reserved: true, reason: 'board-i2c' }),
      pin(5, ['input', 'output', 'bidirectional', 'i2c_scl']),
      pin(10, ['input', 'output', 'bidirectional', 'uart_rx', 'uart_tx', 'i2c_sda', 'i2c_scl']),
      pin(11, ['input', 'output', 'bidirectional', 'uart_rx', 'uart_tx', 'i2c_sda', 'i2c_scl']),
      pin(12, ['input', 'output', 'bidirectional', 'uart_rx', 'uart_tx', 'i2c_sda', 'i2c_scl']),
      pin(14, ['input', 'output', 'bidirectional', 'uart_rx', 'uart_tx', 'i2c_sda', 'i2c_scl']),
      pin(15, ['input', 'output', 'uart_tx'], { reserved: true, reason: 'system-uart' }),
    ],
  });

test('validation accepts complete I2C and UART assignments', () => {
  const ports = [
    port(10, { role: PORT_ROLES.I2C_SDA, owner: PORT_OWNERS.I2C, channel: 0, disabled: 1 }),
    port(11, { role: PORT_ROLES.I2C_SCL, owner: PORT_OWNERS.I2C, channel: 0, disabled: 1 }),
    port(12, { role: PORT_ROLES.UART_RX, channel: 1, disabled: 1 }),
    port(14, { role: PORT_ROLES.UART_TX, channel: 1, disabled: 1 }),
  ];

  assert.deepEqual(validateGpioServicePorts(ports, validationMap()), []);
});

test('validation reports incomplete I2C and UART pairs and duplicate roles', () => {
  const incompleteI2c = validateGpioServicePorts(
    [port(10, { role: PORT_ROLES.I2C_SDA, owner: PORT_OWNERS.I2C, channel: 0 })],
    validationMap(),
  );
  assert.ok(incompleteI2c.some((issue) => issue.code === 'i2cPair'));

  const duplicateSda = validateGpioServicePorts(
    [
      port(10, { role: PORT_ROLES.I2C_SDA, owner: PORT_OWNERS.I2C, channel: 0 }),
      port(11, { role: PORT_ROLES.I2C_SDA, owner: PORT_OWNERS.I2C, channel: 0 }),
    ],
    validationMap(),
  );
  assert.ok(duplicateSda.some((issue) => issue.code === 'i2cDuplicate' && issue.role === 4));

  const incompleteUart = validateGpioServicePorts(
    [port(12, { role: PORT_ROLES.UART_RX, channel: 1 })],
    validationMap(),
  );
  assert.ok(incompleteUart.some((issue) => issue.code === 'uartPair' && issue.channel === 1));

  const duplicateDe = validateGpioServicePorts(
    [
      port(12, { role: PORT_ROLES.UART_RX, channel: 1 }),
      port(14, { role: PORT_ROLES.UART_TX, channel: 1 }),
      port(10, { role: PORT_ROLES.UART_DE, channel: 1 }),
      port(11, { role: PORT_ROLES.UART_DE, channel: 1 }),
    ],
    validationMap(),
  );
  assert.ok(
    duplicateDe.some(
      (issue) =>
        issue.code === 'uartDuplicateRole' && issue.channel === 1 && issue.role === PORT_ROLES.UART_DE,
    ),
  );
});

test('validation checks capabilities, reservations, channels and owners', () => {
  const capability = validateGpioServicePorts(
    [
      port(10, { role: PORT_ROLES.UART_RX, channel: 1 }),
      port(11, { role: PORT_ROLES.UART_TX, channel: 1 }),
    ],
    makePinMap({
      pins: [
        pin(10, ['output', 'uart_tx']),
        pin(11, ['input', 'uart_rx']),
      ],
    }),
  );
  assert.ok(capability.some((issue) => issue.code === 'pinCapability' && issue.gpio === 10));
  assert.ok(capability.some((issue) => issue.code === 'pinCapability' && issue.gpio === 11));

  const reservedService = validateGpioServicePorts(
    [
      port(15, { role: PORT_ROLES.UART_TX, channel: 1 }),
      port(12, { role: PORT_ROLES.UART_RX, channel: 1 }),
    ],
    validationMap(),
  );
  assert.deepEqual(reservedService, []);

  const fixedI2c = validateGpioServicePorts(
    [
      port(4, { role: PORT_ROLES.I2C_SDA, owner: PORT_OWNERS.I2C, channel: 0, disabled: 1 }),
      port(5, { role: PORT_ROLES.I2C_SCL, owner: PORT_OWNERS.I2C, channel: 0, disabled: 1 }),
    ],
    validationMap(),
  );
  assert.deepEqual(fixedI2c, []);

  const fixedI2cWrongRole = validateGpioServicePorts(
    [
      port(4, { role: PORT_ROLES.I2C_SCL, owner: PORT_OWNERS.I2C, channel: 0, disabled: 1 }),
      port(5, { role: PORT_ROLES.I2C_SDA, owner: PORT_OWNERS.I2C, channel: 0, disabled: 1 }),
    ],
    validationMap(),
  );
  assert.ok(
    fixedI2cWrongRole.some((issue) => issue.code === 'pinCapability' && issue.gpio === 4),
  );

  const unavailable = validateGpioServicePorts(
    [port(99, { role: PORT_ROLES.I2C_SDA, owner: PORT_OWNERS.I2C, channel: 0 })],
    validationMap(),
  );
  assert.ok(unavailable.some((issue) => issue.code === 'pinUnavailable' && issue.gpio === 99));

  const busy = validateGpioServicePorts(
    [
      port(10, { role: PORT_ROLES.UART_RX, channel: 1 }),
      port(11, { role: PORT_ROLES.UART_TX, channel: 1 }),
    ],
    validationMap(),
    { usbChannels: [1] },
  );
  assert.ok(busy.some((issue) => issue.code === 'uartChannelBusy' && issue.channel === 1));

  const txOnlyMap = makePinMap({
    uarts: [uart(0, { system: true }), uart(1, { rx: false, txOnly: true })],
    pins: [pin(10, ['input', 'output', 'uart_rx']), pin(11, ['input', 'output', 'uart_tx'])],
  });
  const txOnly = validateGpioServicePorts(
    [
      port(10, { role: PORT_ROLES.UART_RX, channel: 1 }),
      port(11, { role: PORT_ROLES.UART_TX, channel: 1 }),
    ],
    txOnlyMap,
  );
  assert.ok(txOnly.some((issue) => issue.code === 'uartTxOnly' && issue.channel === 1));

  const duplicatePin = validateGpioServicePorts(
    [
      port(10, { role: PORT_ROLES.UART_RX, channel: 1 }),
      port(10, { role: PORT_ROLES.UART_TX, channel: 1 }),
    ],
    validationMap(),
  );
  assert.ok(duplicatePin.some((issue) => issue.code === 'pinBusy' && issue.gpio === 10));

  const badOwner = validateGpioServicePorts(
    [port(10, { role: PORT_ROLES.I2C_SDA, owner: PORT_OWNERS.FREE, channel: 0 })],
    validationMap(),
  );
  assert.ok(badOwner.some((issue) => issue.code === 'ownerUnsupported'));

  const conflict = validateGpioServicePorts(
    [
      port(10, { role: PORT_ROLES.UART_RX, owner: PORT_OWNERS.FREE, channel: 1 }),
      port(11, { role: PORT_ROLES.UART_TX, owner: PORT_OWNERS.I2C, channel: 1 }),
    ],
    validationMap(),
  );
  assert.ok(conflict.some((issue) => issue.code === 'uartChannelConflict' && issue.channel === 1));
});
