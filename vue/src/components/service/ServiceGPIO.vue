<script setup lang="ts">
import { computed } from 'vue';
import { useFetch } from '@vueuse/core';

import { ServiceGPIO } from 'vuesp-components/device';
import type {
  IDeviceServiceContext,
  IDeviceServicePinMap,
  IDeviceServiceState,
  IGpioInput,
} from 'vuesp-components/device';

import { CMD, KEY, PORT } from '@/generated/protocol';
import { useConnection } from '@/composables/useConnection';
import { useLocale } from '@/composables/useLocale';
import { useProjectConfig } from '@/composables/useProjectConfig';
import { PATH_FS } from '@/utils/const';

const INPUT_COUNT = 6;

const { main, onSend, onDialog } = useConnection((send) => {
  send(KEY.DEVICE);
  send(KEY.PORT, { gpio: 0, command: CMD.GET_ALL });
});

const { $t } = useLocale();
const { board, pinMap, features } = useProjectConfig();

const inputs = computed<IGpioInput[]>(() =>
  Array.from({ length: INPUT_COUNT }, (_, i) => ({
    index: i + 1,
    value: (main.value.device.input >> i) & 1,
    isButton: ((main.value.device.inputButtons ?? 0) >> i) & 1,
  })),
);

const onInputMode = (input: IGpioInput, isButton: boolean) => {
  const bit = 1 << (input.index - 1);
  const current = main.value.device.inputButtons ?? 0;
  const next = isButton ? current | bit : current & ~bit;

  main.value.device.inputButtons = next;
  onSend(KEY.DEVICE, { ...main.value.device, inputButtons: next, command: CMD.INPUTS });
};

const context = computed<IDeviceServiceContext>(() => ({
  main: main.value as unknown as IDeviceServiceState,
  enums: { KEY, CMD, PORT },
  send: (key, data) => onSend(KEY[key as keyof typeof KEY], data),
  t: $t,
  board,
  pinMap: pinMap as IDeviceServicePinMap | undefined,
  features,
  gpioRebootsOnSave: true,
  onDialog,
  onRestore: async (path) => {
    const { data } = await useFetch(`${PATH_FS}?file=${path}`).delete().json();
    return data.value;
  },
}));
</script>

<template>
  <ServiceGPIO
    :context="context"
    :inputs="inputs"
    :on-input-mode="onInputMode"
  />
</template>
