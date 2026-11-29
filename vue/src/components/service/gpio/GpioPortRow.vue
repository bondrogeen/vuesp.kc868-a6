<script setup lang="ts">
import { computed } from 'vue';

import { VButton, VIcon, VSelect, VSwitch } from 'vuesp-components/components';

import { useLocale } from '@/composables/useLocale';
import type { IPort } from '@/types';
import type { IGpioInterrupt, IGpioMode, IGpioPortRowEmits, IGpioPortRowProps } from './types';
import {
  GPIO_INTERRUPTS,
  GPIO_INTERRUPT_CHANGE,
  getAvailableModes,
  getInterruptLabel,
  getLedClass,
  getModeDescriptionKey,
  getModeLabel,
  getPortRole,
  getRoleStyle,
  hasPortSettings,
  isInputPort,
  isValueVisible,
} from './helpers';
import GpioModeBadges from './GpioModeBadges.vue';
import GpioPortValue from './GpioPortValue.vue';

const { port, isExpanded = false } = defineProps<IGpioPortRowProps>();

const emit = defineEmits<IGpioPortRowEmits>();

const { $t } = useLocale();

const role = computed(() => getPortRole(port));
const roleStyle = computed(() => getRoleStyle(role.value));
const ledClass = computed(() => getLedClass(port));
const isExpandable = computed(() => hasPortSettings(port));
const modeItems = computed(() => getAvailableModes(port));
const hasModeChoice = computed(() => modeItems.value.length > 1);
const modeLabel = computed(() => getModeLabel(port) || '—');
const modeDescription = computed(() => {
  const key = getModeDescriptionKey(port);

  return key ? $t(key) : '';
});
const interruptLabel = computed(() => getInterruptLabel(port));
const showButton = computed(() => isInputPort(port) && port.interrupt === GPIO_INTERRUPT_CHANGE);
const showValue = computed(() => isValueVisible(port));

const onRowClick = () => {
  if (isExpandable.value) emit('toggle', port.gpio);
};

const onToggle = () => emit('toggle', port.gpio);

const onValue = (target: IPort, value: number) => emit('value', target, value);

const onMode = (item: IGpioMode) => emit('mode', port, item.value);

const onInterrupt = (item: IGpioInterrupt) => emit('interrupt', port, item.value);

const onIsButton = (value: boolean) => emit('isButton', port, value);
</script>

<template>
  <div
    class="relative border-b border-gray-light-10/60 last:border-b-0 dark:border-white/5"
    :class="{ 'bg-cyan-main/5': isExpanded }"
  >
    <span class="absolute inset-y-2 left-0 w-1 rounded-r-full" :class="roleStyle.bar" />

    <div
      class="grid grid-cols-[minmax(0,1fr)_2rem] items-center gap-x-3 gap-y-2 px-4 py-3 md:grid-cols-[minmax(0,1fr)_minmax(12rem,auto)_2.5rem] md:gap-4"
      :class="isExpandable ? 'cursor-pointer hover:bg-gray-light-30/60 dark:hover:bg-white/5' : ''"
      @click="onRowClick"
    >
      <div class="flex min-w-0 items-center gap-3">
        <span class="size-2 shrink-0 rounded-full" :class="ledClass" />

        <span class="truncate font-mono text-sm text-gray-dark-25 dark:text-gray-main">
          GPIO <span class="text-gray-dark-30 dark:text-white">{{ port.gpio }}</span>
        </span>

        <GpioModeBadges class="md:hidden" :port="port" compact />
        <GpioModeBadges class="hidden md:flex" :port="port" />
      </div>

      <GpioPortValue v-if="showValue" class="col-span-2 md:col-span-1" :port="port" @value="onValue" />
      <span v-else class="hidden md:block md:col-span-1" />

      <div class="col-start-2 row-start-1 flex justify-end md:col-start-3">
        <VButton
          v-if="isExpandable"
          type="icon"
          size="sm"
          color="gray"
          variant="ghost"
          :aria-expanded="isExpanded"
          :aria-controls="`gpio-panel-${port.gpio}`"
          :aria-label="$t('gpio.settings', { gpio: port.gpio })"
          :title="$t('gpio.settings', { gpio: port.gpio })"
          @click.stop="onToggle"
        >
          <VIcon name="chevron-down" class="size-5 transition-transform" :class="{ 'rotate-180': isExpanded }" />
        </VButton>

        <span v-else class="size-8" />
      </div>
    </div>

    <div
      v-if="isExpanded && isExpandable"
      :id="`gpio-panel-${port.gpio}`"
      class="border-t border-gray-light-10/60 bg-gray-light-30/40 px-4 pb-4 pt-4 dark:border-white/5 dark:bg-white/5"
    >
      <div class="grid gap-4" :class="{ 'sm:grid-cols-2': isInputPort(port) }">
        <div v-if="hasModeChoice" :class="{ 'sm:col-span-2': !isInputPort(port) }">
          <VSelect
            size="sm"
            hide-message
            :model-value="modeLabel"
            :label="$t('mode')"
            :items="modeItems"
            @change="onMode"
          />

          <p v-if="modeDescription" class="mt-1 text-xs text-gray-dark-25 dark:text-gray-main">
            {{ modeDescription }}
          </p>
        </div>

        <div v-if="isInputPort(port)" :class="{ 'sm:col-span-2': !hasModeChoice }">
          <VSelect
            size="sm"
            hide-message
            :model-value="interruptLabel"
            :label="$t('interrupt')"
            :items="GPIO_INTERRUPTS"
            @change="onInterrupt"
          />
        </div>
      </div>

      <div v-if="showButton" class="mt-4">
        <VSwitch
          :model-value="Boolean(port.isButton)"
          :label="$t('gpio.button')"
          :description="$t('message.shortPress')"
          @update:model-value="onIsButton"
        />
      </div>

      <p class="mt-4 text-xs text-gray-dark-25 dark:text-gray-main">{{ $t('gpio.applyHint') }}</p>
    </div>
  </div>
</template>
