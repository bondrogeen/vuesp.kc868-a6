#!/usr/bin/env node
// Prints a Markdown resource report for PlatformIO build environments:
// firmware flash size, static RAM estimate from the ELF sections, LittleFS
// image size and estimated gzipped web asset size.
//
// Usage:
//   node scripts/report-resources.mjs
//   node scripts/report-resources.mjs --env esp32
//   node scripts/report-resources.mjs --env esp32,esp8266
import { execFileSync } from 'node:child_process';
import { existsSync, readdirSync, readFileSync, statSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { gzipSync } from 'node:zlib';

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const KIB = 1024;
const SECTION_LINE_RE = /^\s*\[\s*\d+\]\s+(.*)$/;

// Parses `readelf -SW` output (with LC_ALL=C). A named section line has
// `name type address offset size es flags lk inf al`; when flags are empty the
// flags token is omitted, so a line has 9 tokens instead of 10.
export const parseReadelfSections = (output) => {
  const sections = [];
  for (const line of String(output).split(/\r?\n/)) {
    const match = SECTION_LINE_RE.exec(line);
    if (!match) continue;
    const tokens = match[1].trim().split(/\s+/);
    if (tokens.length !== 9 && tokens.length !== 10) continue;
    const [name, type, , , size] = tokens;
    if (!name || !type || size === undefined) continue;
    const sizeBytes = Number.parseInt(size, 16);
    if (!Number.isFinite(sizeBytes)) continue;
    const flags = tokens.length === 10 ? tokens[6] : '';
    sections.push({ name, type, flags, sizeBytes });
  }
  return sections;
};

export const sumAllocWriteSections = (sections) =>
  sections
    .filter(({ flags }) => flags.includes('A') && flags.includes('W'))
    .reduce((total, section) => total + section.sizeBytes, 0);

// `assets` is a list of { name, data } entries. Existing `.gz` files are
// counted as-is; everything else is compressed in memory.
export const estimateWebGzipBytes = (assets) =>
  assets.reduce(
    (total, { name, data }) =>
      total + (name.endsWith('.gz') ? data.length : gzipSync(data).length),
    0,
  );

export const formatSize = (bytes) => {
  if (bytes == null) return 'n/a';
  return `${bytes} B (${(bytes / KIB).toFixed(1)} KiB)`;
};

export const renderMarkdownReport = (rows) => {
  const lines = [
    '| Platform / Environment | Flash | RAM (static) | LittleFS | Web gzip |',
    '| --- | --- | --- | --- | --- |',
  ];
  for (const row of rows) {
    lines.push(
      `| ${row.env} | ${formatSize(row.flashBytes)} | ${formatSize(row.ramBytes)} | ` +
        `${formatSize(row.littlefsBytes)} | ${formatSize(row.webGzipBytes)} |`,
    );
  }
  return lines.join('\n');
};

const fileSize = (path) => {
  if (!existsSync(path)) return null;
  const stats = statSync(path);
  return stats.isFile() ? stats.size : null;
};

const readRamBytes = (elfPath) => {
  if (!existsSync(elfPath)) return null;
  try {
    const output = execFileSync('readelf', ['-SW', elfPath], {
      encoding: 'utf8',
      env: { ...process.env, LC_ALL: 'C' },
    });
    const sections = parseReadelfSections(output);
    if (sections.length === 0) return null;
    return sumAllocWriteSections(sections);
  } catch {
    return null;
  }
};

const collectFiles = (dir) => {
  const files = [];
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const full = join(dir, entry.name);
    if (entry.isDirectory()) files.push(...collectFiles(full));
    else if (entry.isFile()) files.push(full);
  }
  return files;
};

const readWebAssets = (wwwDir) => {
  if (!existsSync(wwwDir)) return null;
  return collectFiles(wwwDir)
    .sort()
    .map((file) => ({ name: file, data: readFileSync(file) }));
};

const listBuildEnvs = (buildDir) => {
  if (!existsSync(buildDir)) return [];
  return readdirSync(buildDir, { withFileTypes: true })
    .filter((entry) => entry.isDirectory() && !entry.name.startsWith('.'))
    .map((entry) => entry.name)
    .sort();
};

const parseEnvArgs = (argv) => {
  const envs = [];
  const addValues = (value) => {
    for (const item of String(value).split(',')) {
      const env = item.trim();
      if (env) envs.push(env);
    }
  };
  for (let index = 0; index < argv.length; index += 1) {
    const arg = argv[index];
    if (arg === '--env') {
      const value = argv[index + 1];
      if (!value) throw new Error('--env requires a value');
      addValues(value);
      index += 1;
    } else if (arg.startsWith('--env=')) {
      addValues(arg.slice('--env='.length));
    } else if (arg.startsWith('-')) {
      throw new Error(`Unknown option: ${arg}`);
    } else {
      addValues(arg);
    }
  }
  return [...new Set(envs)];
};

const main = () => {
  const requestedEnvs = parseEnvArgs(process.argv.slice(2));
  const buildDir = join(ROOT, 'build');
  const envs = requestedEnvs.length > 0 ? requestedEnvs : listBuildEnvs(buildDir);

  const webAssets = readWebAssets(join(ROOT, 'data', 'www'));
  const webGzipBytes =
    webAssets === null ? null : estimateWebGzipBytes(webAssets);

  const rows = envs.map((env) => {
    const envDir = join(buildDir, env);
    return {
      env,
      flashBytes: fileSize(join(envDir, 'firmware.bin')),
      ramBytes: readRamBytes(join(envDir, 'firmware.elf')),
      littlefsBytes: fileSize(join(envDir, 'littlefs.bin')),
      webGzipBytes,
    };
  });

  console.log(renderMarkdownReport(rows));
};

const isMain =
  process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url);

if (isMain) {
  main();
}
