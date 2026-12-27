#!/usr/bin/env node
// Generates board pin capability maps from config/boards/*.yaml.
//
// Outputs:
//   src/generated/boardPins.h
//   vue/src/generated/boardPins.ts
//   github/docs/boards/pins.md
//
// Usage:
//   node scripts/generators/board-pins.mjs
//   node scripts/generators/board-pins.mjs --check

import { createRequire } from 'node:module';
import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, relative, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const requireFromWeb = createRequire(new URL('../../vue/package.json', import.meta.url));
let YAML;
try {
  YAML = requireFromWeb('yaml');
} catch {
  console.error('[board-pins] missing "yaml" dependency; run: cd vue && npm install');
  process.exit(1);
}

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const check = process.argv.includes('--check');
const sourceDir = join(root, 'config/boards');

const CAPABILITIES = [
  'input',
  'output',
  'bidirectional',
  'adc',
  'dac',
  'pwm',
  'onewire',
  'interrupt',
  'uart_rx',
  'uart_tx',
  'i2c_sda',
  'i2c_scl',
];
const CAPABILITY_CPP = {
  input: 'BOARD_CAP_INPUT',
  output: 'BOARD_CAP_OUTPUT',
  bidirectional: 'BOARD_CAP_BIDIRECTIONAL',
  adc: 'BOARD_CAP_ADC',
  dac: 'BOARD_CAP_DAC',
  pwm: 'BOARD_CAP_PWM',
  onewire: 'BOARD_CAP_ONEWIRE',
  interrupt: 'BOARD_CAP_INTERRUPT',
  uart_rx: 'BOARD_CAP_UART_RX',
  uart_tx: 'BOARD_CAP_UART_TX',
  i2c_sda: 'BOARD_CAP_I2C_SDA',
  i2c_scl: 'BOARD_CAP_I2C_SCL',
};
const BOARD_ORDER = ['esp8266', 'esp32', 'esp32-c3', 'esp32-s3'];

const errors = [];
const fail = (message) => errors.push(message);

const isObject = (value) => value !== null && typeof value === 'object' && !Array.isArray(value);
const isSlug = (value) => typeof value === 'string' && /^[a-z][a-z0-9-]*$/.test(value);
const isString = (value) => typeof value === 'string';
const nonEmptyString = (value) => isString(value) && value.trim().length > 0;

const integerInRange = (value, min, max, label, fallback) => {
  if (!Number.isInteger(value) || value < min || value > max) {
    fail(`${label}: expected integer ${min}..${max}, got ${JSON.stringify(value)}`);
    return fallback;
  }
  return value;
};

const optionalNote = (value, label) => {
  if (value === undefined || value === null) return '';
  if (!isString(value)) {
    fail(`${label}.note: expected string`);
    return '';
  }
  return value;
};

