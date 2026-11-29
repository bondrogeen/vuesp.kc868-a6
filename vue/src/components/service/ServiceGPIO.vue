<script setup lang="ts">
import { computed, ref } from 'vue';

import type { IPort } from '@/types';

import { CMD } from '@/generated/protocol';
import { KEY } from '@/utils/const';

import { useDebounceFn, useFetch } from '@vueuse/core';

import { VButton, VCard, VDropdown, VEmptyState, VIcon, VList } from 'vuesp-components/components';

import { useConnection } from '@/composables/useConnection';
import { useLocale } from '@/composables/useLocale';
import { PATH_FS, pathGPIO } from '@/utils/const';
import GpioPortRow from './gpio/GpioPortRow.vue';
import { getPortRole } from './gpio/helpers';
import type { IGpioMenuEntry } from './gpio/types';

const { $t } = useLocale();
const { main, onSend, onDialog } = useConnection((send) => {
  send(KEY.PORT, { gpio: 0, command: CMD.GET_ALL });
});

const listMenu: IGpioMenuEntry[] = [{ name: $t('restore'), value: 1, icon: 'refresh' }];

const expandedGpio = ref<number | null>(null);
const isDirty = ref(false);

const ports = computed(() => Object.values(main.value.ports).sort((a, b) => a.gpio - b.gpio));
const activePorts = computed(() => ports.value.filter((port) => !port.disabled));
const servicePorts = computed(() => ports.value.filter((port) => Boolean(port.disabled)));

const totalLabel = computed(() => $t('gpio.ports', { count: ports.value.length }));

const onToggle = (gpio: number) => {
  expandedGpio.value = expandedGpio.value === gpio ? null : gpio;
};

const sendValue = (port: IPort, value: number) => onSend(KEY.PORT, { ...port, command: CMD.SET, value });
const pendingValue = ref<{ port: IPort; value: number } | null>(null);
const sendValueDebounced = useDebounceFn(() => {
  const next = pendingValue.value;

  if (!next) return;

  pendingValue.value = null;
  sendValue(next.port, next.value);
}, 500);

const flushPendingValue = () => {
  const next = pendingValue.value;

  if (!next) return;

  pendingValue.value = null;
  sendValue(next.port, next.value);
};

const onValue = (port: IPort, value: number) => {
  const role = getPortRole(port);

  if (role === 'pwm' || role === 'dac') {
    pendingValue.value = { port, value };
    sendValueDebounced();
    return;
  }

  sendValue(port, value);
};

const updatePort = (port: IPort, patch: Partial<IPort>) => {
  const target = main.value.ports[String(port.gpio)];

  if (!target) return;

  Object.assign(target, patch);
  isDirty.value = true;
  onSend(KEY.PORT, { ...target, command: CMD.CHANGE });
};

const onMode = (port: IPort, value: number) => updatePort(port, { mode: value });

const onInterrupt = (port: IPort, value: number) => updatePort(port, { interrupt: value });

const onIsButton = (port: IPort, value: boolean) => updatePort(port, { isButton: value ? 1 : 0 });

const onReboot = () => onSend(KEY.REBOOT);
const onSureReboot = () => onDialog({ value: true, message: $t('dialog.doRestart'), callback: onReboot });

const onSave = () => {
  flushPendingValue();
  onSend(KEY.PORT, { gpio: 0, command: CMD.SAVE });
  isDirty.value = false;
  onSureReboot();
};

const onRestore = async () => {
  const { data } = await useFetch(`${PATH_FS}?file=${pathGPIO}`).delete().json();

  if (data.value?.state) onReboot();
};

const onSureRestore = () => onDialog({ value: true, message: $t('gpio.restoreConfirm'), callback: onRestore });

const onMenu = (item: IGpioMenuEntry, hide: (event: Event) => void) => {
  hide(new Event('hide'));
  if (item.value === 1) onSureRestore();
};
</script>

<template>
  <div class="max-w-5xl" :class="isDirty ? 'pb-28 md:pb-6' : 'pb-6'">
    <VCard v-if="ports.length" variant="glass" padding="none">
      <div class="flex flex-wrap items-center gap-3 border-b border-gray-light-10/70 px-4 py-2.5 dark:border-white/10">
        <div class="flex items-center gap-2">
          <span class="size-2.5 rounded-full bg-cyan-main" />
          <span class="text-sm font-medium">{{ totalLabel }}</span>
        </div>

        <div class="ml-auto flex flex-wrap items-center gap-2">
          <VButton
            size="sm"
            color="blue"
            variant="soft"
            :disabled="!isDirty"
            :title="isDirty ? $t('save') : $t('gpio.noChanges')"
            :aria-label="isDirty ? $t('save') : $t('gpio.noChanges')"
            @click="onSave"
          >
            <VIcon name="save" :size="14" />
            {{ $t('save') }}
            <span v-if="isDirty" class="size-2 rounded-full bg-amber-main" />
          </VButton>

          <VDropdown right="0">
            <template #activator="{ on }">
              <VButton
                type="icon"
                size="sm"
                variant="ghost"
                color="gray"
                :title="$t('gpio.more')"
                :aria-label="$t('gpio.more')"
                @click="on.click"
              >
                <VIcon name="more" :size="16" />
              </VButton>
            </template>

            <template #default="{ hide }">
              <VList :items="listMenu" @click="(item) => onMenu(item, hide)">
                <template #default="{ item }">
                  <VIcon :name="item.icon" :size="14" />
                  <span class="ms-2">{{ item.name }}</span>
                </template>
              </VList>
            </template>
          </VDropdown>
        </div>
      </div>

      <GpioPortRow
        v-for="port in activePorts"
        :key="port.gpio"
        :port="port"
        :is-expanded="expandedGpio === port.gpio"
        @toggle="onToggle"
        @value="onValue"
        @mode="onMode"
        @interrupt="onInterrupt"
        @is-button="onIsButton"
      />

      <template v-if="servicePorts.length">
        <div
          class="px-4 py-2 text-xs uppercase tracking-wider text-gray-dark-25 dark:text-gray-main"
        >
          {{ $t('gpio.service') }}
        </div>

        <GpioPortRow
          v-for="port in servicePorts"
          :key="port.gpio"
          :port="port"
          :is-expanded="false"
          @toggle="onToggle"
          @value="onValue"
          @mode="onMode"
          @interrupt="onInterrupt"
          @is-button="onIsButton"
        />
      </template>
    </VCard>

    <VEmptyState v-else icon="gpio" :title="$t('gpio.empty')" :description="$t('gpio.emptyHint')" />

    <Teleport to="body">
      <div
        v-if="isDirty"
        class="fixed inset-x-0 bottom-0 z-10 border-t border-gray-light-10/60 bg-white/95 px-4 py-3 backdrop-blur md:hidden dark:border-white/10 dark:bg-night-main/95"
      >
        <div class="mx-auto flex max-w-5xl items-center justify-between gap-3">
          <p class="text-xs text-gray-dark-25 dark:text-gray-main">{{ $t('gpio.unsaved') }}</p>

          <VButton color="blue" size="sm" @click="onSave">{{ $t('save') }}</VButton>
        </div>
      </div>
    </Teleport>
  </div>
</template>
