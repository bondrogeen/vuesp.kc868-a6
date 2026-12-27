import test from 'node:test';
import assert from 'node:assert/strict';

import {
  BOARD_MAPS,
  boardHasPinCapability,
  filterBoardPins,
  getBoardMap,
  getBoardPin,
  getBoardUarts,
  pinHasCapability,
} from '../generated/boardPins.ts';
import type { TBoardCapability } from '../generated/boardPins.ts';

test('board pin map resolves project.board aliases to map ids', () => {
  const aliases = {
    esp8266: 'esp8266',
    esp32: 'esp32',
    pico32: 'esp32',
    'esp32-c3-devkitm-1': 'esp32-c3',
    'esp32-s3': 'esp32-s3',
  } as const;

  for (const [alias, mapId] of Object.entries(aliases)) {
    const map = getBoardMap(alias);
    assert.ok(map, `alias ${alias} resolves`);
    assert.equal(map.id, mapId);
    assert.equal(getBoardMap(mapId), map);
  }
  assert.equal(getBoardMap('unknown-board'), undefined);
});

test('every board map has unique sorted pins and matching occupied list', () => {
  for (const map of Object.values(BOARD_MAPS)) {
    assert.ok(map.pins.length > 0, `${map.id} has pins`);
    const gpios = map.pins.map((pin) => pin.gpio);
    assert.equal(new Set(gpios).size, gpios.length, `${map.id} unique gpio`);
    assert.deepEqual(gpios, [...gpios].sort((a, b) => a - b), `${map.id} sorted gpio`);

    const reserved = map.pins.filter((pin) => pin.reserved).map((pin) => pin.gpio);
    assert.deepEqual(
      map.occupied.map((entry) => entry.gpio),
      reserved,
      `${map.id} occupied matches reserved pins`,
    );
    for (const entry of map.occupied) {
      const pin = map.pins.find((item) => item.gpio === entry.gpio);
      assert.ok(pin, `${map.id} occupied GPIO ${entry.gpio} exists`);
      assert.equal(pin.reason, entry.reason);
    }
  }
});

test('ESP8266 has system UART0, TX-only UART1 and no UART2', () => {
  const uarts = getBoardUarts('esp8266');
  assert.deepEqual(
    uarts.map((uart) => ({ id: uart.id, system: uart.system, txOnly: uart.txOnly })),
    [
      { id: 0, system: true, txOnly: false },
      { id: 1, system: false, txOnly: true },
    ],
  );
  assert.equal(getBoardMap('esp8266')?.i2c.supported, true);
  assert.deepEqual(getBoardMap('esp8266')?.i2c.frequencies, [100000, 400000]);
  assert.equal(getBoardPin('esp8266', 6)?.reason, 'flash');
  assert.equal(getBoardPin('esp8266', 11)?.reason, 'flash');
  assert.equal(getBoardPin('esp8266', 16)?.reason, 'rtc');
  assert.equal(boardHasPinCapability('esp8266', 17, 'adc'), true);
  assert.equal(boardHasPinCapability('esp8266', 17, 'output'), false);
  assert.equal(boardHasPinCapability('esp8266', 2, 'uart_tx'), true);
});

test('ESP32 map covers input-only pins, flash, DAC and three UARTs', () => {
  assert.equal(getBoardUarts('esp32').length, 3);
  assert.equal(getBoardUarts('pico32')[0]?.system, true);
  assert.equal(getBoardUarts('pico32')[2]?.id, 2);

  assert.equal(getBoardPin('esp32', 4)?.reason, 'board-i2c');
  assert.equal(getBoardPin('esp32', 15)?.reason, 'board-i2c');
  assert.equal(getBoardPin('esp32', 10)?.reason, 'flash');
  assert.equal(getBoardPin('esp32', 24)?.reason, 'unavailable');

  for (const gpio of [34, 35, 36, 37, 38, 39]) {
    const pin = getBoardPin('pico32', gpio);
    assert.ok(pin);
    assert.equal(pin.reserved, false);
    assert.equal(pinHasCapability(pin, 'input'), true);
    assert.equal(pinHasCapability(pin, 'adc'), true);
    assert.equal(pinHasCapability(pin, 'output'), false);
    assert.equal(pinHasCapability(pin, 'pwm'), false);
    assert.equal(pinHasCapability(pin, 'i2c_sda'), false);
  }

  assert.equal(boardHasPinCapability('esp32', 25, 'dac'), true);
  assert.equal(boardHasPinCapability('esp32', 26, 'dac'), true);
  assert.equal(boardHasPinCapability('esp32', 27, 'dac'), false);
});

