import test from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { parse as parseYaml, stringify as stringifyYaml } from 'yaml';

/**
 * Characterization tests for scripts/generators/config.mjs.
 *
 * Every run targets a temporary project root via VUESP_CONFIG_ROOT so the
 * repository's real generated artifacts are never touched. Each test builds
 * its own fixture and removes it afterwards, independent of execution order.
 */

const here = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(here, '../../..');
const generatorPath = path.join(repoRoot, 'scripts/generators/config.mjs');

const GENERATED_FILES = [
  'src/generated/vuespConfig.h',
  'src/generated/moduleLifecycle.h',
  'src/generated/scriptManifest.h',
  'src/generated/scriptEventsText.h',
  'vue/src/generated/vuespConfig.ts',
  'vue/src/generated/modules.ts',
  'vue/src/generated/servicePages.ts',
  'vue/src/generated/dashboardCards.ts',
  'vue/src/generated/pages.json',
  'vue/src/generated/localeSections.json',
  'vue/src/generated/dashboardTypes.json',
  'src/generated/gpioConfig.h',
  'src/generated/protocol.modules.h',
  'platformio.generated.ini',
  'config/project.resolved.json',
  'config/modules.generated.json',
  'vue/json/menu.json',
  'vuesp.config.schema.json',
] as const;

interface ITestConfig {
  version?: number;
  project?: Record<string, unknown>;
  features?: Record<string, boolean>;
  hardware?: Record<string, unknown>;
  logging?: Record<string, unknown>;
  web?: Record<string, unknown>;
}

interface ICreateFixtureOptions {
  extraModules?: Record<string, Record<string, unknown>>;
}

interface IFixture {
  root: string;
  writeConfig: (config: ITestConfig) => void;
}

interface IGeneratorRun {
  status: number | null;
  stdout: string;
  stderr: string;
}

interface ISnapshotEntry {
  sha256: string;
  mtimeNs: string;
  size: number;
}

type TTreeSnapshot = Record<string, ISnapshotEntry>;

interface IResolvedMenuEntry {
  name: string;
  icon: string;
  path: string;
}

interface IResolvedConfig {
  version: number;
  project: {
    name: string;
    board: string;
    buildProfile: string;
    firmwareVersion: string;
    deviceName: string;
    defaultEnv: string;
  };
  features: Record<string, boolean>;
  enabledModules: string[];
  firmware: {
    files: string[];
    srcFilter: string;
  };
  web: {
    pages: Record<string, boolean>;
    menu: IResolvedMenuEntry[];
    servicePages: string[];
    dashboardCards: string[];
    locales: string[];
    disabledPages: string[];
    droppedLocaleSections: string[];
  };
  warnings: string[];
}

const baseProject = (overrides: Record<string, unknown> = {}): Record<string, unknown> => ({
  name: 'fixture.',
  board: 'esp8266',
  buildProfile: 'standard',
  firmwareVersion: '7.1.3',
  deviceName: 'fixture.device',
  ...overrides,
});

const minimalEsp8266Config = (
  overrides: { features?: Record<string, boolean>; project?: Record<string, unknown> } = {},
): ITestConfig => ({
  version: 1,
  project: baseProject(overrides.project),
  features: {
    dashboard: false,
    discovery: false,
    ethernet: false,
    i2c: false,
    modbus: false,
    script: false,
    serial: false,
    storage: false,
    usb: false,
    ...overrides.features,
  },
  logging: { level: 3 },
});

const fullEsp32Config = (): ITestConfig => ({
  version: 1,
  project: baseProject({ name: 'full.', board: 'esp32', deviceName: 'full.device' }),
  features: {
    dashboard: true,
    discovery: true,
    ethernet: false,
    i2c: false,
    modbus: true,
    script: true,
    serial: true,
    storage: true,
    usb: false,
  },
  hardware: {
    pins: [{ id: 'led', gpio: 2, mode: 'pwm', value: 255, button: true }],
    serial: { rx: 16, tx: 17 },
    oneWireBuses: 3,
  },
  logging: { level: 3 },
});