const normalizeBoard = (file, raw) => {
  const label = `config/boards/${file}`;
  if (!isObject(raw)) {
    fail(`${label}: expected YAML object`);
    return null;
  }

  if (raw.version !== 1) fail(`${label}.version: expected 1, got ${JSON.stringify(raw.version)}`);

  if (!isSlug(raw.id)) fail(`${label}.id: expected lowercase slug`);
  if (!nonEmptyString(raw.name)) fail(`${label}.name: expected non-empty string`);

  const boards = Array.isArray(raw.boards) ? raw.boards : [];
  if (boards.length === 0) fail(`${label}.boards: expected non-empty array`);
  const boardAliases = [];
  for (const [index, alias] of boards.entries()) {
    if (!isSlug(alias)) {
      fail(`${label}.boards[${index}]: expected lowercase board name`);
      continue;
    }
    if (boardAliases.includes(alias)) fail(`${label}.boards: duplicate "${alias}"`);
    else boardAliases.push(alias);
  }

  const rawI2c = raw.i2c;
  if (!isObject(rawI2c)) {
    fail(`${label}.i2c: expected object`);
  }
  const i2cSupported = rawI2c?.supported === true;
  if (rawI2c && typeof rawI2c.supported !== 'boolean') {
    fail(`${label}.i2c.supported: expected boolean`);
  }
  const rawFrequencies = Array.isArray(rawI2c?.frequencies) ? rawI2c.frequencies : [];
  if (rawI2c && !Array.isArray(rawI2c.frequencies)) {
    fail(`${label}.i2c.frequencies: expected array`);
  }
  const frequencies = [];
  for (const [index, frequency] of rawFrequencies.entries()) {
    if (!Number.isInteger(frequency) || frequency < 1000 || frequency > 1000000) {
      fail(`${label}.i2c.frequencies[${index}]: expected integer 1000..1000000 Hz`);
      continue;
    }
    if (frequencies.includes(frequency)) fail(`${label}.i2c.frequencies: duplicate ${frequency}`);
    else frequencies.push(frequency);
  }
  if (i2cSupported && frequencies.length === 0) {
    fail(`${label}.i2c.frequencies: at least one frequency is required when supported is true`);
  }
  frequencies.sort((a, b) => a - b);
  let i2cSda = null;
  let i2cScl = null;
  if (rawI2c && rawI2c.sda !== undefined && rawI2c.sda !== null) {
    i2cSda = integerInRange(rawI2c.sda, 0, 63, `${label}.i2c.sda`, null);
  }
  if (rawI2c && rawI2c.scl !== undefined && rawI2c.scl !== null) {
    i2cScl = integerInRange(rawI2c.scl, 0, 63, `${label}.i2c.scl`, null);
  }
  if (i2cSupported) {
    if (i2cSda === null) fail(`${label}.i2c.sda: required when supported is true`);
    if (i2cScl === null) fail(`${label}.i2c.scl: required when supported is true`);
  }
  if (i2cSda !== null && i2cScl !== null && i2cSda === i2cScl) {
    fail(`${label}.i2c: sda and scl must differ`);
  }
  const i2cNote = optionalNote(rawI2c?.note, `${label}.i2c`);

  const rawUarts = Array.isArray(raw.uart) ? raw.uart : [];
  if (rawUarts.length === 0) fail(`${label}.uart: expected non-empty array`);
  const uarts = [];
  let systemUarts = 0;
  for (const [index, rawUart] of rawUarts.entries()) {
    const uartLabel = `${label}.uart[${index}]`;
    if (!isObject(rawUart)) {
      fail(`${uartLabel}: expected object`);
      continue;
    }
    const id = integerInRange(rawUart.id, 0, 3, `${uartLabel}.id`, -1);
    if (uarts.some((uart) => uart.id === id)) fail(`${uartLabel}.id: duplicate ${id}`);
    if (!nonEmptyString(rawUart.name)) fail(`${uartLabel}.name: expected non-empty string`);
    for (const field of ['system', 'tx', 'rx', 'txOnly']) {
      if (typeof rawUart[field] !== 'boolean') {
        fail(`${uartLabel}.${field}: expected boolean`);
      }
    }
    const system = rawUart.system === true;
    const tx = rawUart.tx === true;
    const rx = rawUart.rx === true;
    const txOnly = rawUart.txOnly === true;
    if (!tx) fail(`${uartLabel}.tx: every UART controller must support TX`);
    if (txOnly && rx) fail(`${uartLabel}.txOnly: TX-only controller cannot have rx: true`);
    if (!txOnly && !rx) fail(`${uartLabel}.rx: expected true unless txOnly is true`);
    if (system) systemUarts++;
    uarts.push({
      id,
      name: isString(rawUart.name) ? rawUart.name : '',
      system,
      tx,
      rx,
      txOnly,
      note: optionalNote(rawUart.note, uartLabel),
    });
  }
  if (systemUarts > 1) fail(`${label}.uart: at most one controller may have system: true`);
  uarts.sort((a, b) => a.id - b.id);

  const rawPins = Array.isArray(raw.pins) ? raw.pins : [];
  if (rawPins.length === 0) fail(`${label}.pins: expected non-empty array`);
  const pins = [];
  for (const [index, rawPin] of rawPins.entries()) {
    const pinLabel = `${label}.pins[${index}]`;
    if (!isObject(rawPin)) {
      fail(`${pinLabel}: expected object`);
      continue;
    }
    const gpio = integerInRange(rawPin.gpio, 0, 63, `${pinLabel}.gpio`, -1);
    if (pins.some((pin) => pin.gpio === gpio)) fail(`${pinLabel}.gpio: duplicate ${gpio}`);

    const rawCapabilities = Array.isArray(rawPin.capabilities) ? rawPin.capabilities : [];
    if (!Array.isArray(rawPin.capabilities)) {
      fail(`${pinLabel}.capabilities: expected array`);
    }
    const capabilitySet = new Set();
    for (const capability of rawCapabilities) {
      if (!CAPABILITIES.includes(capability)) {
        fail(`${pinLabel}.capabilities: unknown "${capability}"`);
        continue;
      }
      if (capabilitySet.has(capability)) {
        fail(`${pinLabel}.capabilities: duplicate "${capability}"`);
        continue;
      }
      capabilitySet.add(capability);
    }

    if (rawPin.reserved !== undefined && typeof rawPin.reserved !== 'boolean') {
      fail(`${pinLabel}.reserved: expected boolean`);
    }
    const reserved = rawPin.reserved === true;
    let reason = null;
    if (reserved) {
      if (!isSlug(rawPin.reason)) fail(`${pinLabel}.reason: expected lowercase slug when reserved is true`);
      else reason = rawPin.reason;
    } else if (rawPin.reason !== undefined && rawPin.reason !== null && rawPin.reason !== '') {
      fail(`${pinLabel}.reason: only allowed when reserved is true`);
    }

    const has = (capability) => capabilitySet.has(capability);
    if (has('bidirectional') && !(has('input') && has('output'))) {
      fail(`${pinLabel}.capabilities: bidirectional requires input and output`);
    }
    if (has('pwm') && !has('output')) fail(`${pinLabel}.capabilities: pwm requires output`);
    if (has('dac') && !has('output')) fail(`${pinLabel}.capabilities: dac requires output`);
    if (has('onewire') && !has('bidirectional')) {
      fail(`${pinLabel}.capabilities: onewire requires bidirectional`);
    }
    if (has('interrupt') && !has('input')) fail(`${pinLabel}.capabilities: interrupt requires input`);
    if (has('uart_rx') && !has('input')) fail(`${pinLabel}.capabilities: uart_rx requires input`);
    if (has('uart_tx') && !has('output')) fail(`${pinLabel}.capabilities: uart_tx requires output`);
    if ((has('i2c_sda') || has('i2c_scl')) && !has('bidirectional')) {
      fail(`${pinLabel}.capabilities: i2c_sda/i2c_scl require bidirectional`);
    }

    pins.push({
      gpio,
      capabilities: CAPABILITIES.filter((capability) => capabilitySet.has(capability)),
      reserved,
      reason,
      note: optionalNote(rawPin.note, pinLabel),
    });
  }
  pins.sort((a, b) => a.gpio - b.gpio);

  const checkI2cPin = (gpio, capability, field) => {
    if (gpio === null) return;
    const pin = pins.find((item) => item.gpio === gpio);
    if (!pin) {
      fail(`${label}.i2c.${field}: GPIO ${gpio} is not present in pins`);
      return;
    }
    if (pin.reserved && pin.reason !== 'board-i2c') {
      fail(`${label}.i2c.${field}: GPIO ${gpio} is reserved`);
      return;
    }
    if (!pin.capabilities.includes(capability)) {
      fail(`${label}.i2c.${field}: GPIO ${gpio} lacks capability "${capability}"`);
    }
  };
  checkI2cPin(i2cSda, 'i2c_sda', 'sda');
  checkI2cPin(i2cScl, 'i2c_scl', 'scl');

  const rawOccupied = Array.isArray(raw.occupied) ? raw.occupied : [];
  if (!Array.isArray(raw.occupied)) fail(`${label}.occupied: expected array`);
  const occupied = [];
  for (const [index, rawEntry] of rawOccupied.entries()) {
    const entryLabel = `${label}.occupied[${index}]`;
    if (!isObject(rawEntry)) {
      fail(`${entryLabel}: expected object`);
      continue;
    }
    const gpio = integerInRange(rawEntry.gpio, 0, 63, `${entryLabel}.gpio`, -1);
    if (!isSlug(rawEntry.reason)) fail(`${entryLabel}.reason: expected lowercase slug`);
    if (occupied.some((entry) => entry.gpio === gpio)) fail(`${entryLabel}.gpio: duplicate ${gpio}`);
    occupied.push({ gpio, reason: isString(rawEntry.reason) ? rawEntry.reason : '' });
  }
  occupied.sort((a, b) => a.gpio - b.gpio);

  const reservedPins = pins.filter((pin) => pin.reserved);
  for (const entry of occupied) {
    const pin = pins.find((item) => item.gpio === entry.gpio);
    if (!pin) {
      fail(`${label}.occupied: GPIO ${entry.gpio} is not present in pins`);
      continue;
    }
    if (!pin.reserved) fail(`${label}.occupied: GPIO ${entry.gpio} is not marked reserved in pins`);
    else if (pin.reason !== entry.reason) {
      fail(
        `${label}.occupied: GPIO ${entry.gpio} reason "${entry.reason}" does not match pin reason "${pin.reason}"`,
      );
    }
  }
  for (const pin of reservedPins) {
    if (!occupied.some((entry) => entry.gpio === pin.gpio)) {
      fail(`${label}.occupied: reserved GPIO ${pin.gpio} is missing from occupied list`);
    }
  }

  if (!isSlug(raw.id)) return null;
  return {
    id: raw.id,
    name: isString(raw.name) ? raw.name : raw.id,
    boards: boardAliases,
    note: optionalNote(raw.note, label),
    i2c: {
      supported: i2cSupported,
      frequencies,
      sda: i2cSda,
      scl: i2cScl,
      note: i2cNote,
    },
    uarts,
    occupied,
    pins,
  };
};

