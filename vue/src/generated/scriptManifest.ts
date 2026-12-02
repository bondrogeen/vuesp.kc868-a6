// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/script-manifest.mjs

export const SCRIPT_EVENTS = [
  { id: 1, name: 'btn', params: 2, args: ['gpio', 'value'], description: 'button edge' },
  { id: 2, name: 'btn_c', params: 3, args: ['gpio', 'value', 'count'], description: 'button click' },
  { id: 3, name: 'btn_l', params: 2, args: ['gpio', 'value'], description: 'button long press' },
  { id: 4, name: 'btn_r', params: 2, args: ['gpio', 'value'], description: 'button hold repeat' },
  { id: 6, name: 'time', params: 2, args: ['hours', 'minutes'], description: 'uptime clock' },
  { id: 7, name: 'port_c', params: 3, args: ['gpio', 'value', 'count'], description: 'input click' },
  { id: 8, name: 'port_l', params: 2, args: ['gpio', 'value'], description: 'input long press' },
  { id: 9, name: 'port_r', params: 2, args: ['gpio', 'value'], description: 'input hold repeat' },
  { id: 5, name: 'modbus', params: 0, args: [], description: 'Modbus event' },
  { id: 20, name: 'modbus_slave_read', params: 3, args: ['address', 'count', 'fc'], description: 'slave bank read' },
  { id: 21, name: 'modbus_slave_write', params: 3, args: ['address', 'count', 'fc'], description: 'slave bank write' },
] as const;

export const SCRIPT_EVENT_ARG_NAMES: Readonly<Record<string, readonly string[]>> = {
  btn: ['gpio', 'value'],
  btn_c: ['gpio', 'value', 'count'],
  btn_l: ['gpio', 'value'],
  btn_r: ['gpio', 'value'],
  time: ['hours', 'minutes'],
  port_c: ['gpio', 'value', 'count'],
  port_l: ['gpio', 'value'],
  port_r: ['gpio', 'value'],
  modbus: [],
  modbus_slave_read: ['address', 'count', 'fc'],
  modbus_slave_write: ['address', 'count', 'fc'],
};

export const SCRIPT_FUNCTIONS = [
  { id: 6, name: 'input', min: 1, max: 1, ret: 'uint', description: 'read input' },
  { id: 7, name: 'output', min: 1, max: 2, ret: 'uint', description: 'read/write relay' },
  { id: 1, name: 'fade', min: 3, max: 3, ret: 'int', description: 'PWM fade' },
  { id: 2, name: 'udp', min: 2, max: 2, ret: 'int', description: 'send UDP data' },
  { id: 8, name: 'udpData', min: 1, max: 1, ret: 'any', description: 'read UDP payload' },
  { id: 14, name: 'ds', min: 1, max: 1, ret: 'float', description: 'Dallas temperature' },
  { id: 15, name: 'dsCount', min: 0, max: 0, ret: 'uint', description: 'Dallas sensor count' },
  { id: 4, name: 'var', min: 1, max: 2, ret: 'float', description: 'Modbus variable' },
  { id: 5, name: 'modbus', min: 2, max: 3, ret: 'float', description: 'Modbus operation' },
  { id: 9, name: 'slaveRead', min: 2, max: 3, ret: 'any', description: 'read slave bank value' },
  { id: 10, name: 'slaveWrite', min: 3, max: 4, ret: 'int', description: 'write slave bank value' },
  { id: 11, name: 'slaveWritable', min: 2, max: 3, ret: 'int', description: 'allow slave bank writes' },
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
