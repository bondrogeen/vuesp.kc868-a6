<script setup lang="ts">
import { computed } from 'vue';

import { ServiceSerial } from 'vuesp-components/device';
import type { IDeviceServiceContext, IDeviceServicePinMap } from 'vuesp-components/device';

import { CMD, KEY, PORT } from '@/generated/protocol';
import { useConnection } from '@/composables/useConnection';
import { useLocale } from '@/composables/useLocale';
import { useProjectConfig } from '@/composables/useProjectConfig';

const { main, onSend } = useConnection((send) => {
  send(KEY.PORT, { gpio: 0, command: CMD.GET_ALL });
  send(KEY.SERIALPORT, { command: CMD.GET });
  send(KEY.MODBUS, { command: CMD.GET });
});
const { $t, i18n } = useLocale();
const { board, pinMap, features } = useProjectConfig();

const context = computed<IDeviceServiceContext>(() => ({
  main: main.value as unknown as IDeviceServiceContext['main'],
  enums: { KEY, CMD, PORT },
  send: (key, data) => onSend(KEY[key as keyof typeof KEY], data),
  t: $t,
  board,
  pinMap: pinMap as IDeviceServicePinMap | undefined,
  features,
  locale: i18n.state.locale === 'ru' ? 'ru' : 'en',
  storageKey: 'vuesp:serial',
}));
</script>

<template>
  <ServiceSerial :context="context" />
</template>