const loadBoards = () => {
  if (!existsSync(sourceDir)) {
    fail('config/boards: directory is missing');
    return [];
  }
  const files = readdirSync(sourceDir)
    .filter((file) => file.endsWith('.yaml'))
    .sort();
  if (files.length === 0) {
    fail('config/boards: no YAML board descriptions found');
    return [];
  }

  const boards = [];
  for (const file of files) {
    let raw;
    try {
      raw = YAML.parse(readFileSync(join(sourceDir, file), 'utf8')) ?? {};
    } catch (error) {
      fail(`config/boards/${file}: ${error.message}`);
      continue;
    }
    const board = normalizeBoard(file, raw);
    if (board) boards.push(board);
  }

  const ids = new Set();
  const aliases = new Set();
  for (const board of boards) {
    if (ids.has(board.id)) fail(`config/boards: duplicate board id "${board.id}"`);
    ids.add(board.id);
    for (const alias of board.boards) {
      if (aliases.has(alias)) fail(`config/boards: duplicate board alias "${alias}"`);
      aliases.add(alias);
    }
  }

  const order = (id) => {
    const index = BOARD_ORDER.indexOf(id);
    return index === -1 ? BOARD_ORDER.length : index;
  };
  boards.sort((a, b) => order(a.id) - order(b.id) || a.id.localeCompare(b.id));
  return boards;
};

