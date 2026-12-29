// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/script-manifest.mjs

export const SCRIPT_EVENTS = [
  { id: 1, name: 'btn', params: 2, args: ['gpio', 'value'], description: 'button edge', dynamicArgs: false },
  { id: 2, name: 'btn_c', params: 3, args: ['gpio', 'value', 'count'], description: 'button click', dynamicArgs: false },
  { id: 3, name: 'btn_l', params: 2, args: ['gpio', 'value'], description: 'button long press', dynamicArgs: false },
  { id: 4, name: 'btn_r', params: 2, args: ['gpio', 'value'], description: 'button hold repeat', dynamicArgs: false },
  { id: 5, name: 'port', params: 2, args: ['gpio', 'value'], description: 'input state', dynamicArgs: false },
  { id: 6, name: 'time', params: 2, args: ['hours', 'minutes'], description: 'uptime clock', dynamicArgs: false },
  { id: 7, name: 'port_c', params: 3, args: ['gpio', 'value', 'count'], description: 'input click', dynamicArgs: false },
  { id: 8, name: 'port_l', params: 2, args: ['gpio', 'value'], description: 'input long press', dynamicArgs: false },
  { id: 9, name: 'port_r', params: 2, args: ['gpio', 'value'], description: 'input hold repeat', dynamicArgs: false },
  { id: 10, name: 'udp', params: 3, args: ['peer', 'type', 'size'], description: 'UDP packet', dynamicArgs: false },
  { id: 30, name: 'remote', params: 0, args: [], description: 'remote event from peer', dynamicArgs: true },
  { id: 20, name: 'modbus_read', params: 3, args: ['address', 'count', 'fc'], description: 'bank read / master poll update', dynamicArgs: false },
  { id: 21, name: 'modbus_write', params: 3, args: ['address', 'count', 'fc'], description: 'bank write / master write ack', dynamicArgs: false },
  { id: 22, name: 'modbus_error', params: 2, args: ['address', 'error'], description: 'master poll or write failure', dynamicArgs: false },
] as const;

export const SCRIPT_EVENT_ARG_NAMES: Readonly<Record<string, readonly string[]>> = {
  btn: ['gpio', 'value'],
  btn_c: ['gpio', 'value', 'count'],
  btn_l: ['gpio', 'value'],
  btn_r: ['gpio', 'value'],
  port: ['gpio', 'value'],
  time: ['hours', 'minutes'],
  port_c: ['gpio', 'value', 'count'],
  port_l: ['gpio', 'value'],
  port_r: ['gpio', 'value'],
  udp: ['peer', 'type', 'size'],
  remote: [],
  modbus_read: ['address', 'count', 'fc'],
  modbus_write: ['address', 'count', 'fc'],
  modbus_error: ['address', 'error'],
};

export const SCRIPT_FUNCTIONS = [
  { id: 6, name: 'input', min: 1, max: 1, ret: 'uint', description: 'read input' },
  { id: 7, name: 'output', min: 1, max: 2, ret: 'uint', description: 'read/write relay' },
  { id: 1, name: 'fade', min: 3, max: 3, ret: 'int', description: 'PWM fade' },
  { id: 2, name: 'udp', min: 2, max: 2, ret: 'int', description: 'send UDP data' },
  { id: 3, name: 'subscribe', min: 2, max: 3, ret: 'int', description: 'subscribe to peer event' },
  { id: 4, name: 'unsubscribe', min: 1, max: 2, ret: 'int', description: 'unsubscribe from peer event' },
  { id: 5, name: 'emit', min: 2, max: 2, ret: 'int', description: 'publish typed event' },
  { id: 8, name: 'getData', min: 1, max: 1, ret: 'any', description: 'read event payload' },
  { id: 14, name: 'ds', min: 1, max: 1, ret: 'float', description: 'Dallas temperature' },
  { id: 15, name: 'dsCount', min: 0, max: 0, ret: 'uint', description: 'Dallas sensor count' },
  { id: 23, name: 'i2cScan', min: 0, max: 0, ret: 'array', description: 'scan I2C bus addresses' },
  { id: 24, name: 'i2cRead', min: 2, max: 3, ret: 'array', description: 'read I2C bytes or register' },
  { id: 25, name: 'i2cWrite', min: 2, max: 3, ret: 'int', description: 'write I2C bytes or register' },
  { id: 9, name: 'mbRead', min: 2, max: 3, ret: 'any', description: 'read bank or system register' },
  { id: 10, name: 'mbWrite', min: 3, max: 4, ret: 'int', description: 'write bank or queue master point' },
  { id: 11, name: 'mbWritable', min: 2, max: 3, ret: 'int', description: 'allow bank writes' },
  { id: 12, name: 'mbQuality', min: 1, max: 1, ret: 'int', description: 'point quality by address' },
] as const;

export const SCRIPT_LIMITS = {
  maxSavedScripts: 15,
  cacheSlots: 6,
  maxScripts: 15,
  maxContexts: 15,
  maxCodeBytes: 512,
  stackSize: 64,
  scratchBytes: 256,
  maxStringLen: 32,
  maxArrayLen: 64,
  maxEventParams: 4,
  instrPerTick: 32,
  usPerTick: 300,
  updateBudgetUs: 3000,
  vars: { u: 10, i: 10, f: 5, s: 2, a: 5, p: 40, e: 4, c: 4 },
} as const;
