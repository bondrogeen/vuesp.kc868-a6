// Default script capability manifest derived from generated device metadata.
// Pure TypeScript: runtime dependencies are relative imports only so Node
// type stripping can execute it directly in tests and generators.

import type { CapabilityManifest, EventSpec } from 'vuesp-components/script/core';

import {
  SCRIPT_EVENTS,
  SCRIPT_EVENT_ARG_NAMES,
  SCRIPT_FUNCTIONS,
  SCRIPT_LIMITS,
} from '../../generated/scriptManifest.ts';
import { SCRIPT_DATA } from '../../generated/scriptData.ts';

export const EVENT_ARG_NAMES: Readonly<Record<string, readonly string[]>> =
  SCRIPT_EVENT_ARG_NAMES;

export const getEventArgNames = (name: string): readonly string[] =>
  EVENT_ARG_NAMES[name] ?? [];

const REMOTE_EVENT_NAME = 'remote';

/** The dynamic event declaration used for remote handlers. */
export const getRemoteEvent = (manifest: CapabilityManifest): EventSpec | undefined => {
  const flagged = manifest.events.find((event) => event.dynamicArgs === true);
  if (flagged) return flagged;
  // Older manifests did not carry dynamicArgs; fall back to the well-known name.
  return manifest.events.find(
    (event) => event.name === REMOTE_EVENT_NAME && event.dynamicArgs !== false,
  );
};

function scriptDataKind(kind: string): 'int' | 'uint' | 'float' | 'string' {
  if (kind === 'uint' || kind === 'int' || kind === 'float') return kind;
  return 'string';
}

export const DEFAULT_MANIFEST: CapabilityManifest = {
  vm: 1,
  maxScripts: SCRIPT_LIMITS.maxSavedScripts,
  cacheSlots: SCRIPT_LIMITS.cacheSlots,
  maxCodeBytes: SCRIPT_LIMITS.maxCodeBytes,
  maxStack: SCRIPT_LIMITS.stackSize,
  vars: SCRIPT_LIMITS.vars,
  maxStringLen: SCRIPT_LIMITS.maxStringLen,
  maxArrayLen: SCRIPT_LIMITS.maxArrayLen,
  maxEventParams: SCRIPT_LIMITS.maxEventParams,
  functions: SCRIPT_FUNCTIONS.map(({ id, name, min, max, ret }) => ({ id, name, min, max, ret })),
  events: SCRIPT_EVENTS.map(({ id, name, params, args, dynamicArgs }) => ({
    id,
    name,
    params,
    args,
    dynamicArgs,
  })),
  dataVars: SCRIPT_DATA.map((item) => ({
    name: `$${item.struct}.${item.name}`,
    kind: scriptDataKind(item.kind),
    writable: item.writable,
  })),
  limits: {
    instrPerTick: SCRIPT_LIMITS.instrPerTick,
    usPerTick: SCRIPT_LIMITS.usPerTick,
    updateBudgetUs: SCRIPT_LIMITS.updateBudgetUs,
  },
};