const boards = loadBoards();
if (errors.length > 0) {
  for (const error of errors) console.error(`[board-pins] ${error}`);
  console.error(`[board-pins] validation failed with ${errors.length} error(s)`);
  process.exit(1);
}

const cppEnumName = (id) =>
  `BOARD_MAP_${id
    .toUpperCase()
    .replace(/[^A-Z0-9]+/g, '_')
    .replace(/^_+|_+$/g, '')}`;
const cppTableName = (id) =>
  id
    .split(/[^a-z0-9]+/i)
    .filter(Boolean)
    .map((part) => part.charAt(0).toUpperCase() + part.slice(1))
    .join('');

const cppString = (value) =>
  `"${String(value)
    .replace(/\\/g, '\\\\')
    .replace(/"/g, '\\"')
    .replace(/\n/g, '\\n')
    .replace(/\r/g, '\\r')}"`;

const cppCaps = (capabilities) => {
  if (capabilities.length === 0) return '0';
  return `(uint16_t)(${capabilities.map((capability) => CAPABILITY_CPP[capability]).join(' | ')})`;
};

const renderHeader = (items) => {
  const lines = [
    '#ifndef VUESP_GENERATED_BOARD_PINS_H',
    '#define VUESP_GENERATED_BOARD_PINS_H',
    '',
    '// AUTO-GENERATED from config/boards/*.yaml — do not edit by hand.',
    '// Run: node scripts/generators/board-pins.mjs',
    '',
    '#include <stdint.h>',
    '',
    '// Only the active board map is compiled into firmware builds; host builds',
    '// (without ESP platform macros) keep all boards for tests.',
    '#if defined(ESP8266) && !defined(ESP32)',
    '#define VUESP_BOARD_MAP_ACTIVE_ESP8266 1',
    '#elif defined(ESP32) && !defined(ARDUINO_ESP32C3_DEV) && !defined(ARDUINO_ESP32S3_DEV)',
    '#define VUESP_BOARD_MAP_ACTIVE_ESP32 1',
    '#elif defined(ARDUINO_ESP32C3_DEV)',
    '#define VUESP_BOARD_MAP_ACTIVE_ESP32_C3 1',
    '#elif defined(ARDUINO_ESP32S3_DEV)',
    '#define VUESP_BOARD_MAP_ACTIVE_ESP32_S3 1',
    '#else',
    '#define VUESP_BOARD_MAP_ACTIVE_ALL 1',
    '#endif',
    '',
    'enum BoardMapId : uint8_t {',
  ];
  for (const [index, board] of items.entries()) {
    lines.push(`  ${cppEnumName(board.id)} = ${index},`);
  }
  lines.push(`  BOARD_MAP_COUNT = ${items.length},`);
  lines.push('};');
  lines.push('');
  lines.push('enum BoardCapability : uint16_t {');
  for (const [index, capability] of CAPABILITIES.entries()) {
    lines.push(`  ${CAPABILITY_CPP[capability]} = 1u << ${index},`);
  }
  lines.push('};');
  lines.push('');
  lines.push('struct BoardOccupied {');
  lines.push('  uint8_t gpio;');
  lines.push('  const char* reason;');
  lines.push('};');
  lines.push('');
  lines.push('struct BoardPin {');
  lines.push('  uint8_t gpio;');
  lines.push('  uint16_t caps;');
  lines.push('  bool reserved;');
  lines.push('  const char* reason;  // nullptr when not reserved');
  lines.push('  const char* note;');
  lines.push('};');
  lines.push('');
  lines.push('struct BoardUart {');
  lines.push('  uint8_t id;');
  lines.push('  const char* name;');
  lines.push('  bool system;');
  lines.push('  bool tx;');
  lines.push('  bool rx;');
  lines.push('  bool txOnly;');
  lines.push('  const char* note;');
  lines.push('};');
  lines.push('');
  lines.push('struct BoardInfo {');
  lines.push('  BoardMapId id;');
  lines.push('  const char* name;');
  lines.push('  const char* const* boards;');
  lines.push('  uint8_t boardCount;');
  lines.push('  const char* note;');
  lines.push('  bool i2cSupported;');
  lines.push('  const uint32_t* i2cFrequencies;');
  lines.push('  uint8_t i2cFrequencyCount;');
  lines.push('  const char* i2cNote;');
  lines.push('  int8_t i2cDefaultSda;');
  lines.push('  int8_t i2cDefaultScl;');
  lines.push('  const BoardUart* uarts;');
  lines.push('  uint8_t uartCount;');
  lines.push('  const BoardOccupied* occupied;');
  lines.push('  uint8_t occupiedCount;');
  lines.push('  const BoardPin* pins;');
  lines.push('  uint8_t pinCount;');
  lines.push('};');
  lines.push('');

  for (const board of items) {
    const name = cppTableName(board.id);
    const activeMacro = `VUESP_BOARD_MAP_ACTIVE_${cppEnumName(board.id).replace(/^BOARD_MAP_/, '')}`;
    lines.push(`#if defined(${activeMacro}) || defined(VUESP_BOARD_MAP_ACTIVE_ALL)`);
    lines.push(`static const char* const k${name}Boards[] = {`);
    for (const alias of board.boards) lines.push(`    ${cppString(alias)},`);
    lines.push('};');
    lines.push('');
    if (board.i2c.frequencies.length > 0) {
      lines.push(`static const uint32_t k${name}I2cFrequencies[] = {`);
      for (const frequency of board.i2c.frequencies) lines.push(`    ${frequency}u,`);
      lines.push('};');
    } else {
      lines.push(`static const uint32_t k${name}I2cFrequencies[1] = {0u};`);
    }
    lines.push('');
    lines.push(`static const BoardUart k${name}Uarts[] = {`);
    for (const uart of board.uarts) {
      lines.push(
        `    {${uart.id}, ${cppString(uart.name)}, ${uart.system ? 'true' : 'false'}, ` +
          `${uart.tx ? 'true' : 'false'}, ${uart.rx ? 'true' : 'false'}, ` +
          `${uart.txOnly ? 'true' : 'false'}, ${cppString(uart.note)}},`,
      );
    }
    lines.push('};');
    lines.push('');
    if (board.occupied.length > 0) {
      lines.push(`static const BoardOccupied k${name}Occupied[] = {`);
      for (const entry of board.occupied) {
        lines.push(`    {${entry.gpio}, ${cppString(entry.reason)}},`);
      }
      lines.push('};');
    } else {
      lines.push(`static const BoardOccupied k${name}Occupied[1] = {{0, nullptr}};`);
    }
    lines.push('');
    lines.push(`static const BoardPin k${name}Pins[] = {`);
    for (const pin of board.pins) {
      lines.push(
        `    {${pin.gpio}, ${cppCaps(pin.capabilities)}, ${pin.reserved ? 'true' : 'false'}, ` +
          `${pin.reason === null ? 'nullptr' : cppString(pin.reason)}, ${cppString(pin.note)}},`,
      );
    }
    lines.push('};');
    lines.push('');
    lines.push(`static const BoardInfo k${name}Info = {`);
    lines.push(`    ${cppEnumName(board.id)},`);
    lines.push(`    ${cppString(board.name)},`);
    lines.push(`    k${name}Boards,`);
    lines.push(`    ${board.boards.length},`);
    lines.push(`    ${cppString(board.note)},`);
    lines.push(`    ${board.i2c.supported ? 'true' : 'false'},`);
    lines.push(`    k${name}I2cFrequencies,`);
    lines.push(`    ${board.i2c.frequencies.length},`);
    lines.push(`    ${cppString(board.i2c.note)},`);
    lines.push(`    ${board.i2c.sda ?? -1},`);
    lines.push(`    ${board.i2c.scl ?? -1},`);
    lines.push(`    k${name}Uarts,`);
    lines.push(`    ${board.uarts.length},`);
    lines.push(`    k${name}Occupied,`);
    lines.push(`    ${board.occupied.length},`);
    lines.push(`    k${name}Pins,`);
    lines.push(`    ${board.pins.length},`);
    lines.push('};');
    lines.push('#endif');
    lines.push('');
  }

  const pushBoardMaps = (activeId) => {
    lines.push('static const BoardInfo* const kBoardMaps[BOARD_MAP_COUNT] = {');
    for (const board of items) {
      const name = cppTableName(board.id);
      const include = activeId === null || board.id === activeId;
      lines.push(`    ${include ? `&k${name}Info` : 'nullptr'},`);
    }
    lines.push('};');
    lines.push('');
  };

  for (const [index, board] of items.entries()) {
    const suffix = cppEnumName(board.id).replace(/^BOARD_MAP_/, '');
    lines.push(`${index === 0 ? '#if' : '#elif'} defined(VUESP_BOARD_MAP_ACTIVE_${suffix})`);
    pushBoardMaps(board.id);
  }
  lines.push('#else');
  pushBoardMaps(null);
  lines.push('#endif');
  lines.push('');
  lines.push('static inline const BoardInfo* boardMapGet(BoardMapId id) {');
  lines.push('  const uint8_t index = (uint8_t)id;');
  lines.push('  return index < (uint8_t)BOARD_MAP_COUNT ? kBoardMaps[index] : nullptr;');
  lines.push('}');
  lines.push('');
  lines.push('static inline const BoardPin* boardMapFindPin(const BoardInfo& board, uint8_t gpio) {');
  lines.push('  for (uint8_t i = 0; i < board.pinCount; i++) {');
  lines.push('    if (board.pins[i].gpio == gpio) return &board.pins[i];');
  lines.push('  }');
  lines.push('  return nullptr;');
  lines.push('}');
  lines.push('');
  lines.push('static inline bool boardMapPinHasCapability(const BoardPin* pin, uint16_t capability) {');
  lines.push('  return pin != nullptr && (pin->caps & capability) != 0;');
  lines.push('}');
  lines.push('');
  lines.push('#undef VUESP_BOARD_MAP_ACTIVE_ESP8266');
  lines.push('#undef VUESP_BOARD_MAP_ACTIVE_ESP32');
  lines.push('#undef VUESP_BOARD_MAP_ACTIVE_ESP32_C3');
  lines.push('#undef VUESP_BOARD_MAP_ACTIVE_ESP32_S3');
  lines.push('#undef VUESP_BOARD_MAP_ACTIVE_ALL');
  lines.push('');
  lines.push('#endif');
  lines.push('');
  return lines.join('\n');
};