test('ESP32-C3 has two UARTs, flash/USB reservations and ADC on GPIO0-5', () => {
  const uarts = getBoardUarts('esp32-c3-devkitm-1');
  assert.equal(uarts.length, 2);
  assert.equal(uarts[0]?.system, true);
  assert.equal(uarts[1]?.system, false);

  for (const gpio of [12, 13, 14, 15, 16, 17]) {
    assert.equal(getBoardPin('esp32-c3-devkitm-1', gpio)?.reason, 'flash');
  }
  assert.equal(getBoardPin('esp32-c3-devkitm-1', 18)?.reason, 'usb');
  assert.equal(getBoardPin('esp32-c3-devkitm-1', 19)?.reason, 'usb');
  assert.equal(getBoardPin('esp32-c3-devkitm-1', 20)?.reason, 'system-uart');
  assert.equal(getBoardPin('esp32-c3-devkitm-1', 21)?.reason, 'system-uart');

  for (const gpio of [0, 1, 2, 3, 4, 5]) {
    assert.equal(boardHasPinCapability('esp32-c3-devkitm-1', gpio, 'adc'), true);
  }
  assert.equal(boardHasPinCapability('esp32-c3-devkitm-1', 6, 'adc'), false);
  assert.equal(boardHasPinCapability('esp32-c3-devkitm-1', 6, 'dac'), false);
  assert.equal(boardHasPinCapability('esp32-c3-devkitm-1', 8, 'i2c_sda'), true);
  assert.equal(boardHasPinCapability('esp32-c3-devkitm-1', 9, 'i2c_scl'), true);
});

test('ESP32-S3 has three UARTs, USB/flash/PSRAM reservations and no DAC', () => {
  const uarts = getBoardUarts('esp32-s3');
  assert.equal(uarts.length, 3);
  assert.equal(uarts[0]?.system, true);

  assert.equal(getBoardPin('esp32-s3', 19)?.reason, 'usb');
  assert.equal(getBoardPin('esp32-s3', 20)?.reason, 'usb');
  for (const gpio of [22, 23, 24, 25]) {
    assert.equal(getBoardPin('esp32-s3', gpio)?.reason, 'unavailable');
  }
  for (const gpio of [26, 27, 28, 29, 30, 31, 32]) {
    assert.equal(getBoardPin('esp32-s3', gpio)?.reason, 'flash');
  }
  for (const gpio of [33, 34, 35, 36, 37]) {
    assert.equal(getBoardPin('esp32-s3', gpio)?.reason, 'psram');
  }
  assert.equal(getBoardPin('esp32-s3', 43)?.reason, 'system-uart');
  assert.equal(getBoardPin('esp32-s3', 44)?.reason, 'system-uart');

  assert.equal(boardHasPinCapability('esp32-s3', 1, 'adc'), true);
  assert.equal(boardHasPinCapability('esp32-s3', 20, 'adc'), true);
  assert.equal(boardHasPinCapability('esp32-s3', 21, 'adc'), false);
  assert.equal(boardHasPinCapability('esp32-s3', 47, 'dac'), false);
  assert.equal(boardHasPinCapability('esp32-s3', 47, 'onewire'), true);
  assert.equal(getBoardPin('esp32-s3', 99), undefined);
});

test('filterBoardPins filters by capability and skips reserved pins by default', () => {
  const capabilities: readonly TBoardCapability[] = ['pwm'];
  const pwmPins = filterBoardPins('esp32', capabilities);
  assert.ok(pwmPins.length > 0);
  assert.ok(pwmPins.every((pin) => !pin.reserved && pinHasCapability(pin, 'pwm')));

  const adcPins = filterBoardPins('esp32', ['adc', 'input']);
  assert.ok(adcPins.some((pin) => pin.gpio === 34));
  assert.ok(!adcPins.some((pin) => pin.gpio === 6));

  const reservedPins = filterBoardPins('esp32', ['adc'], { includeReserved: true });
  assert.ok(reservedPins.some((pin) => pin.gpio === 34));
  assert.deepEqual(filterBoardPins('unknown-board', ['adc']), []);
});
