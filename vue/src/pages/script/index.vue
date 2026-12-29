<script setup lang="ts">
import { useDebounceFn } from '@vueuse/core';
import { computed, onMounted, ref, watch } from 'vue';
import { ScriptStudioPage } from 'vuesp-components/components';
import type {
  IScriptStudioAdapter,
  IScriptStudioDetails,
} from 'vuesp-components/types';

import { useToast } from 'vuesp-components/composables';
import { configureScriptCore } from 'vuesp-components/script/core';
import type { IArgumentCompletion, IArgumentValue, TRemoteEvents } from 'vuesp-components/script/core';
import { EVENT_ARG_NAMES } from '@/scriptProfile';
import { useLocale } from '@/composables/useLocale';
import { CMD, KEY } from '@/generated/protocol';
import { useStore } from '@/composables/useStore';
import { useBytecodeCompile } from '@/composables/script/useBytecodeCompile';
import { useBytecodeScripts } from '@/composables/script/useBytecodeScripts';
import { useLogs } from '@/composables/script/useLogs';
import { useProjectConfig } from '@/composables/useProjectConfig';
import type { IRuntimeMetric } from '@/types';
import { fetchPeerEventsList } from '@/utils/peerRpc';
import {
  SCRIPT_STATE,
  getMessageText,
  getVmErrorName,
  isScriptError,
} from '@/utils/scriptStudio';

const COMPILE_DEBOUNCE_MS = 350;
const IMPORT_ACCEPT = '.js,.txt,.vjs';
const SCRIPT_DOCS_URL = 'https://docs.vuesp.ru/vuesp/scripts/';

const { $t } = useLocale();
const { warning } = useToast();
const { main, suggestions, constants, message: wsMessage, wsSend, isInit } = useStore();
const { logs } = useLogs(wsMessage);
const projectConfig = useProjectConfig();

const { manifest, result, isVmAvailable, diagnostics, hex, stackMax, byteCount, loadCapabilities, compileSource, resetResult } = useBytecodeCompile(constants);

const remoteEvents = ref<TRemoteEvents>({});

watch(
  [manifest, remoteEvents],
  ([value, cache]) =>
    configureScriptCore({ manifest: value, eventArgNames: EVENT_ARG_NAMES, remoteEvents: cache }),
  { immediate: true },
);

const { scripts, runtime, isBusy, onRefresh, onSave, onRemove, onRun, onStop, onStopAll, onLoad } = useBytecodeScripts(manifest);

const formatIp = (value: number): string =>
  [0, 8, 16, 24].map((shift) => (value >>> shift) & 0xff).join('.');

const onlinePeers = computed(() => {
  if (!projectConfig.features.discovery) return [];
  const ownId = main.value.info.id;
  return Object.values(main.value.discovery)
    .filter((peer) => peer.id && peer.status === 1 && peer.id !== ownId)
    .sort((a, b) => a.id - b.id);
});

const peers = computed<IArgumentValue[]>(() =>
  onlinePeers.value.map((peer) => {
    const label = `0x${peer.id.toString(16).toUpperCase().padStart(8, '0')}`;
    return {
      label,
      insert: label,
      detail: `${formatIp(peer.ip)} · online`,
      match: `${peer.id} ${label}`,
      kind: 'peer' as const,
    };
  }),
);

const subscribePeers = computed<IArgumentValue[]>(() =>
  onlinePeers.value.map((peer) => {
    const ip = formatIp(peer.ip);
    const hex = `0x${peer.id.toString(16).toUpperCase().padStart(8, '0')}`;
    const label = `${peer.id} (${ip})`;
    return {
      label,
      insert: String(peer.id),
      detail: `${ip} · online`,
      match: `${peer.id} ${ip} ${hex} ${label}`,
      kind: 'peer' as const,
    };
  }),
);

const subscribeEvents = computed<IArgumentValue[]>(() =>
  Object.entries(remoteEvents.value).map(([name, args]) => ({
    label: name,
    insert: name,
    detail: args.length ? args.join(', ') : 'no arguments',
    match: `${name} ${args.join(' ')}`,
    kind: 'event' as const,
  })),
);

let peerEventsPending = false;
const loadRemoteEvents = async (): Promise<void> => {
  if (!projectConfig.features.script || !projectConfig.features.discovery) return;
  const ids = onlinePeers.value.map((peer) => peer.id);
  if (ids.length === 0 || peerEventsPending) return;
  peerEventsPending = true;
  try {
    const results = await Promise.allSettled(ids.map((id) => fetchPeerEventsList(id)));
    const merged: Record<string, readonly string[]> = { ...remoteEvents.value };
    for (const result of results) {
      if (result.status === 'rejected') {
        console.warn('[peer-rpc]', getMessageText(result.reason));
        continue;
      }
      for (const [name, args] of Object.entries(result.value)) merged[name] = args;
    }
    remoteEvents.value = merged;
  } finally {
    peerEventsPending = false;
  }
};

watch(
  () => onlinePeers.value.map((peer) => peer.id).join(','),
  (ids) => {
    if (ids) void loadRemoteEvents();
  },
  { immediate: true },
);

const hexByte = (value: number): string => value.toString(16).padStart(2, '0');

const dallasSensors = computed<IArgumentValue[]>(() =>
  Object.values(main.value.dallas)
    .slice()
    .sort((a, b) => a.index - b.index)
    .map((sensor) => {
      const address = sensor.address.map(hexByte).join('');
      return {
        label: `#${sensor.index} · GPIO${sensor.gpio} · ${address.toUpperCase()}`,
        insert: `'${address}'`,
        detail: `${sensor.temp.toFixed(1)} °C`,
        match: `${sensor.index} ${sensor.gpio} ${address}`,
        kind: 'sensor' as const,
      };
    }),
);

