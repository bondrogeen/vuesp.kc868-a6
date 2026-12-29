// Reading stage: YAML config, module descriptors and filesystem probes.
// Nothing here mutates project inputs; results are passed to normalization.

import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';

export const loadConfig = (root, YAML) => {
  const path = join(root, 'vuesp.config.yaml');
  if (!existsSync(path)) {
    return { error: `[config] missing ${path}` };
  }
  try {
    return { config: YAML.parse(readFileSync(path, 'utf8')) ?? {} };
  } catch (error) {
    return { error: `[config] cannot parse vuesp.config.yaml: ${error.message}` };
  }
};

export const loadModules = (root, YAML, diagnostics) => {
  const { fail } = diagnostics;
  const dir = join(root, 'config/modules');
  if (!existsSync(dir)) {
    fail('config/modules: directory is missing');
    return {};
  }
  const result = {};
  for (const file of readdirSync(dir).filter((item) => item.endsWith('.yaml')).sort()) {
    let module;
    try {
      module = YAML.parse(readFileSync(join(dir, file), 'utf8')) ?? {};
    } catch (error) {
      fail(`config/modules/${file}: ${error.message}`);
      continue;
    }
    if (typeof module.id !== 'string' || module.id.length === 0) {
      fail(`config/modules/${file}: missing id`);
      continue;
    }
    if (!module.label || typeof module.label.ru !== 'string' || typeof module.label.en !== 'string') {
      fail(`config/modules/${file}: label.ru and label.en are required`);
    }
    if (typeof module.category !== 'string' || module.category.length === 0) {
      fail(`config/modules/${file}: category is required`);
    }
    if (module.default !== undefined && typeof module.default !== 'boolean') {
      fail(`config/modules/${file}: default must be boolean`);
    }
    if (module.removable !== undefined && typeof module.removable !== 'boolean') {
      fail(`config/modules/${file}: removable must be boolean`);
    }
    if (module.firmware?.files !== undefined && !Array.isArray(module.firmware.files)) {
      fail(`config/modules/${file}: firmware.files must be an array`);
    }
    if (module.firmware?.srcFilter?.exclude !== undefined) {
      if (!Array.isArray(module.firmware.srcFilter.exclude) || module.firmware.srcFilter.exclude.some((item) => typeof item !== 'string')) {
        fail(`config/modules/${file}: firmware.srcFilter.exclude must be an array of strings`);
      }
    }
    if (module.firmware?.lifecycle !== undefined) {
      const lifecycle = module.firmware.lifecycle;
      if (lifecycle && typeof lifecycle === 'object' && !Array.isArray(lifecycle) && lifecycle.include !== undefined) {
        const includes = Array.isArray(lifecycle.include) ? lifecycle.include : [lifecycle.include];
        for (const include of includes) {
          if (typeof include !== 'string' || !include.startsWith('src/')) continue;
          if (!existsSync(join(root, include))) {
            fail(`config/modules/${file}: firmware.lifecycle.include "${include}" does not exist`);
          }
        }
      }
    }
    if (module.firmware?.protocol !== undefined) {
      const protocol = module.firmware.protocol;
      if (!protocol || typeof protocol !== 'object' || Array.isArray(protocol)) {
        fail(`config/modules/${file}: firmware.protocol must be an object`);
      } else {
        if (typeof protocol.file !== 'string' || protocol.file.length === 0) {
          fail(`config/modules/${file}: firmware.protocol.file is required`);
        } else if (!protocol.file.startsWith('src/')) {
          fail(`config/modules/${file}: firmware.protocol.file must start with "src/" (got "${protocol.file}")`);
        } else if (!existsSync(join(root, protocol.file))) {
          fail(`config/modules/${file}: firmware.protocol.file "${protocol.file}" does not exist`);
        }
        if (!Array.isArray(protocol.structs) || protocol.structs.length === 0) {
          fail(`config/modules/${file}: firmware.protocol.structs must be a non-empty array`);
        } else if (protocol.structs.some((item) => typeof item !== 'string' || item.length === 0)) {
          fail(`config/modules/${file}: firmware.protocol.structs must be an array of non-empty strings`);
        }
      }
    }
    if (module.web?.pages !== undefined && !Array.isArray(module.web.pages)) {
      fail(`config/modules/${file}: web.pages must be an array`);
    }
    if (module.requires?.board !== undefined && !Array.isArray(module.requires.board)) {
      fail(`config/modules/${file}: requires.board must be an array`);
    }
    if (module.requires?.features !== undefined && !Array.isArray(module.requires.features)) {
      fail(`config/modules/${file}: requires.features must be an array`);
    }
    if (module.conflicts?.features !== undefined && !Array.isArray(module.conflicts.features)) {
      fail(`config/modules/${file}: conflicts.features must be an array`);
    }
    if (result[module.id]) fail(`config/modules/${file}: duplicate module id "${module.id}"`);
    result[module.id] = module;
  }
  const structOwners = {};
  for (const [id, module] of Object.entries(result)) {
    const structs = module.firmware?.protocol?.structs;
    if (!Array.isArray(structs)) continue;
    for (const name of structs) {
      if (typeof name !== 'string' || name.length === 0) continue;
      if (structOwners[name] !== undefined) {
        fail(`config/modules: protocol struct "${name}" is declared by both "${structOwners[name]}" and "${id}"`);
      } else {
        structOwners[name] = id;
      }
    }
  }
  return result;
};

// Probe module-level script assets without embedding fs reads into normalization.
export const collectModuleFiles = (root, moduleIds) => {
  const result = {};
  for (const id of moduleIds) {
    const dir = join(root, 'config/modules', id);
    result[id] = {
      hasConstants: existsSync(join(dir, 'constants.json')),
      hasSuggestions: existsSync(join(dir, 'suggestions.json')),
      hasExamples: existsSync(join(dir, 'examples')),
    };
  }
  return result;
};

// Returns locale file basenames, or null when the locales directory is absent.
export const collectLocaleNames = (root) => {
  const dir = join(root, 'vue/json/locales');
  if (!existsSync(dir)) return null;
  return readdirSync(dir)
    .filter((file) => file.endsWith('.json'))
    .map((file) => file.slice(0, -5));
};
