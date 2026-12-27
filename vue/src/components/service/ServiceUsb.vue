<script setup lang="ts">
import { computed, onMounted, ref } from 'vue';
import { useFetch } from '@vueuse/core';

import { VButton, VCard, VIcon } from 'vuesp-components/components';

import { useLocale } from '@/composables/useLocale';
import { API } from '@/utils/const';

interface IUsbStatus {
  mode: string;
  modeId: number;
  connected: boolean;
}

interface IUsbResponse {
  state?: boolean;
  mode?: string;
  modeId?: number;
  connected?: boolean;
  reboot?: boolean;
}

const MODES = [
  'off',
  'cdc',
  'hid_keyboard',
  'hid_mouse',
  'hid_keyboard_mouse',
  'msc',
  'vendor',
  'composite',
  'msc_littlefs',
  'uart_bridge',
] as const;

const keyboardModes = new Set<string>(['hid_keyboard', 'hid_keyboard_mouse', 'composite']);
const mouseModes = new Set<string>(['hid_mouse', 'hid_keyboard_mouse', 'composite']);
const mouseButtons = [0, 1, 2] as const;

const { $t } = useLocale();

const status = ref<IUsbStatus | null>(null);
const selectedMode = ref<string>('off');
const isLoading = ref(false);
const isApplying = ref(false);
const syncBusy = ref(false);
const hidBusy = ref(false);
const error = ref('');
const hidText = ref('hello from vuesp');
const mouseDx = ref(20);
const mouseDy = ref(0);

const modes = computed(() => MODES.map((id) => ({ id, label: $t(`usb.modes.${id}`) })));
const activeMode = computed(() => status.value?.mode ?? 'off');
const isConnected = computed(() => status.value?.connected === true);
const isChanged = computed(() => status.value !== null && selectedMode.value !== status.value.mode);
const isKeyboardActive = computed(() => keyboardModes.has(activeMode.value));
const isMouseActive = computed(() => mouseModes.has(activeMode.value));
const isMscLittlefsActive = computed(() => activeMode.value === 'msc_littlefs');
const isUartBridgeActive = computed(() => activeMode.value === 'uart_bridge');

const loadStatus = async (): Promise<void> => {
  isLoading.value = true;
  error.value = '';
  try {
    const { data, error: fetchError } = await useFetch(`${API}/usb`, { cache: 'no-store' }).get().json();
    const value = data.value as IUsbStatus | null;
    if (fetchError.value || !value) {
      error.value = $t('usb.errors.load');
      return;
    }
    status.value = value;
    selectedMode.value = value.mode;
  } catch {
    error.value = $t('usb.errors.load');
  } finally {
    isLoading.value = false;
  }
};

const applyMode = async (): Promise<void> => {
  if (!isChanged.value) return;
  isApplying.value = true;
  error.value = '';
  try {
    const { data, error: fetchError } = await useFetch(
      `${API}/usb/mode?mode=${encodeURIComponent(selectedMode.value)}`,
    )
      .post()
      .json();
    const value = data.value as IUsbResponse | null;
    if (fetchError.value || !value?.state) {
      error.value = $t('usb.errors.apply');
      return;
    }
    const modeId = MODES.indexOf(selectedMode.value as (typeof MODES)[number]);
    status.value = { mode: selectedMode.value, modeId: Math.max(0, modeId), connected: false };
  } catch {
    error.value = $t('usb.errors.apply');
  } finally {
    isApplying.value = false;
  }
};

const syncMsc = async (): Promise<void> => {
  syncBusy.value = true;
  error.value = '';
  try {
    const { data, error: fetchError } = await useFetch(`${API}/usb/msc/sync`).post().json();
    const value = data.value as IUsbResponse | null;
    if (fetchError.value || !value?.state) {
      error.value = $t('usb.errors.sync');
      return;
    }
  } catch {
    error.value = $t('usb.errors.sync');
  } finally {
    syncBusy.value = false;
  }
};

const sendHid = async (path: string): Promise<void> => {
  hidBusy.value = true;
  error.value = '';
  try {
    const { data, error: fetchError } = await useFetch(`${API}${path}`).post().json();
    const value = data.value as IUsbResponse | null;
    if (fetchError.value || !value?.state) {
      error.value = $t('usb.errors.hid');
      return;
    }
  } catch {
    error.value = $t('usb.errors.hid');
  } finally {
    hidBusy.value = false;
  }
};

const sendText = async (): Promise<void> => {
  if (!hidText.value) return;
  await sendHid(`/usb/hid/type?text=${encodeURIComponent(hidText.value)}`);
};

const moveMouse = async (): Promise<void> => {
  await sendHid(`/usb/hid/mouse?dx=${encodeURIComponent(String(mouseDx.value))}&dy=${encodeURIComponent(String(mouseDy.value))}`);
};

const clickMouse = async (button: number): Promise<void> => {
  await sendHid(`/usb/hid/click?button=${button}`);
};

onMounted(loadStatus);
</script>