const copyModulesSourceFiles = (root: string): void => {
  const modulesDir = path.join(root, 'config/modules');
  const files = fs
    .readdirSync(modulesDir)
    .filter((file) => file.endsWith('.yaml'))
    .sort();
  for (const file of files) {
    const module = parseYaml(fs.readFileSync(path.join(modulesDir, file), 'utf8')) as {
      firmware?: {
        protocol?: { file?: unknown };
        lifecycle?: { include?: unknown };
      };
    };
    const sources: string[] = [];
    const protocolFile = module?.firmware?.protocol?.file;
    if (typeof protocolFile === 'string' && protocolFile.length > 0) sources.push(protocolFile);
    const include = module?.firmware?.lifecycle?.include;
    const includes = Array.isArray(include) ? include : include === undefined ? [] : [include];
    for (const pathItem of includes) {
      if (typeof pathItem === 'string' && pathItem.length > 0) sources.push(pathItem);
    }
    for (const sourcePath of sources) {
      const destination = path.join(root, sourcePath);
      fs.mkdirSync(path.dirname(destination), { recursive: true });
      fs.copyFileSync(path.join(repoRoot, sourcePath), destination);
    }
  }
};

const walkFiles = (root: string, base = ''): string[] => {
  const entries = fs
    .readdirSync(path.join(root, base), { withFileTypes: true })
    .sort((a, b) => a.name.localeCompare(b.name));
  const files: string[] = [];
  for (const entry of entries) {
    const relative = base ? `${base}/${entry.name}` : entry.name;
    if (entry.isDirectory()) files.push(...walkFiles(root, relative));
    else files.push(relative);
  }
  return files;
};

const snapshotTree = (root: string): TTreeSnapshot => {
  const snapshot: TTreeSnapshot = {};
  for (const relative of walkFiles(root)) {
    const absolute = path.join(root, relative);
    const stat = fs.statSync(absolute, { bigint: true });
    snapshot[relative] = {
      sha256: createHash('sha256').update(fs.readFileSync(absolute)).digest('hex'),
      mtimeNs: stat.mtimeNs.toString(),
      size: Number(stat.size),
    };
  }
  return snapshot;
};

const snapshotContents = (root: string): Record<string, string> => {
  const contents: Record<string, string> = {};
  for (const [relative, entry] of Object.entries(snapshotTree(root))) {
    contents[relative] = entry.sha256;
  }
  return contents;
};

const withFixture = (options: ICreateFixtureOptions, fn: (fixture: IFixture) => void): void => {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vuesp-config-gen-'));
  try {
    fs.cpSync(path.join(repoRoot, 'config/modules'), path.join(root, 'config/modules'), { recursive: true });
    fs.cpSync(path.join(repoRoot, 'vue/json/locales'), path.join(root, 'vue/json/locales'), { recursive: true });
    copyModulesSourceFiles(root);
    for (const [id, module] of Object.entries(options.extraModules ?? {})) {
      fs.writeFileSync(path.join(root, 'config/modules', `${id}.yaml`), stringifyYaml(module));
    }
    fn({
      root,
      writeConfig(config: ITestConfig) {
        fs.writeFileSync(path.join(root, 'vuesp.config.yaml'), stringifyYaml(config));
      },
    });
  } finally {
    fs.rmSync(root, { recursive: true, force: true });
  }
};

const runGenerator = (root: string, args: readonly string[] = []): IGeneratorRun => {
  const result = spawnSync(process.execPath, [generatorPath, ...args], {
    cwd: repoRoot,
    env: { ...process.env, VUESP_CONFIG_ROOT: root },
    encoding: 'utf8',
  });
  return { status: result.status, stdout: result.stdout ?? '', stderr: result.stderr ?? '' };
};

const readGenerated = (root: string, relative: string): string =>
  fs.readFileSync(path.join(root, relative), 'utf8');

const readResolved = (root: string): IResolvedConfig =>
  JSON.parse(readGenerated(root, 'config/project.resolved.json')) as IResolvedConfig;

const functionBody = (header: string, name: string): string => {
  const start = header.indexOf(`static inline void ${name}(`);
  assert.notEqual(start, -1, `moduleLifecycle.h declares ${name}`);
  const open = header.indexOf('{', start);
  const close = header.indexOf('\n}', open);
  assert.notEqual(open, -1);
  assert.notEqual(close, -1);
  return header.slice(open + 1, close);
};

