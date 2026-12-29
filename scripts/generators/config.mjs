#!/usr/bin/env node
// Generates firmware and web configuration from vuesp.config.yaml.
//
// Pipeline (see scripts/generators/config/):
//   load -> normalize/validate -> resolve -> render artifacts -> output
//
// Inputs:
//   vuesp.config.yaml
//   config/modules/*.yaml
//
// Outputs (see scripts/generators/config/artifacts.mjs):
//   src/generated/vuespConfig.h
//   src/generated/moduleLifecycle.h
//   src/generated/scriptManifest.h
//   src/generated/scriptEventsText.h
//   vue/src/generated/vuespConfig.ts
//   vue/src/generated/modules.ts
//   vue/src/generated/servicePages.ts
//   vue/src/generated/dashboardCards.ts
//   vue/src/generated/pages.json
//   vue/src/generated/localeSections.json
//   vue/src/generated/dashboardTypes.json
//   src/generated/gpioConfig.h
//   src/generated/protocol.modules.h
//   platformio.generated.ini
//   config/project.resolved.json
//   config/modules.generated.json
//   vue/json/menu.json
//   vuesp.config.schema.json
//
// Usage:
//   node scripts/generators/config.mjs
//   node scripts/generators/config.mjs --check
//   node scripts/generators/config.mjs --preview

import { createRequire } from 'node:module';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

import { buildArtifacts } from './config/artifacts.mjs';
import { createDiagnostics } from './config/diagnostics.mjs';
import { collectLocaleNames, collectModuleFiles, loadConfig, loadModules } from './config/load.mjs';
import { normalizeConfig } from './config/normalize.mjs';
import { findStaleArtifacts, writeArtifacts } from './config/output.mjs';
import { resolveConfig } from './config/resolve.mjs';

const requireFromWeb = createRequire(new URL('../../vue/package.json', import.meta.url));
let YAML;
try {
  YAML = requireFromWeb('yaml');
} catch {
  console.error('[config] missing "yaml" dependency; run: cd vue && npm install');
  process.exit(1);
}

// Override project root for fixture runs; default is the repository root.
const root = process.env.VUESP_CONFIG_ROOT ? resolve(process.env.VUESP_CONFIG_ROOT) : resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const isCheck = process.argv.includes('--check');
const isPreview = process.argv.includes('--preview');

const diagnostics = createDiagnostics();
const loaded = loadConfig(root, YAML);
if (loaded.error) {
  console.error(loaded.error);
  process.exit(1);
}

const modules = loadModules(root, YAML, diagnostics);
const moduleFiles = collectModuleFiles(root, Object.keys(modules));
const localeNames = collectLocaleNames(root);
const model = normalizeConfig({
  config: loaded.config,
  modules,
  moduleFiles,
  localeNames,
  diagnostics,
});

for (const message of diagnostics.notices) console.warn(`[config] warning: ${message}`);
for (const message of diagnostics.warnings) console.warn(`[config] warning: ${message}`);
if (diagnostics.errors.length > 0) {
  for (const message of diagnostics.errors) console.error(`[config] error: ${message}`);
  process.exit(1);
}

const { resolved, configSnapshot } = resolveConfig(model);
const artifacts = buildArtifacts({ model, resolved, configSnapshot });

if (isCheck) {
  const stale = findStaleArtifacts(root, artifacts);
  if (stale.length > 0) {
    console.error('[config] generated files are stale:');
    for (const path of stale) console.error(`  ${path}`);
    console.error('[config] run: cd vue && npm run config');
    process.exit(1);
  }
  console.log('[config] up to date');
} else if (!isPreview) {
  writeArtifacts(root, artifacts);
  console.log('[config] generated vuespConfig.h, moduleLifecycle.h, scriptManifest.h, scriptEventsText.h, web config, pages, locales and menu');
}

if (isPreview) {
  console.log(JSON.stringify(resolved, null, 2));
}