<template>
  <div class="space-y-4 pb-10">
    <VCard :title="$t('usb.title')">
      <div class="space-y-4">
        <div class="flex flex-wrap items-center justify-between gap-4">
          <div class="flex flex-wrap items-center gap-2">
            <span
              class="size-2 rounded-full"
              :class="isConnected ? 'bg-green-500' : 'bg-gray-main'"
            />
            <span class="text-sm">
              {{ isConnected ? $t('usb.connected') : $t('usb.disconnected') }}
            </span>
            <span class="text-sm text-gray-dark-25 dark:text-gray-main">
              · {{ $t('usb.currentMode') }}: {{ $t(`usb.modes.${activeMode}`) }}
            </span>
          </div>

          <VButton
            size="sm"
            variant="soft"
            color="gray"
            :disabled="isLoading || isApplying"
            :loading="isLoading"
            :title="$t('usb.refresh')"
            :aria-label="$t('usb.refresh')"
            @click="loadStatus"
          >
            <VIcon name="refresh" :size="16" />
          </VButton>
        </div>

        <p v-if="error" class="rounded-md bg-red-500/10 px-4 py-2 text-sm text-red-500">
          {{ error }}
        </p>

        <div class="flex flex-col gap-2 sm:flex-row sm:items-end">
          <label class="flex-auto">
            <span class="mb-2 block text-xs text-gray-dark-25 dark:text-gray-main">
              {{ $t('usb.mode') }}
            </span>
            <select
              v-model="selectedMode"
              :disabled="isLoading || isApplying"
              class="h-10 w-full rounded-md border border-gray-light-10 bg-white/5 px-4 text-sm outline-none focus:border-cyan-main dark:border-gray-dark-30"
            >
              <option v-for="mode of modes" :key="mode.id" :value="mode.id">
                {{ mode.label }}
              </option>
            </select>
          </label>

          <VButton
            color="blue"
            variant="soft"
            :disabled="!isChanged || isLoading || isApplying"
            :loading="isApplying"
            @click="applyMode"
          >
            {{ $t('usb.apply') }}
          </VButton>
        </div>

        <p class="text-xs text-gray-dark-25 dark:text-gray-main">
          {{ $t('usb.applyHint') }}
        </p>
        <p
          v-if="isChanged"
          class="rounded-md bg-amber-500/10 px-4 py-2 text-xs text-amber-600 dark:text-amber-400"
        >
          {{ $t('usb.rebootWarning') }}
        </p>

        <VButton
          v-if="isMscLittlefsActive"
          color="cyan"
          variant="soft"
          :disabled="isLoading || syncBusy"
          :loading="syncBusy"
          @click="syncMsc"
        >
          {{ $t('usb.mscSync') }}
        </VButton>

        <p
          v-if="isUartBridgeActive"
          class="rounded-md bg-cyan-main/10 px-4 py-2 text-xs text-cyan-main"
        >
          {{ $t('usb.uartBridgeHint') }}
        </p>
      </div>
    </VCard>

    <VCard :title="$t('usb.hidTitle')">
      <div class="space-y-4">
        <p class="text-sm text-gray-dark-25 dark:text-gray-main">
          {{ $t('usb.hidHint') }}
        </p>

        <div class="flex flex-col gap-2 sm:flex-row">
          <input
            v-model="hidText"
            type="text"
            :maxlength="256"
            :disabled="!isKeyboardActive || hidBusy"
            :placeholder="$t('usb.hidText')"
            :aria-label="$t('usb.hidText')"
            class="h-10 min-w-0 flex-auto rounded-md border border-gray-light-10 bg-white/5 px-4 text-sm outline-none focus:border-cyan-main disabled:opacity-50 dark:border-gray-dark-30"
          />
          <VButton
            color="cyan"
            variant="soft"
            :disabled="!isKeyboardActive || !isConnected || hidBusy || !hidText"
            :loading="hidBusy"
            @click="sendText"
          >
            {{ $t('usb.sendText') }}
          </VButton>
        </div>

        <div class="flex flex-col gap-2 sm:flex-row sm:items-end">
          <label>
            <span class="mb-2 block text-xs text-gray-dark-25 dark:text-gray-main">
              dx
            </span>
            <input
              v-model.number="mouseDx"
              type="number"
              :disabled="!isMouseActive || hidBusy"
              class="h-10 w-24 rounded-md border border-gray-light-10 bg-white/5 px-4 text-sm outline-none focus:border-cyan-main disabled:opacity-50 dark:border-gray-dark-30"
            />
          </label>
          <label>
            <span class="mb-2 block text-xs text-gray-dark-25 dark:text-gray-main">
              dy
            </span>
            <input
              v-model.number="mouseDy"
              type="number"
              :disabled="!isMouseActive || hidBusy"
              class="h-10 w-24 rounded-md border border-gray-light-10 bg-white/5 px-4 text-sm outline-none focus:border-cyan-main disabled:opacity-50 dark:border-gray-dark-30"
            />
          </label>
          <VButton
            color="cyan"
            variant="soft"
            :disabled="!isMouseActive || !isConnected || hidBusy"
            :loading="hidBusy"
            @click="moveMouse"
          >
            {{ $t('usb.mouseMove') }}
          </VButton>
        </div>

        <div class="flex flex-wrap gap-2">
          <VButton
            v-for="button of mouseButtons"
            :key="button"
            color="cyan"
            variant="soft"
            :disabled="!isMouseActive || !isConnected || hidBusy"
            @click="clickMouse(button)"
          >
            {{ $t(`usb.click.${button}`) }}
          </VButton>
        </div>

        <p
          v-if="!isKeyboardActive && !isMouseActive"
          class="text-xs text-gray-dark-25 dark:text-gray-main"
        >
          {{ $t('usb.hidUnavailable') }}
        </p>
      </div>
    </VCard>
  </div>
</template>