const functionCalls = (body: string): string[] =>
  [...body.matchAll(/\b([A-Za-z_][A-Za-z0-9_]*)\(/g)].map((match) => match[1]);

test('config generator --preview outputs resolved JSON without touching files', () => {
  withFixture({}, (fixture) => {
    fixture.writeConfig(minimalEsp8266Config());
    const before = snapshotTree(fixture.root);

    const preview = runGenerator(fixture.root, ['--preview']);
    assert.equal(preview.status, 0, preview.stderr);
    assert.equal(preview.stderr, '');
    const resolved = JSON.parse(preview.stdout) as IResolvedConfig;
    assert.equal(resolved.project.board, 'esp8266');
    assert.equal(resolved.project.firmwareVersion, '7.1.3');
    assert.equal(resolved.project.defaultEnv, 'esp8266');
    assert.deepEqual(resolved.enabledModules, []);
    assert.equal(resolved.features.script, false);
    assert.deepEqual(snapshotTree(fixture.root), before);

    assert.equal(runGenerator(fixture.root).status, 0);
    fixture.writeConfig(minimalEsp8266Config({ project: { name: 'changed.' } }));
    const stale = snapshotTree(fixture.root);

    const stalePreview = runGenerator(fixture.root, ['--preview']);
    assert.equal(stalePreview.status, 0, stalePreview.stderr);
    const changed = JSON.parse(stalePreview.stdout) as IResolvedConfig;
    assert.equal(changed.project.name, 'changed.');
    assert.deepEqual(snapshotTree(fixture.root), stale);
    assert.match(readGenerated(fixture.root, 'config/project.resolved.json'), /"name": "fixture\."/);
  });
});

test('config generator --check detects stale files and accepts fresh ones', () => {
  withFixture({}, (fixture) => {
    fixture.writeConfig(minimalEsp8266Config());

    const stale = runGenerator(fixture.root, ['--check']);
    assert.equal(stale.status, 1);
    assert.match(stale.stderr, /\[config\] generated files are stale:/);
    for (const file of GENERATED_FILES) {
      assert.ok(stale.stderr.includes(file), `stale list mentions ${file}`);
    }
    assert.match(stale.stderr, /run: cd vue && npm run config/);
    assert.equal(stale.stdout, '');

    const stalePreview = runGenerator(fixture.root, ['--check', '--preview']);
    assert.equal(stalePreview.status, 1);
    assert.match(stalePreview.stderr, /generated files are stale/);
    assert.equal(stalePreview.stdout, '');

    const generated = runGenerator(fixture.root);
    assert.equal(generated.status, 0, generated.stderr);
    const fresh = snapshotTree(fixture.root);

    const upToDate = runGenerator(fixture.root, ['--check']);
    assert.equal(upToDate.status, 0, upToDate.stderr);
    assert.match(upToDate.stdout, /\[config\] up to date/);
    assert.deepEqual(snapshotTree(fixture.root), fresh);

    const upToDatePreview = runGenerator(fixture.root, ['--check', '--preview']);
    assert.equal(upToDatePreview.status, 0, upToDatePreview.stderr);
    assert.match(upToDatePreview.stdout, /^\[config\] up to date\n\{/);
    const previewResolved = JSON.parse(upToDatePreview.stdout.slice(upToDatePreview.stdout.indexOf('{'))) as IResolvedConfig;
    assert.equal(previewResolved.project.board, 'esp8266');
    assert.deepEqual(snapshotTree(fixture.root), fresh);

    const modulesFile = path.join(fixture.root, 'vue/src/generated/modules.ts');
    fs.appendFileSync(modulesFile, '// stale marker\n');
    const staleSnapshot = snapshotTree(fixture.root);

    const staleCheckPreview = runGenerator(fixture.root, ['--check', '--preview']);
    assert.equal(staleCheckPreview.status, 1);
    assert.match(staleCheckPreview.stderr, /generated files are stale/);
    assert.ok(staleCheckPreview.stderr.includes('vue/src/generated/modules.ts'));
    assert.equal(staleCheckPreview.stdout, '');
    assert.deepEqual(snapshotTree(fixture.root), staleSnapshot);
    assert.ok(fs.readFileSync(modulesFile, 'utf8').endsWith('// stale marker\n'));
  });
});

test('config generator rejects invalid or missing project.firmwareVersion without writing files', () => {
  withFixture({}, (fixture) => {
    const cases: Array<{ name: string; config: ITestConfig; expected: RegExp }> = [
      {
        name: 'invalid format',
        config: minimalEsp8266Config({ project: { firmwareVersion: '7.1' } }),
        expected: /project\.firmwareVersion: expected "major\.minor\.patch".*got "7\.1"/,
      },
      {
        name: 'missing value',
        config: {
          ...minimalEsp8266Config(),
          project: {
            name: 'fixture.',
            board: 'esp8266',
            buildProfile: 'standard',
            deviceName: 'fixture.device',
          },
        },
        expected: /project\.firmwareVersion: expected "major\.minor\.patch".*got missing value/,
      },
    ];

    for (const testCase of cases) {
      fixture.writeConfig(testCase.config);
      const before = snapshotTree(fixture.root);
      for (const args of [[], ['--preview']] as const) {
        const result = runGenerator(fixture.root, args);
        assert.equal(result.status, 1, `${testCase.name} exits with status 1`);
        assert.match(result.stderr, testCase.expected);
        assert.equal(result.stdout, '');
        assert.deepEqual(snapshotTree(fixture.root), before, `${testCase.name} writes no files`);
      }
    }
  });
});

test('config generator is idempotent and writes the expected artifact set', () => {
  withFixture({}, (fixture) => {
    fixture.writeConfig(minimalEsp8266Config());
    const inputFiles = new Set(Object.keys(snapshotContents(fixture.root)));

    const first = runGenerator(fixture.root);
    assert.equal(first.status, 0, first.stderr);
    assert.match(first.stdout, /\[config\] generated/);
    assert.equal(first.stderr, '');
    const afterFirst = snapshotContents(fixture.root);
    const created = Object.keys(afterFirst)
      .filter((relative) => !inputFiles.has(relative))
      .sort();
    assert.deepEqual(created, [...GENERATED_FILES].sort());

    const platformio = readGenerated(fixture.root, 'platformio.generated.ini');
    assert.ok(platformio.includes("firmware_version = '{7, 1, 3}'"));
    assert.ok(!platformio.includes('{5, 0, 13}'));

    const header = readGenerated(fixture.root, 'src/generated/vuespConfig.h');
    assert.match(header, /#define VUESP_FIRMWARE_MAJOR 7/);
    assert.match(header, /#define VUESP_FIRMWARE_MINOR 1/);
    assert.match(header, /#define VUESP_FIRMWARE_PATCH 3/);
    assert.ok(header.includes('#define DEF_DEVICE_FIRMWARE {7, 1, 3}'));
    assert.equal(readResolved(fixture.root).project.firmwareVersion, '7.1.3');

    const second = runGenerator(fixture.root);
    assert.equal(second.status, 0, second.stderr);
    assert.deepEqual(snapshotContents(fixture.root), afterFirst);
  });
});

test('minimal ESP8266 config disables optional modules', () => {
  withFixture({}, (fixture) => {
    fixture.writeConfig(minimalEsp8266Config());
    const result = runGenerator(fixture.root);
    assert.equal(result.status, 0, result.stderr);
    assert.equal(result.stderr, '');

    const resolved = readResolved(fixture.root);
    assert.equal(resolved.project.board, 'esp8266');
    assert.equal(resolved.project.defaultEnv, 'esp8266');
    assert.deepEqual(resolved.enabledModules, []);
    assert.deepEqual(resolved.features, {
      dashboard: false,
      discovery: false,
      ethernet: false,
      i2c: false,
      modbus: false,
      script: false,
      serial: false,
      storage: false,
      usb: false,
    });
    assert.deepEqual(resolved.firmware.files, []);
    assert.equal(
      resolved.firmware.srcFilter,
      '+<*> -<tests/*> -<discovery/*> -<i2c/*> -<modbus/*> -<runner/*> -<serial/*> -<storage/*> -<usb/*>',
    );
    assert.deepEqual(resolved.web.servicePages, ['settings', 'storage', 'gpio']);
    assert.deepEqual(
      resolved.web.menu.map((item) => item.path),
      ['/', '/device/settings/', '/device/storage/', '/device/gpio/'],
    );
    assert.deepEqual(resolved.web.disabledPages, ['src/pages/dashboard/**', 'src/pages/script/**']);
    assert.deepEqual(resolved.web.droppedLocaleSections, [
      'eth',
      'i2c',
      'modbus',
      'script',
      'scriptStudio',
      'serial',
      'sd',
      'usb',
    ]);
    assert.deepEqual(resolved.warnings, []);

    const header = readGenerated(fixture.root, 'src/generated/vuespConfig.h');
    assert.ok(header.includes('#define VUESP_BOARD 1'));
    assert.ok(header.includes('#define VUESP_SCRIPT 0'));
    assert.ok(header.includes('#define VUESP_DISCOVERY 0'));
    assert.ok(header.includes('#define VUESP_MODBUS 0'));
    assert.ok(header.includes('#define VUESP_STORAGE 0'));
    assert.ok(!readGenerated(fixture.root, 'src/generated/protocol.modules.h').includes('#include'));
    assert.match(readGenerated(fixture.root, 'platformio.generated.ini'), /default_envs = esp8266/);
    assert.match(readGenerated(fixture.root, 'vue/src/generated/modules.ts'), /export const ENABLED_MODULES = \[\]/);
    assert.match(readGenerated(fixture.root, 'vue/src/generated/vuespConfig.ts'), /"script": false/);
    assert.match(readGenerated(fixture.root, 'vue/src/generated/pages.json'), /src\/pages\/script\/\*\*/);
    assert.match(readGenerated(fixture.root, 'vue/src/generated/localeSections.json'), /"scriptStudio"/);
    assert.match(readGenerated(fixture.root, 'src/generated/gpioConfig.h'), /kPinOverrideCount = 0/);
  });
});

test('ESP32 config with script, modbus, discovery and serial generates module artifacts', () => {
  withFixture({}, (fixture) => {
    fixture.writeConfig(fullEsp32Config());
    const result = runGenerator(fixture.root);
    assert.equal(result.status, 0, result.stderr);
    assert.equal(result.stderr, '');

    const resolved = readResolved(fixture.root);
    assert.equal(resolved.project.board, 'esp32');
    assert.equal(resolved.project.defaultEnv, 'esp32');
    assert.equal(resolved.project.firmwareVersion, '7.1.3');
    assert.deepEqual(resolved.enabledModules, ['dashboard', 'discovery', 'modbus', 'script', 'serial', 'storage']);
    assert.equal(resolved.features.modbus, true);
    assert.equal(resolved.features.script, true);
    assert.equal(resolved.features.discovery, true);
    assert.equal(resolved.features.serial, true);
    assert.equal(resolved.features.ethernet, false);
    assert.equal(resolved.features.i2c, false);
    assert.equal(resolved.features.usb, false);
    assert.deepEqual(resolved.firmware.files, [
      'src/discovery',
      'src/modbus',
      'src/runner',
      'src/serial',
      'src/storage',
    ]);
    assert.equal(resolved.firmware.srcFilter, '+<*> -<tests/*> -<i2c/*> -<usb/*>');
    assert.deepEqual(resolved.web.servicePages, ['settings', 'storage', 'gpio', 'modbus', 'serial']);
    assert.deepEqual(resolved.web.disabledPages, []);
    assert.deepEqual(resolved.web.droppedLocaleSections, ['eth', 'i2c', 'usb']);
    assert.deepEqual(resolved.warnings, []);

    const menuPaths = resolved.web.menu.map((item) => item.path);
    assert.ok(menuPaths.includes('/dashboard/'));
    assert.ok(menuPaths.includes('/script/'));
    assert.ok(menuPaths.includes('/device/serial/'));
    assert.ok(!menuPaths.includes('/device/i2c/'));
    assert.ok(!menuPaths.includes('/device/usb/'));

    const protocolModules = readGenerated(fixture.root, 'src/generated/protocol.modules.h');
    for (const include of [
      '../discovery/protocol/structs.h',
      '../modbus/protocol.h',
      '../runner/protocol.h',
      '../serial/protocol.h',
    ]) {
      assert.ok(protocolModules.includes(`#include "${include}"`), `protocol.modules.h includes ${include}`);
    }
    assert.ok(!protocolModules.includes('i2c/protocol.h'));
    assert.ok(!protocolModules.includes('usb/'));

    const manifest = readGenerated(fixture.root, 'src/generated/scriptManifest.h');
    for (const eventName of ['modbus_read', 'modbus_write', 'modbus_error']) {
      assert.ok(manifest.includes(`"${eventName}"`), `scriptManifest.h contains event ${eventName}`);
    }
    for (const functionName of ['mbRead', 'mbWrite', 'mbWritable', 'mbQuality']) {
      assert.ok(manifest.includes(`"${functionName}"`), `scriptManifest.h contains function ${functionName}`);
    }

    const servicePages = readGenerated(fixture.root, 'vue/src/generated/servicePages.ts');
    assert.match(servicePages, /ServiceModbus/);
    assert.match(servicePages, /ServiceSerial/);

    const modulesTs = readGenerated(fixture.root, 'vue/src/generated/modules.ts');
    for (const moduleId of ['dashboard', 'discovery', 'modbus', 'script', 'serial', 'storage']) {
      assert.ok(modulesTs.includes(`"${moduleId}"`), `modules.ts lists ${moduleId}`);
    }

    const header = readGenerated(fixture.root, 'src/generated/vuespConfig.h');
    assert.ok(header.includes('#define VUESP_BOARD 2'));
    assert.ok(header.includes('#define VUESP_MODBUS 1'));
    assert.ok(header.includes('#define VUESP_SERIAL 1'));
    assert.ok(header.includes('#define SERIAL_RX_PIN 16'));
    assert.ok(header.includes('#define SERIAL_TX_PIN 17'));

    const gpioConfig = readGenerated(fixture.root, 'src/generated/gpioConfig.h');
    assert.ok(gpioConfig.includes('#define MAX_ONEWIRE_BUSES 3'));
    assert.ok(
      gpioConfig.includes('{2, PORT_PWM, GPIO_INTERRUPT_OFF, GPIO_DISABLED_OFF, GPIO_EVENT_ON, 1, 255}'),
    );
    assert.match(readGenerated(fixture.root, 'platformio.generated.ini'), /default_envs = esp32/);
  });
});

test('disabled ScriptRunner removes script pages, menus and firmware module', () => {
  withFixture({}, (fixture) => {
    fixture.writeConfig({
      version: 1,
      project: baseProject({ board: 'esp32' }),
      features: {
        dashboard: true,
        discovery: true,
        ethernet: false,
        i2c: false,
        modbus: false,
        script: false,
        serial: false,
        storage: true,
        usb: false,
      },
      logging: { level: 3 },
    });
    const result = runGenerator(fixture.root);
    assert.equal(result.status, 0, result.stderr);
    assert.equal(result.stderr, '');

    const resolved = readResolved(fixture.root);
    assert.equal(resolved.features.script, false);
    assert.ok(!resolved.enabledModules.includes('script'));
    assert.ok(!resolved.firmware.files.includes('src/runner'));
    assert.ok(resolved.firmware.srcFilter.includes('-<runner/*>'));
    assert.ok(!resolved.web.menu.some((item) => item.path === '/script/'));
    assert.ok(resolved.web.disabledPages.includes('src/pages/script/**'));
    assert.ok(resolved.web.droppedLocaleSections.includes('script'));
    assert.ok(resolved.web.droppedLocaleSections.includes('scriptStudio'));

    const header = readGenerated(fixture.root, 'src/generated/vuespConfig.h');
    assert.ok(header.includes('#define VUESP_SCRIPT 0'));
    const modulesTs = readGenerated(fixture.root, 'vue/src/generated/modules.ts');
    assert.ok(!modulesTs.includes('"script"'));
    assert.ok(modulesTs.includes('"discovery"'));
    assert.ok(!readGenerated(fixture.root, 'src/generated/protocol.modules.h').includes('runner/protocol.h'));
    assert.ok(readGenerated(fixture.root, 'vue/src/generated/pages.json').includes('src/pages/script/**'));
    const localeSections = JSON.parse(
      readGenerated(fixture.root, 'vue/src/generated/localeSections.json'),
    ) as { drop: string[] };
    assert.ok(localeSections.drop.includes('script'));
    assert.ok(localeSections.drop.includes('scriptStudio'));
    assert.ok(readGenerated(fixture.root, 'vue/src/generated/vuespConfig.ts').includes('"script": false'));
  });
});

test('module lifecycle omits disabled modules and keeps enabled call order', () => {
  withFixture({}, (fixture) => {
    fixture.writeConfig(minimalEsp8266Config());
    assert.equal(runGenerator(fixture.root).status, 0);
    const emptyLifecycle = readGenerated(fixture.root, 'src/generated/moduleLifecycle.h');
    for (const name of [
      'moduleFirstSetupBeforeDevice',
      'moduleFirstSetup',
      'moduleSetupBeforeDevice',
      'moduleSetup',
      'moduleSetupAfterServer',
      'moduleLoopBeforeServer',
      'moduleLoop',
      'moduleLoopAfterWifi',
      'moduleTimeEvent',
    ]) {
      assert.deepEqual(functionCalls(functionBody(emptyLifecycle, name)), [], `${name} has no calls`);
    }
    assert.ok(!emptyLifecycle.includes('../storage/'));
    assert.ok(!emptyLifecycle.includes('../runner/'));

    fixture.writeConfig(fullEsp32Config());
    const result = runGenerator(fixture.root);
    assert.equal(result.status, 0, result.stderr);
    const lifecycle = readGenerated(fixture.root, 'src/generated/moduleLifecycle.h');
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleFirstSetup')), ['setupFirstModbus']);
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleSetup')), [
      'setupStorage',
      'setupModbus',
      'setupSerial',
    ]);
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleSetupAfterServer')), [
      'setupDiscovery',
      'setupScript',
    ]);
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleLoopBeforeServer')), ['loopDiscovery']);
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleLoop')), ['loopModbus', 'loopSerial']);
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleLoopAfterWifi')), ['loopScript']);
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleTimeEvent')), ['emitScriptTimeEvent']);
    assert.ok(lifecycle.includes('#if VUESP_MODBUS\n#include "../modbus/modbus.h"\n#endif'));
    assert.ok(lifecycle.includes('#if VUESP_SCRIPT\n#include "../runner/runner.h"\n#endif'));
    assert.ok(!lifecycle.includes('../i2c/'));
    assert.ok(!lifecycle.includes('../usb/'));
  });
});

test('module lifecycle splits i2c setup across lifecycle stages', () => {
  withFixture({}, (fixture) => {
    const config = fullEsp32Config();
    config.features = { ...(config.features ?? {}), i2c: true };
    fixture.writeConfig(config);
    const result = runGenerator(fixture.root);
    assert.equal(result.status, 0, result.stderr);
    const lifecycle = readGenerated(fixture.root, 'src/generated/moduleLifecycle.h');
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleSetupBeforeDevice')), ['setupI2cModule']);
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleSetup')), [
      'setupStorage',
      'setupModbus',
      'setupI2cScriptModule',
      'setupSerial',
    ]);
    assert.deepEqual(functionCalls(functionBody(lifecycle, 'moduleLoop')), [
      'loopModbus',
      'loopI2c',
      'loopSerial',
    ]);
    assert.ok(lifecycle.includes('#if VUESP_I2C\n#include "../i2c/i2c_service.h"\n#endif'));
  });
});