const argumentCompletions = computed<IArgumentCompletion[]>(() => [
  { functionName: 'udp', argIndex: 0, items: peers.value },
  { functionName: 'ds', argIndex: 0, items: dallasSensors.value },
  { functionName: 'subscribe', argIndex: 0, items: subscribePeers.value },
  { functionName: 'subscribe', argIndex: 1, items: subscribeEvents.value },
]);

const requestPeers = () => {
  if (!projectConfig.features.discovery) return;
  wsSend(KEY.DISCOVERY, { command: CMD.GET });
  wsSend(KEY.INFO);
};

watch(isInit, (ready) => {
  if (ready) requestPeers();
}, { immediate: true });
onMounted(requestPeers);

const maxScripts = computed(() => manifest.value.maxScripts ?? projectConfig.maxSavedScripts);

const loadedCount = computed(
  () => scripts.value.filter((script) => (script.state & SCRIPT_STATE.LOADED) !== 0).length,
);

const metrics = computed<IRuntimeMetric[]>(() => {
  const value = runtime.value;
  const errorName = value?.error ? getVmErrorName(value.error) : $t('scriptStudio.noError');
  const errorScript = scripts.value.find((script) => isScriptError(script.state))?.name ?? '';
  const errorText = [errorName, errorScript].filter(Boolean).join(' · ');
  return [
    { key: 'scripts', label: $t('scriptStudio.savedCount'), value: `${scripts.value.length}/${maxScripts.value}` },
    { key: 'cacheSlots', label: $t('scriptStudio.cacheSlots'), value: String(manifest.value.cacheSlots ?? projectConfig.cacheSlots) },
    { key: 'vm', label: 'VM', value: `v${manifest.value.vm}` },
    {
      key: 'lastError',
      label: $t('scriptStudio.lastError'),
      value: errorText,
      isError: Boolean(value?.error),
      title: errorText,
    },
    { key: 'errorPc', label: 'Error PC', value: String(value?.errorPc ?? 0) },
    { key: 'vmScripts', label: $t('scriptStudio.vmScripts'), value: String(loadedCount.value) },
  ];
});

const getDetails = (): IScriptStudioDetails => ({
  disassembly: result.value?.disassembly ?? '',
  hex: hex.value,
});

const compileOnChange = useDebounceFn((source: string) => {
  compileSource(source);
}, COMPILE_DEBOUNCE_MS);

const ensureResult = (isOk: boolean, action: string): void => {
  if (!isOk) throw new Error(`${action} failed`);
};

const adapter: IScriptStudioAdapter = {
  options: {
    importAccept: IMPORT_ACCEPT,
    docsUrl: SCRIPT_DOCS_URL,
    details: true,
    defaultSuggestions: true,
    get maxScripts() {
      return manifest.value.maxScripts ?? projectConfig.maxSavedScripts;
    },
  },
  scripts,
  logs,
  isVmAvailable: () => isVmAvailable.value,
  isBusy: () => isBusy.value,
  init: async () => {
    await loadCapabilities();
    void loadRemoteEvents();
  },
  refresh: async () => {
    if (!isVmAvailable.value) return;
    await onRefresh();
    void loadRemoteEvents();
  },
  load: async (scriptName) => {
    const payload = await onLoad(scriptName);
    if (!payload) return null;
    const compiled = compileSource(payload.source);
    if (
      !compiled.ok ||
      !compiled.bytecode ||
      compiled.bytecode.length !== payload.bytes.length ||
      !compiled.bytecode.every((byte, i) => byte === payload.bytes[i])
    ) {
      warning($t('scriptStudio.sourceMismatch'));
    }
    return { name: payload.name, source: payload.source };
  },
  save: async ({ name, source, runAfter }) => {
    const compiled = compileSource(source);
    if (!compiled.ok || !compiled.bytecode) {
      const detail = compiled.errors.map((error) => error.message).join('\n');
      throw new Error(detail || 'compile failed');
    }
    ensureResult(await onSave(name, compiled.bytecode, source, runAfter), 'save');
    return { name };
  },
  remove: async (scriptName) => {
    ensureResult(await onRemove(scriptName), 'remove');
  },
  run: async (scriptName) => {
    ensureResult(await onRun(scriptName), 'run');
  },
  stop: async (scriptName) => {
    ensureResult(await onStop(scriptName), 'stop');
  },
  stopAll: async () => {
    ensureResult(await onStopAll(), 'stop all');
  },
  clearLogs: () => {
    logs.value = [];
  },
  onSourceChange: (source) => {
    void compileOnChange(source);
  },
  getManifest: () => manifest.value,
  getErrors: () => diagnostics.value,
  getSuggestions: () => suggestions.value,
  getArgumentCompletions: () => argumentCompletions.value,
  getRemoteEvents: () => remoteEvents.value,
  getStackMax: () => stackMax.value,
  getByteCount: () => byteCount.value,
  getMetrics: () => metrics.value,
  getDetails,
  resetDraft: () => {
    resetResult();
  },
};
</script>

<template>
  <div class="mb-6 flex items-center justify-between">
    <h1>{{ $t('menu.script') }}</h1>
  </div>

  <ScriptStudioPage :adapter="adapter" :t="$t" />
</template>