const renderTs = (items) => {
  const mapIds = items.map((board) => board.id);
  const data = {};
  const aliases = {};
  for (const board of items) {
    data[board.id] = {
      id: board.id,
      name: board.name,
      boards: board.boards,
      note: board.note,
      i2c: board.i2c,
      uarts: board.uarts,
      occupied: board.occupied,
      pins: board.pins,
    };
    for (const alias of board.boards) aliases[alias] = board.id;
  }

  const lines = [
    '// AUTO-GENERATED from config/boards/*.yaml — do not edit by hand.',
    '// Run: node scripts/generators/board-pins.mjs',
    '',
    'export const BOARD_CAPABILITIES = [',
    ...CAPABILITIES.map((capability) => `  '${capability}',`),
    '] as const;',
    '',
    'export type TBoardCapability = (typeof BOARD_CAPABILITIES)[number];',
    `export type TBoardMapId = ${mapIds.map((id) => `'${id}'`).join(' | ')};`,
    '',
    'export interface IBoardUart {',
    '  readonly id: number;',
    '  readonly name: string;',
    '  readonly system: boolean;',
    '  readonly tx: boolean;',
    '  readonly rx: boolean;',
    '  readonly txOnly: boolean;',
    '  readonly note: string;',
    '}',
    '',
    'export interface IBoardI2c {',
    '  readonly supported: boolean;',
    '  readonly frequencies: readonly number[];',
    '  readonly sda: number | null;',
    '  readonly scl: number | null;',
    '  readonly note: string;',
    '}',
    '',
    'export interface IBoardOccupied {',
    '  readonly gpio: number;',
    '  readonly reason: string;',
    '}',
    '',
    'export interface IBoardPin {',
    '  readonly gpio: number;',
    '  readonly capabilities: readonly TBoardCapability[];',
    '  readonly reserved: boolean;',
    '  readonly reason: string | null;',
    '  readonly note: string;',
    '}',
    '',
    'export interface IBoardMap {',
    '  readonly id: TBoardMapId;',
    '  readonly name: string;',
    '  readonly boards: readonly string[];',
    '  readonly note: string;',
    '  readonly i2c: IBoardI2c;',
    '  readonly uarts: readonly IBoardUart[];',
    '  readonly occupied: readonly IBoardOccupied[];',
    '  readonly pins: readonly IBoardPin[];',
    '}',
    '',
    'export interface IBoardPinFilterOptions {',
    '  readonly includeReserved?: boolean;',
    '}',
    '',
    'export const BOARD_ALIASES: Readonly<Record<string, TBoardMapId>> = {',
    ...Object.entries(aliases).map(
      ([alias, id]) => `  '${alias}': '${id}',`,
    ),
    '};',
    '',
    `export const BOARD_MAPS: Readonly<Record<TBoardMapId, IBoardMap>> = ${JSON.stringify(data, null, 2)};`,
    '',
    'export const getBoardMap = (board: string): IBoardMap | undefined => {',
    '  const alias = BOARD_ALIASES[board];',
    '  if (alias) return BOARD_MAPS[alias];',
    '  if (board in BOARD_MAPS) return BOARD_MAPS[board as TBoardMapId];',
    '  return undefined;',
    '};',
    '',
    'export const getBoardUarts = (board: string): readonly IBoardUart[] =>',
    '  getBoardMap(board)?.uarts ?? [];',
    '',
    'export const getBoardPin = (board: string, gpio: number): IBoardPin | undefined =>',
    '  getBoardMap(board)?.pins.find((pin) => pin.gpio === gpio);',
    '',
    'export const pinHasCapability = (pin: IBoardPin, capability: TBoardCapability): boolean =>',
    '  pin.capabilities.includes(capability);',
    '',
    'export const boardHasPinCapability = (',
    '  board: string,',
    '  gpio: number,',
    '  capability: TBoardCapability,',
    '): boolean => {',
    '  const pin = getBoardPin(board, gpio);',
    '  return pin ? pinHasCapability(pin, capability) : false;',
    '};',
    '',
    'export const filterBoardPins = (',
    '  board: string,',
    '  capabilities: readonly TBoardCapability[] = [],',
    '  options: IBoardPinFilterOptions = {},',
    '): readonly IBoardPin[] => {',
    '  const map = getBoardMap(board);',
    '  if (!map) return [];',
    '  const includeReserved = options.includeReserved === true;',
    '  return map.pins.filter(',
    '    (pin) =>',
    '      (includeReserved || !pin.reserved) &&',
    '      capabilities.every((capability) => pinHasCapability(pin, capability)),',
    '  );',
    '};',
    '',
  ];
  return lines.join('\n');
};

