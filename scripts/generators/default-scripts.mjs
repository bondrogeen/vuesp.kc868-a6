#!/usr/bin/env node
// Compiles scripts/defaults/*.js into VSF3 script files shipped in the
// littlefs image under /scripts/<name>.bc, plus a sha256 manifest used by
// --check. Nothing is embedded in the firmware anymore.
// Run: node scripts/generators/default-scripts.mjs [--check]
import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { createRequire } from 'node:module';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { DEFAULT_MANIFEST } from '../../vue/src/lib/script/profile.ts';
import { encodeScriptFile, SCRIPT_FILE_VERSION } from '../../vue/src/lib/script/scriptFile.ts';

const requireFromVue = createRequire(new URL('../../vue/package.json', import.meta.url));
const { compile } = await import(requireFromVue.resolve('vuesp-components/script/core'));

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const defaultsDir = path.join(root, 'scripts/defaults');
const requireFromWeb = createRequire(new URL('../../vue/package.json', import.meta.url));
let YAML;
try {
  YAML = requireFromWeb('yaml');
} catch {
  console.error('[default-scripts] missing "yaml" dependency; run: cd vue && npm install');
  process.exit(1);
}
const manifestPath = path.join(root, 'scripts/defaults/files.generated.json');
const outputDir = path.join(root, 'data/scripts');
const check = process.argv.includes('--check');

const MAX_ENTRIES = DEFAULT_MANIFEST.maxScripts;
const MAX_CODE = DEFAULT_MANIFEST.maxCodeBytes;

const fail = (message) => {
  console.error(`[default-scripts] ${message}`);
  process.exit(1);
};

const readJson = (file) => {
  try {
    return JSON.parse(readFileSync(file, 'utf8'));
  } catch {
    return undefined;
  }
};

const resolved = readJson(path.join(root, 'config/project.resolved.json')) ?? {};
const enabledModules = Array.isArray(resolved.enabledModules) ? resolved.enabledModules : [];

const constants = [];
const constantNames = new Set();
const addConstants = (data) => {
  if (!data || typeof data !== 'object' || !data.items || typeof data.items !== 'object') return;
  for (const [name, item] of Object.entries(data.items)) {
    if (!item || typeof item !== 'object') continue;
    if (constantNames.has(name)) fail(`duplicate script constant: ${name}`);
    constantNames.add(name);
    const value = item.value;
    const type =
      typeof value === 'boolean'
        ? 'bool'
        : typeof value === 'string'
          ? 'string'
          : Number.isInteger(value)
            ? 'int'
            : 'float';
    constants.push({ name, type, value, result: item.result });
  }
};

addConstants(readJson(path.join(root, 'vue/json/constants.json')));
for (const id of enabledModules) {
  addConstants(readJson(path.join(root, 'config/modules', id, 'constants.json')));
}

const manifest = { ...DEFAULT_MANIFEST, constants };

const sources = [];
for (const file of readdirSync(defaultsDir).filter((name) => name.endsWith('.js')).sort()) {
  sources.push({
    file,
    name: path.basename(file, '.js'),
    source: readFileSync(path.join(defaultsDir, file), 'utf8'),
  });
}

for (const id of enabledModules) {
  const dir = path.join(root, 'config/modules', id, 'examples');
  const manifestYaml = path.join(dir, 'manifest.yaml');
  if (!existsSync(manifestYaml)) continue;
  let parsed;
  try {
    parsed = YAML.parse(readFileSync(manifestYaml, 'utf8')) ?? {};
  } catch (error) {
    fail(`config/modules/${id}/examples/manifest.yaml: ${error.message}`);
    continue;
  }
  const entries = Array.isArray(parsed.examples) ? parsed.examples : [];
  for (const entry of entries) {
    if (!entry || typeof entry !== 'object') {
      fail(`config/modules/${id}/examples/manifest.yaml: expected object`);
      continue;
    }
    if (entry.default === false) continue;
    const file = typeof entry.file === 'string' ? entry.file : '';
    if (!file.endsWith('.js') || file.includes('..')) {
      fail(`config/modules/${id}/examples/manifest.yaml: invalid file "${file}"`);
      continue;
    }
    const sourcePath = path.join(dir, file);
    if (!existsSync(sourcePath)) {
      fail(`config/modules/${id}/examples/${file}: file not found`);
      continue;
    }
    sources.push({
      file: `config/modules/${id}/examples/${file}`,
      name: typeof entry.name === 'string' && entry.name ? entry.name : path.basename(file, '.js'),
      source: readFileSync(sourcePath, 'utf8'),
    });
  }
}

if (sources.length > MAX_ENTRIES) {
  fail(`too many scripts: ${sources.length}, max ${MAX_ENTRIES}`);
}

const seenNames = new Set();
const scripts = sources.map((entry) => {
  if (!/^[a-z_][a-z0-9_-]{0,14}$/.test(entry.name)) {
    fail(`${entry.file}: name must be 1–15 chars: a-z, 0-9, _ or -`);
  }
  if (seenNames.has(entry.name)) fail(`duplicate script name: ${entry.name}`);
  seenNames.add(entry.name);

  const result = compile(entry.source, { manifest });
  if (!result.ok || !result.bytecode) {
    for (const error of result.errors) {
      console.error(`${entry.file}:${error.pos.line}:${error.pos.column} ${error.code}: ${error.message}`);
    }
    process.exit(1);
  }
  if (result.bytecode.length > MAX_CODE) {
    fail(`${entry.file}: ${result.bytecode.length} bytes, max ${MAX_CODE}`);
  }
  return { name: entry.name, code: encodeScriptFile(result.bytecode, entry.source, MAX_CODE) };
});

const content = JSON.stringify(
  {
    version: SCRIPT_FILE_VERSION,
    files: scripts.map(({ name, code }) => ({
      name: name + '.bc',
      sha256: createHash('sha256').update(code).digest('hex'),
    })),
  },
  null,
  2,
) + '\n';

if (check) {
  const current = existsSync(manifestPath) ? readFileSync(manifestPath, 'utf8') : '';
  if (current !== content) {
    fail(`${path.relative(root, manifestPath)} is out of date`);
  }
  console.log(`[default-scripts] ${scripts.length} scripts, manifest up to date`);
} else {
  const nextNames = new Set(scripts.map((script) => `${script.name}.bc`));
  mkdirSync(outputDir, { recursive: true });
  for (const file of readdirSync(outputDir)) {
    if (!file.endsWith('.bc')) continue;
    if (!nextNames.has(file)) {
      fail(`data/scripts/${file}: unexpected .bc file, refusing to remove a possible user script`);
    }
  }
  for (const script of scripts) {
    writeFileSync(path.join(outputDir, `${script.name}.bc`), script.code);
  }
  writeFileSync(manifestPath, content);
  console.log(`[default-scripts] ${scripts.length} scripts -> ${path.relative(root, outputDir)}`);
}
