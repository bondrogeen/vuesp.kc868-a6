// Static project schema constants shared by validation and renderers.

export const BOARDS = {
  esp8266: { id: 1, label: 'ESP8266' },
  esp32: { id: 2, label: 'ESP32' },
  pico32: { id: 2, label: 'ESP32 Pico32' },
  'esp32-c3-devkitm-1': { id: 2, label: 'ESP32-C3' },
  'esp32-s3': { id: 2, label: 'ESP32-S3' },
};

export const isReservedPin = (boardName, pin) =>
  boardName === 'esp32-s3' &&
  (pin === 19 || pin === 20 || (pin >= 22 && pin <= 37) || pin === 43 || pin === 44);

export const PROFILES = {
  basic: { maxCodeBytes: 256, cacheSlots: 12 },
  standard: { maxCodeBytes: 512, cacheSlots: 6 },
  pro: { maxCodeBytes: 1024, cacheSlots: 3 },
};

export const PAGES = ['gpio', 'settings', 'storage', 'usb'];
export const DASHBOARD_CARDS = ['button', 'date', 'dimmer', 'info', 'input', 'list', 'chart', 'palette'];
export const FUNCTION_RETURNS = ['int', 'uint', 'float', 'string', 'array', 'none', 'any'];

export const SERVICE_PAGE_COMPONENTS = {
  settings: { name: 'ServiceSettings', from: '@/components/service/ServiceSettings.vue' },
  storage: { name: 'ServiceStorage', from: '@/components/service/ServiceStorage.vue' },
  gpio: { name: 'ServiceGPIO', from: '@/components/service/ServiceGPIO.vue' },
  i2c: { name: 'ServiceI2c', from: '@/components/service/ServiceI2c.vue', requires: 'i2c' },
  modbus: { name: 'ServiceModbus', from: '@/components/service/ServiceModbus.vue', requires: 'modbus' },
  serial: { name: 'ServiceSerial', from: '@/components/service/ServiceSerial.vue', requires: 'serial' },
  usb: { name: 'ServiceUsb', from: '@/components/service/ServiceUsb.vue', requires: 'usb' },
};

export const DASHBOARD_COMPONENTS = {
  button: { name: 'CardButton', from: 'vuesp-components/components' },
  date: { name: 'CardDate', from: 'vuesp-components/components' },
  dimmer: { name: 'CardDimmer', from: 'vuesp-components/components' },
  info: { name: 'CardInfo', from: 'vuesp-components/components' },
  input: { name: 'CardInput', from: 'vuesp-components/components' },
  list: { name: 'CardList', from: 'vuesp-components/components' },
  chart: { name: 'CardChart', from: '@/components/dashboard/CardChart.vue', default: true },
  palette: { name: 'CardPalette', from: 'vuesp-components/components' },
};

export const PIN_MODES = {
  input: 'PORT_INPUT',
  input_pullup: 'PORT_INPUT_PULLUP',
  output: 'PORT_OUTPUT',
  output_open_drain: 'PORT_OUTPUT_OPEN_DRAIN',
  pwm: 'PORT_PWM',
  onewire: 'PORT_ONEWIRE',
  adc: 'PORT_ADC',
  dac: 'PORT_DAC',
};

export const PIN_INTERRUPTS = {
  off: 'GPIO_INTERRUPT_OFF',
  rising: 'GPIO_INTERRUPT_RISING',
  falling: 'GPIO_INTERRUPT_FALLING',
  change: 'GPIO_INTERRUPT_CHANGE',
};

export const ETHERNET_PHY_TYPES = {
  LAN8720: 'ETH_PHY_LAN8720',
};

export const ETHERNET_CLOCK_MODES = {
  gpio0_in: 'ETH_CLOCK_GPIO0_IN',
  gpio17_out: 'ETH_CLOCK_GPIO17_OUT',
};

export const EVENT_REQUIRES = ['modbus'];
export const FUNCTION_REQUIRES = ['modbus'];
