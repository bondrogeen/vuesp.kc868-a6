<script setup lang="ts">
import { computed } from 'vue';

import { ServiceI2c } from 'vuesp-components/device';
import type { IDeviceServiceContext, IDeviceServicePinMap } from 'vuesp-components/device';

import { CMD, KEY, PORT } from '@/generated/protocol';
import { useConnection } from '@/composables/useConnection';
import { useLocale } from '@/composables/useLocale';
import { useProjectConfig } from '@/composables/useProjectConfig';

const { main, onSend } = useConnection((send) => {
  send(KEY.PORT, { gpio: 0, command: CMD.GET_ALL });
  send(KEY.I2C, { command: CMD.GET });
});

const { $t } = useLocale();
const { board, pinMap, features } = useProjectConfig();

const context = computed<IDeviceServiceContext>(() => ({
  main: main.value as unknown as IDeviceServiceContext['main'],
  enums: { KEY, CMD, PORT },
  send: (key, data) => onSend(KEY[key as keyof typeof KEY], data),
  t: $t,
  board,
  pinMap: pinMap as IDeviceServicePinMap | undefined,
  features,
}));
</script>

<template>
  <ServiceI2c :context="context" />
</template>