const formatHz = (frequency) => {
  if (frequency % 1000000 === 0) return `${frequency / 1000000} МГц`;
  if (frequency % 1000 === 0) return `${frequency / 1000} кГц`;
  return `${frequency} Гц`;
};
const mdCell = (value) => {
  const text = String(value ?? '').replace(/\|/g, '\\|').replace(/\s*\n+\s*/g, ' ').trim();
  return text.length > 0 ? text : '—';
};
const yesNo = (value) => (value ? 'да' : 'нет');
const capList = (capabilities) =>
  capabilities.length > 0 ? capabilities.map((capability) => `\`${capability}\``).join(', ') : '—';

const renderDocs = (items) => {
  const lines = [
    '<!-- AUTO-GENERATED from config/boards/*.yaml — do not edit by hand. -->',
    '<!-- Run: node scripts/generators/board-pins.mjs -->',
    '',
    '# Карта пинов плат',
    '',
    'Единая карта доступных GPIO и периферии для всех поддерживаемых плат.',
    '`config/boards/*.yaml` — источник истины для веб-фильтрации выбора пинов',
    '(I2C/UART/ADC/PWM/OneWire и т.д.) и для валидации в прошивке.',
    '',
    '- Исходные описания и формат: [`config/boards/README.md`](../../../config/boards/README.md);',
    '- веб: `vue/src/generated/boardPins.ts` (`BOARD_MAPS`, `filterBoardPins`, `boardHasPinCapability`);',
    '- прошивка: `src/generated/boardPins.h` (`BoardInfo`, `BoardPin`, `BoardUart`);',
    '- перегенерация: `cd vue && npm run board-pins`, проверка: `npm run board-pins:check`.',
    '',
    '## Сводка',
    '',
    '| Карта | `project.board` | UART | I2C | Занято пинов |',
    '| --- | --- | --- | --- | --- |',
  ];
  for (const board of items) {
    const uartText = board.uarts
      .map((uart) => `${uart.name}${uart.txOnly ? ' (TX only)' : ''}${uart.system ? ' (system)' : ''}`)
      .join(', ');
    const i2cText = board.i2c.supported
      ? board.i2c.frequencies.map((frequency) => formatHz(frequency)).join(', ')
      : 'нет';
    lines.push(
      `| \`${board.id}\` | ${board.boards.map((alias) => `\`${alias}\``).join(', ')} | ` +
        `${mdCell(uartText)} | ${mdCell(i2cText)} | ${board.occupied.length} |`,
    );
  }
  lines.push('');

  for (const board of items) {
    lines.push(`## ${board.name} (\`${board.id}\`)`);
    lines.push('');
    lines.push(`Платы: ${board.boards.map((alias) => `\`${alias}\``).join(', ')}.`);
    lines.push('');
    if (board.note) {
      lines.push(board.note);
      lines.push('');
    }

    lines.push('### UART');
    lines.push('');
    lines.push('| ID | Контроллер | Системный | TX | RX | Только TX | Примечание |');
    lines.push('| --- | --- | --- | --- | --- | --- | --- |');
    for (const uart of board.uarts) {
      lines.push(
        `| ${uart.id} | ${mdCell(uart.name)} | ${yesNo(uart.system)} | ${yesNo(uart.tx)} | ` +
          `${yesNo(uart.rx)} | ${yesNo(uart.txOnly)} | ${mdCell(uart.note)} |`,
      );
    }
    lines.push('');

    lines.push('### I2C');
    lines.push('');
    if (board.i2c.supported) {
      const frequencies = board.i2c.frequencies
        .map((frequency) => `${formatHz(frequency)} (${frequency} Гц)`)
        .join(', ');
      lines.push(`Поддержка: да. Допустимые частоты: ${frequencies}.`);
    } else {
      lines.push('Поддержка: нет.');
    }
    lines.push('');
    if (board.i2c.note) {
      lines.push(board.i2c.note);
      lines.push('');
    }

    lines.push('### Занятые пины');
    lines.push('');
    if (board.occupied.length === 0) {
      lines.push('Нет.');
    } else {
      lines.push('| GPIO | Причина | Примечание |');
      lines.push('| --- | --- | --- |');
      for (const entry of board.occupied) {
        const pin = board.pins.find((item) => item.gpio === entry.gpio);
        lines.push(`| ${entry.gpio} | ${mdCell(entry.reason)} | ${mdCell(pin?.note)} |`);
      }
    }
    lines.push('');

    lines.push('### Пины');
    lines.push('');
    lines.push('| GPIO | Reserved | Причина | Capabilities | Примечание |');
    lines.push('| --- | --- | --- | --- | --- |');
    for (const pin of board.pins) {
      lines.push(
        `| ${pin.gpio} | ${yesNo(pin.reserved)} | ${mdCell(pin.reason)} | ` +
          `${capList(pin.capabilities)} | ${mdCell(pin.note)} |`,
      );
    }
    lines.push('');
  }
  return lines.join('\n');
};

const outputs = [
  {
    path: join(root, 'src/generated/boardPins.h'),
    content: renderHeader(boards),
  },
  {
    path: join(root, 'vue/src/generated/boardPins.ts'),
    content: renderTs(boards),
  },
  {
    path: join(root, 'github/docs/boards/pins.md'),
    content: renderDocs(boards),
  },
];

if (check) {
  let stale = false;
  for (const output of outputs) {
    const rel = relative(root, output.path);
    if (!existsSync(output.path) || readFileSync(output.path, 'utf8') !== output.content) {
      console.error(`[board-pins] generated file is stale: ${rel}`);
      stale = true;
    }
  }
  if (stale) {
    console.error('[board-pins] run: node scripts/generators/board-pins.mjs');
    process.exit(1);
  }
  console.log('[board-pins] up to date');
} else {
  for (const output of outputs) {
    mkdirSync(dirname(output.path), { recursive: true });
    writeFileSync(output.path, output.content);
    console.log(`[board-pins] wrote ${relative(root, output.path)}`);
  }
}