test('config generator validates module lifecycle descriptors', () => {
  withFixture(
    {
      extraModules: {
        badCall: {
          id: 'badCall',
          version: 1,
          label: { ru: 'Bad call', en: 'Bad call' },
          category: 'test',
          default: false,
          firmware: { lifecycle: { order: 1, setup: 'bad-name' } },
        },
        badStage: {
          id: 'badStage',
          version: 1,
          label: { ru: 'Bad stage', en: 'Bad stage' },
          category: 'test',
          default: false,
          firmware: { lifecycle: { order: 2, loop: { call: 'foo', stage: 'setup' } } },
        },
        badOrder: {
          id: 'badOrder',
          version: 1,
          label: { ru: 'Bad order', en: 'Bad order' },
          category: 'test',
          default: false,
          firmware: { lifecycle: { order: 'first', setup: 'foo' } },
        },
        dup1: {
          id: 'dup1',
          version: 1,
          label: { ru: 'Dup 1', en: 'Dup 1' },
          category: 'test',
          default: false,
          firmware: { lifecycle: { order: 5, setup: 'foo' } },
        },
        dup2: {
          id: 'dup2',
          version: 1,
          label: { ru: 'Dup 2', en: 'Dup 2' },
          category: 'test',
          default: false,
          firmware: { lifecycle: { order: 5, setup: 'bar' } },
        },
        missingInclude: {
          id: 'missingInclude',
          version: 1,
          label: { ru: 'Missing include', en: 'Missing include' },
          category: 'test',
          default: false,
          firmware: {
            lifecycle: { order: 8, include: 'src/missing/header.h', setup: 'foo' },
          },
        },
      },
    },
    (fixture) => {
      fixture.writeConfig(minimalEsp8266Config());
      const before = snapshotTree(fixture.root);
      const result = runGenerator(fixture.root);
      assert.equal(result.status, 1);
      assert.match(result.stderr, /firmware\.lifecycle\.setup: call must be a valid C\+\+ identifier/);
      assert.match(result.stderr, /firmware\.lifecycle\.loop: stage must be one of/);
      assert.match(result.stderr, /firmware\.lifecycle\.order: expected non-negative integer/);
      assert.match(
        result.stderr,
        /config\/modules\/dup2\.yaml: firmware\.lifecycle\.order 5 duplicates "dup1" in setup stage "setup"/,
      );
      assert.match(result.stderr, /firmware\.lifecycle\.include "src\/missing\/header\.h" does not exist/);
      assert.equal(result.stdout, '');
      assert.deepEqual(snapshotTree(fixture.root), before);
    },
  );
});

