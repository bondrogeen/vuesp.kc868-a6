// Module lifecycle descriptors: validation and normalization.
// Pure function over loaded module descriptors and diagnostics.

export const LIFECYCLE_STAGES = {
  first: ['first-before-device', 'first'],
  setup: ['setup-before-device', 'setup', 'setup-after-server'],
  loop: ['loop-before-server', 'loop', 'loop-after-wifi'],
  time: ['time'],
};

export const LIFECYCLE_DEFAULT_STAGE = {
  first: 'first',
  setup: 'setup',
  loop: 'loop',
  time: 'time',
};

const LIFECYCLE_HOOKS = Object.keys(LIFECYCLE_STAGES);
const LIFECYCLE_KEYS = new Set(['order', 'include', ...LIFECYCLE_HOOKS]);
const CPP_IDENTIFIER = /^[A-Za-z_][A-Za-z0-9_]*$/;

const parseHookEntries = (raw) => (Array.isArray(raw) ? raw : [raw]);

export const normalizeModuleLifecycle = ({ modules, moduleIds, diagnostics }) => {
  const { fail } = diagnostics;
  const actions = [];
  const includes = [];

  for (const id of moduleIds) {
    const lifecycle = modules[id]?.firmware?.lifecycle;
    if (lifecycle === undefined) continue;
    const label = `config/modules/${id}.yaml: firmware.lifecycle`;
    if (!lifecycle || typeof lifecycle !== 'object' || Array.isArray(lifecycle)) {
      fail(`${label}: expected object`);
      continue;
    }
    for (const key of Object.keys(lifecycle)) {
      if (!LIFECYCLE_KEYS.has(key)) fail(`${label}.${key}: unknown key`);
    }
    const order = lifecycle.order;
    if (!Number.isInteger(order) || order < 0) {
      fail(`${label}.order: expected non-negative integer`);
    }
    if (lifecycle.include !== undefined) {
      const paths = Array.isArray(lifecycle.include) ? lifecycle.include : [lifecycle.include];
      if (paths.length === 0) fail(`${label}.include: expected non-empty path or list of paths`);
      for (const include of paths) {
        if (typeof include !== 'string' || include.length === 0) {
          fail(`${label}.include: expected non-empty string`);
        } else if (!include.startsWith('src/')) {
          fail(`${label}.include: must start with "src/" (got "${include}")`);
        } else {
          includes.push({ moduleId: id, path: include });
        }
      }
    }

    let hookCount = 0;
    let actionCount = 0;
    for (const hook of LIFECYCLE_HOOKS) {
      const raw = lifecycle[hook];
      if (raw === undefined) continue;
      hookCount++;
      const entries = parseHookEntries(raw);
      if (entries.length === 0) {
        fail(`${label}.${hook}: expected non-empty action or list`);
        continue;
      }
      entries.forEach((entry, index) => {
        const entryLabel = Array.isArray(raw) ? `${label}.${hook}[${index}]` : `${label}.${hook}`;
        let call = entry;
        let stage = LIFECYCLE_DEFAULT_STAGE[hook];
        if (typeof entry === 'string') {
          // Shorthand already assigned above.
        } else if (entry && typeof entry === 'object' && !Array.isArray(entry)) {
          for (const key of Object.keys(entry)) {
            if (key !== 'call' && key !== 'stage') {
              fail(`${entryLabel}.${key}: unknown key`);
            }
          }
          call = entry.call;
          if (entry.stage !== undefined) stage = entry.stage;
        } else {
          fail(`${entryLabel}: expected C++ function name or {call, stage}`);
          return;
        }
        if (typeof call !== 'string' || !CPP_IDENTIFIER.test(call)) {
          fail(`${entryLabel}: call must be a valid C++ identifier`);
          return;
        }
        if (!LIFECYCLE_STAGES[hook].includes(stage)) {
          fail(`${entryLabel}: stage must be one of ${LIFECYCLE_STAGES[hook].join(', ')}`);
          return;
        }
        actions.push({
          moduleId: id,
          hook,
          stage,
          order: Number.isInteger(order) ? order : 0,
          call,
          index: actionCount++,
        });
      });
    }
    if (hookCount === 0) {
      fail(`${label}: expected at least one of ${LIFECYCLE_HOOKS.join(', ')}`);
    }
  }

  const seenOrders = new Map();
  for (const action of actions) {
    const key = `${action.hook}:${action.stage}:${action.order}`;
    const previous = seenOrders.get(key);
    if (previous) {
      fail(
        `config/modules/${action.moduleId}.yaml: firmware.lifecycle.order ${action.order} duplicates ` +
          `"${previous.moduleId}" in ${action.hook} stage "${action.stage}"`,
      );
    } else {
      seenOrders.set(key, action);
    }
  }

  actions.sort((a, b) => a.order - b.order || a.moduleId.localeCompare(b.moduleId) || a.index - b.index);
  return { actions, includes };
};
