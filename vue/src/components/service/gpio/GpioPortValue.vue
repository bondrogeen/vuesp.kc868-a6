<script setup lang="ts">
import { computed, ref, watch } from 'vue';

import { VSlider, VSwitch } from 'vuesp-components/components';

import { useLocale } from '@/composables/useLocale';
import type { IGpioPortValueEmits, IGpioPortValueProps } from './types';
import { getPercent, getPortRole, getValueMax } from './helpers';

const { port } = defineProps<IGpioPortValueProps>();

const emit = defineEmits<IGpioPortValueEmits>();

const { $t } = useLocale();

const role = computed(() => getPortRole(port));
const isOutput = computed(() => role.value === 'output');
const isInput = computed(() => role.value === 'input');
const isAdc = computed(() => role.value === 'adc');
const isAnalogOutput = computed(() => role.value === 'pwm' || role.value === 'dac');

const isOn = ref(Boolean(port.value));
const localValue = ref(port.value);
let lastLocalChange = 0;

watch(
  () => port.value,
  (value) => {
    isOn.value = Boolean(value);

    if (Date.now() - lastLocalChange > 800) localValue.value = value;
  }
);

const maxValue = computed(() => getValueMax(port));
const percent = computed(() => getPercent(isAnalogOutput.value ? localValue.value : port.value, maxValue.value));
const displayValue = computed(() => (isAnalogOutput.value ? localValue.value : port.value));

const onChange = (value: number) => {
  lastLocalChange = Date.now();
  localValue.value = value;
  emit('value', port, value);
};

const onToggle = (value: boolean) => {
  isOn.value = value;
  emit('value', port, value ? 1 : 0);
};
</script>

<template>
  <div class="flex w-full items-center justify-between gap-3 md:justify-end" @click.stop>
    <template v-if="isOutput">
      <span class="font-mono text-sm tabular-nums" :class="isOn ? 'text-green-main' : 'text-gray-main'">
        {{ isOn ? $t('on') : $t('off') }}
      </span>

      <VSwitch :model-value="isOn" size="sm" @update:model-value="onToggle" />
    </template>

    <template v-else-if="isInput">
      <span class="font-mono text-sm" :class="port.value ? 'text-green-main' : 'text-gray-main'">
        {{ port.value ? $t('gpio.high') : $t('gpio.low') }}
      </span>

      <span class="font-mono text-sm tabular-nums text-gray-dark-30 dark:text-white">{{ port.value }}</span>
    </template>

    <template v-else-if="isAdc">
      <span class="font-mono text-sm tabular-nums text-gray-dark-30 dark:text-white">{{ port.value }}</span>

      <span class="h-1.5 min-w-16 flex-1 overflow-hidden rounded-full bg-gray-main/20 md:w-24 md:flex-none">
        <span class="block h-full rounded-full bg-amber-main" :style="{ width: `${percent}%` }" />
      </span>
    </template>

    <template v-else-if="isAnalogOutput">
      <div class="gpio-range relative h-4 min-w-0 flex-1 md:w-32 md:flex-none">
        <span class="pointer-events-none absolute inset-x-0 top-1/2 h-1.5 -translate-y-1/2 rounded-full bg-gray-main/20" />
        <span
          class="pointer-events-none absolute left-0 top-1/2 h-1.5 -translate-y-1/2 rounded-full bg-cyan-main"
          :style="{ width: `${percent}%` }"
        />

        <VSlider
          class="relative"
          :model-value="localValue"
          :min="0"
          :max="maxValue"
          :show-value="false"
          size="sm"
          @update:model-value="onChange"
        />
      </div>

      <span class="w-10 text-right font-mono text-sm tabular-nums text-gray-dark-30 dark:text-white">
        {{ displayValue }}
      </span>
    </template>

    <span v-else class="font-mono text-sm text-gray-main">—</span>
  </div>
</template>