test('config generator reports module requirement, conflict and board errors', () => {
  withFixture(
    {
      extraModules: {
        alpha: {
          id: 'alpha',
          version: 1,
          label: { ru: 'Alpha', en: 'Alpha' },
          category: 'test',
          default: false,
          requires: { features: ['beta'] },
        },
        beta: {
          id: 'beta',
          version: 1,
          label: { ru: 'Beta', en: 'Beta' },
          category: 'test',
          default: false,
        },
        gamma: {
          id: 'gamma',
          version: 1,
          label: { ru: 'Gamma', en: 'Gamma' },
          category: 'test',
          default: false,
          conflicts: { features: ['delta'] },
        },
        delta: {
          id: 'delta',
          version: 1,
          label: { ru: 'Delta', en: 'Delta' },
          category: 'test',
          default: false,
        },
      },
    },
    (fixture) => {
      const cases: Array<{ name: string; config: ITestConfig; expected: RegExp }> = [
        {
          name: 'board requirement',
          config: minimalEsp8266Config({ features: { modbus: true } }),
          expected: /features\.modbus: not supported on board "esp8266"/,
        },
        {
          name: 'requires feature',
          config: minimalEsp8266Config({ features: { alpha: true } }),
          expected: /features\.alpha: requires features\.beta/,
        },
        {
          name: 'conflicts feature',
          config: minimalEsp8266Config({ features: { gamma: true, delta: true } }),
          expected: /features\.gamma: conflicts with features\.delta/,
        },
      ];

      for (const testCase of cases) {
        fixture.writeConfig(testCase.config);
        const before = snapshotTree(fixture.root);
        const result = runGenerator(fixture.root);
        assert.equal(result.status, 1, `${testCase.name} exits with status 1`);
        assert.match(result.stderr, /\[config\] error:/);
        assert.match(result.stderr, testCase.expected);
        assert.equal(result.stdout, '');
        assert.deepEqual(snapshotTree(fixture.root), before, `${testCase.name} writes no files`);
      }
    },
  );
});

test('fixture runs do not modify repository config or generated artifacts', () => {
  const capturedFiles = ['vuesp.config.yaml', ...GENERATED_FILES];
  const capture = (): Record<string, string> => {
    const result: Record<string, string> = {};
    for (const relative of capturedFiles) {
      const absolute = path.join(repoRoot, relative);
      const stat = fs.statSync(absolute, { bigint: true });
      const hash = createHash('sha256').update(fs.readFileSync(absolute)).digest('hex');
      result[relative] = `${stat.mtimeNs}:${hash}`;
    }
    return result;
  };

  const before = capture();
  withFixture({}, (fixture) => {
    fixture.writeConfig(minimalEsp8266Config());
    assert.equal(runGenerator(fixture.root, ['--preview']).status, 0);
    assert.equal(runGenerator(fixture.root).status, 0);
  });
  assert.deepEqual(capture(), before);
});
