// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/config.mjs

import ServiceSettings from '@/components/service/ServiceSettings.vue';
import ServiceStorage from '@/components/service/ServiceStorage.vue';
import ServiceGPIO from '@/components/service/ServiceGPIO.vue';
import ServiceI2c from '@/components/service/ServiceI2c.vue';
import ServiceModbus from '@/components/service/ServiceModbus.vue';
import ServiceSerial from '@/components/service/ServiceSerial.vue';

export const SERVICE_PAGES = {
  settings: ServiceSettings,
  storage: ServiceStorage,
  gpio: ServiceGPIO,
  i2c: ServiceI2c,
  modbus: ServiceModbus,
  serial: ServiceSerial,
} as const;
