<script setup lang="ts">
import { computed } from 'vue';

import { ServiceModbus } from 'vuesp-components/device';
import type { IDeviceServicePinMap, IModbusServiceContext } from 'vuesp-components/device';

import { CMD, MODBUS } from '@/generated/protocol';
import { KEY } from '@/utils/const';
import { struct } from '@/assets/js/';
import { useConnection } from '@/composables/useConnection';
import { useLocale } from '@/composables/useLocale';
import { useProjectConfig } from '@/composables/useProjectConfig';

const listeners = new Set<(key: string, data?: unknown) => void>();

const { modbusMap, main, onSend, onDialog } = useConnection((send) => {
  send(KEY.MODBUS, { command: CMD.GET });
  send(KEY.SERIALPORT, { command: CMD.GET });
}, (message) => {
  for (const listener of listeners) listener(String(message.key), message.object);
});

const { $t } = useLocale();
const { board, pinMap, features } = useProjectConfig();

const onMessages = (listener: (key: string, data?: unknown) => void): (() => void) => {
  listeners.add(listener);
  return () => listeners.delete(listener);
};

const context = computed<IModbusServiceContext | null>(() => {
  if (!modbusMap.value) return null;

  return {
    map: modbusMap.value,
    struct,
    main: main.value as unknown as Record<string, unknown>,
    board,
    pinMap: pinMap as IDeviceServicePinMap | undefined,
    features,
    enums: { KEY, CMD, MODBUS },
    send: (key, data) => onSend(KEY[key as keyof typeof KEY], data),
    t: $t,
    onMessages,
    onDialog: request => onDialog({ ...request }),
  };
});
</script>

<template>
  <ServiceModbus v-if="context" :context="context" />
</template>
