// Validation and normalization: raw YAML config + loaded modules -> model.
// Pure function: all filesystem facts come from load.mjs probes.

import { formatPublishedEventLines, sliceEventPages } from '../events-text.mjs';
import {
  BOARDS,
  DASHBOARD_CARDS,
  DASHBOARD_COMPONENTS,
  ETHERNET_CLOCK_MODES,
  ETHERNET_PHY_TYPES,
  EVENT_REQUIRES,
  FUNCTION_REQUIRES,
  FUNCTION_RETURNS,
  PAGES,
  PIN_INTERRUPTS,
  PIN_MODES,
  PROFILES,
  SERVICE_PAGE_COMPONENTS,
  isReservedPin,
} from './constants.mjs';
import { normalizeModuleLifecycle } from './lifecycle.mjs';
import { createValidators, parseVersion } from './validate.mjs';

export const normalizeConfig = ({ config, modules, moduleFiles, localeNames, diagnostics }) => {
  const { fail } = diagnostics;
  const { parseIpv4, integer, boolean, requiredString, optionalString, unique } = createValidators(diagnostics);
  const FEATURES = Object.keys(modules);

  const rawProject = config.project ?? {};
  const version = integer(config.version, 1, 'version', 1, 1);
  const firmwareVersion = parseVersion(rawProject.firmwareVersion);
  if (!firmwareVersion) {
    fail(
      `project.firmwareVersion: expected "major.minor.patch" (e.g. "7.1.3"), got ${
        rawProject.firmwareVersion === undefined ? 'missing value' : JSON.stringify(rawProject.firmwareVersion)
      }`,
    );
  }
  const firmwareParts = firmwareVersion ?? [0, 0, 0];
  const boardName = rawProject.board ?? 'esp8266';
  const board = BOARDS[boardName];
  if (!board) {
    fail(`project.board: unknown board "${boardName}", expected ${Object.keys(BOARDS).join(', ')}`);
  }
  const profileName = rawProject.buildProfile ?? 'standard';
  const profile = PROFILES[profileName];
  if (!profile) {
    fail(`project.buildProfile: unknown profile "${profileName}", expected ${Object.keys(PROFILES).join(', ')}`);
  }

  const project = {
    name: optionalString(rawProject.name, 'vuesp.', 'project.name'),
    board: board ? boardName : 'esp8266',
    boardId: board ? board.id : 1,
    buildProfile: profile ? profileName : 'standard',
    firmwareVersion: firmwareParts.join('.'),
    firmwareMajor: firmwareParts[0],
    firmwareMinor: firmwareParts[1],
    firmwarePatch: firmwareParts[2],
    deviceName: optionalString(rawProject.deviceName, 'vuesp.device', 'project.deviceName'),
  };

  const rawFeatures = config.features ?? {};
  const features = {};
  for (const key of Object.keys(rawFeatures)) {
    if (!modules[key]) fail(`features.${key}: unknown feature`);
  }
  for (const id of FEATURES) {
    const module = modules[id];
    features[id] = boolean(rawFeatures[id], module.default === true, `features.${id}`);
  }

  for (const id of FEATURES) {
    const module = modules[id];
    if (!features[id]) {
      if (module.removable === false) fail(`features.${id}: module is not removable`);
      continue;
    }
    for (const required of module.requires?.features ?? []) {
      if (!modules[required]) fail(`config/modules/${id}.yaml: unknown required feature "${required}"`);
      else if (!features[required]) fail(`features.${id}: requires features.${required}`);
    }
    for (const conflict of module.conflicts?.features ?? []) {
      if (!modules[conflict]) fail(`config/modules/${id}.yaml: unknown conflict "${conflict}"`);
      else if (features[conflict]) fail(`features.${id}: conflicts with features.${conflict}`);
    }
    const boards = module.requires?.board;
    if (Array.isArray(boards) && !boards.includes(project.board)) {
      fail(`features.${id}: not supported on board "${project.board}"`);
    }
  }

  for (const id of FEATURES) {
    if (!features[id]) continue;
    const module = modules[id];
    const script = module.script ?? {};
    const files = moduleFiles[id] ?? {};
    const hasScript = Boolean(
      (Array.isArray(script.events) && script.events.length > 0) ||
        (Array.isArray(script.functions) && script.functions.length > 0) ||
        files.hasConstants ||
        files.hasSuggestions,
    );
    if (hasScript && !files.hasExamples) {
      diagnostics.notice(`module "${id}" exposes script features but has no examples`);
    }
  }

  const rawStorage = config.storage ?? {};
  const storage = {
    fs: boolean(rawStorage.fs, true, 'storage.fs'),
    sd: { enabled: false, bus: 'spi', cs: 0, clk: 0, cmd: 0, d0: 0, frequency: 4000 },
  };
  if (!features.storage && rawStorage.sd?.enabled === true) {
    fail('storage.sd.enabled requires features.storage: true');
  }
  if (features.storage) {
    const rawSd = rawStorage.sd ?? {};
    storage.sd.enabled = boolean(rawSd.enabled, false, 'storage.sd.enabled');
    if (storage.sd.enabled) {
      const bus = optionalString(rawSd.bus, 'spi', 'storage.sd.bus');
      if (!['spi', 'mmc'].includes(bus)) fail('storage.sd.bus: expected "spi" or "mmc"');
      storage.sd.bus = bus;

      if (bus === 'spi') {
        storage.sd.cs = integer(rawSd.cs, 0, 'storage.sd.cs', 0, 48);
        if (isReservedPin(project.board, storage.sd.cs)) {
          fail(`storage.sd.cs: GPIO ${storage.sd.cs} is reserved on ${project.board}`);
        }
      } else {
        if (
          project.board !== 'esp32' &&
          project.board !== 'pico32' &&
          project.board !== 'esp32-c3-devkitm-1' &&
          project.board !== 'esp32-s3'
        ) {
          fail('storage.sd.bus: "mmc" is supported only on ESP32 boards');
        }
        for (const pin of ['clk', 'cmd', 'd0']) {
          if (rawSd[pin] === undefined) fail(`storage.sd.${pin} is required when storage.sd.bus is "mmc"`);
        }
        storage.sd.clk = integer(rawSd.clk, 0, 'storage.sd.clk', 0, 48);
        storage.sd.cmd = integer(rawSd.cmd, 0, 'storage.sd.cmd', 0, 48);
        storage.sd.d0 = integer(rawSd.d0, 0, 'storage.sd.d0', 0, 48);
        storage.sd.frequency = integer(rawSd.frequency, 4000, 'storage.sd.frequency', 400, 40000);
        for (const pin of ['clk', 'cmd', 'd0']) {
          if (isReservedPin(project.board, storage.sd[pin])) {
            fail(`storage.sd.${pin}: GPIO ${storage.sd[pin]} is reserved on ${project.board}`);
          }
        }
      }
    }
  }
  if (features.storage && !storage.fs && !storage.sd.enabled) {
    fail('storage: enable storage.fs or storage.sd.enabled when features.storage is on');
  }

  const rawNetwork = config.network ?? {};
  const rawWifi = rawNetwork.wifi ?? {};
  const rawEthernet = rawNetwork.ethernet ?? {};
  const rawAuth = rawNetwork.auth ?? {};
  const rawDiscovery = rawNetwork.discovery ?? {};
  const network = {
    wifi: {
      dhcp: boolean(rawWifi.dhcp, true, 'network.wifi.dhcp'),
      ip: parseIpv4(rawWifi.ip ?? '192.168.1.12', 'network.wifi.ip'),
      subnet: parseIpv4(rawWifi.subnet ?? '255.255.255.0', 'network.wifi.subnet'),
      gateway: parseIpv4(rawWifi.gateway ?? '192.168.1.1', 'network.wifi.gateway'),
      dns: parseIpv4(rawWifi.dns ?? '8.8.8.8', 'network.wifi.dns'),
      ssid: optionalString(rawWifi.ssid, '', 'network.wifi.ssid'),
      password: optionalString(rawWifi.password, '', 'network.wifi.password'),
    },
    ethernet: {
      enabled: features.ethernet && boolean(rawEthernet.enabled, true, 'network.ethernet.enabled'),
      dhcp: boolean(rawEthernet.dhcp, true, 'network.ethernet.dhcp'),
      ip: parseIpv4(rawEthernet.ip ?? '192.168.1.13', 'network.ethernet.ip'),
      subnet: parseIpv4(rawEthernet.subnet ?? '255.255.255.0', 'network.ethernet.subnet'),
      gateway: parseIpv4(rawEthernet.gateway ?? '192.168.1.1', 'network.ethernet.gateway'),
      dns: parseIpv4(rawEthernet.dns ?? '8.8.8.8', 'network.ethernet.dns'),
    },
    auth: {
      enabled: boolean(rawAuth.enabled, true, 'network.auth.enabled'),
      login: optionalString(rawAuth.login, 'admin', 'network.auth.login'),
      password: optionalString(rawAuth.password, 'admin', 'network.auth.password'),
    },
    discovery: {
      enabled: features.discovery && boolean(rawDiscovery.enabled, true, 'network.discovery.enabled'),
      interval: integer(rawDiscovery.interval, 5, 'network.discovery.interval', 1, 255),
      port: integer(rawDiscovery.port, 12345, 'network.discovery.port', 1, 65535),
    },
  };

  const logging = {
    level: integer(config.logging?.level, 3, 'logging.level', 0, 3),
  };

  const oneWireBuses = integer(config.hardware?.oneWireBuses, 2, 'hardware.oneWireBuses', 1, 8);
  const rawEthernetHw = config.hardware?.ethernet ?? {};
  let hardwareEthernet = null;
  if (features.ethernet) {
    const phyName = optionalString(rawEthernetHw.phy, 'LAN8720', 'hardware.ethernet.phy');
    if (!ETHERNET_PHY_TYPES[phyName]) {
      fail(`hardware.ethernet.phy: expected one of ${Object.keys(ETHERNET_PHY_TYPES).join(', ')}`);
    }
    const clockName = optionalString(rawEthernetHw.clock, 'gpio17_out', 'hardware.ethernet.clock');
    if (!ETHERNET_CLOCK_MODES[clockName]) {
      fail(`hardware.ethernet.clock: expected one of ${Object.keys(ETHERNET_CLOCK_MODES).join(', ')}`);
    }
    const mdc = integer(rawEthernetHw.mdc, null, 'hardware.ethernet.mdc', 0, 48);
    const mdio = integer(rawEthernetHw.mdio, null, 'hardware.ethernet.mdio', 0, 48);
    if (mdc === null) fail('hardware.ethernet.mdc is required when features.ethernet is enabled');
    if (mdio === null) fail('hardware.ethernet.mdio is required when features.ethernet is enabled');
    hardwareEthernet = {
      type: ETHERNET_PHY_TYPES[phyName] ?? ETHERNET_PHY_TYPES.LAN8720,
      clock: ETHERNET_CLOCK_MODES[clockName] ?? ETHERNET_CLOCK_MODES.gpio17_out,
      addr: integer(rawEthernetHw.addr, 0, 'hardware.ethernet.addr', 0, 31),
      mdc: mdc ?? 0,
      mdio: mdio ?? 0,
      power: integer(rawEthernetHw.power, -1, 'hardware.ethernet.power', -1, 48),
    };
  }

  const rawSerialHw = config.hardware?.serial ?? {};
  let hardwareSerial = null;
  if (features.serial) {
    const rx = integer(rawSerialHw.rx, null, 'hardware.serial.rx', 0, 48);
    const tx = integer(rawSerialHw.tx, null, 'hardware.serial.tx', 0, 48);
    if (rx === null) fail('hardware.serial.rx is required when features.serial is enabled');
    if (tx === null) fail('hardware.serial.tx is required when features.serial is enabled');
    if (rx !== null && isReservedPin(project.board, rx)) {
      fail(`hardware.serial.rx: GPIO ${rx} is reserved on ${project.board}`);
    }
    if (tx !== null && isReservedPin(project.board, tx)) {
      fail(`hardware.serial.tx: GPIO ${tx} is reserved on ${project.board}`);
    }
    hardwareSerial = { rx: rx ?? 0, tx: tx ?? 0 };
  }

  const rawUsb = config.usb ?? {};
  const rawUsbUart = rawUsb.uartBridge ?? {};
  const usb = {
    uartBridge: {
      tx: integer(rawUsbUart.tx, 17, 'usb.uartBridge.tx', 0, 48),
      rx: integer(rawUsbUart.rx, 18, 'usb.uartBridge.rx', 0, 48),
      en: integer(rawUsbUart.en, 4, 'usb.uartBridge.en', 0, 48),
      boot: integer(rawUsbUart.boot, 5, 'usb.uartBridge.boot', 0, 48),
    },
  };
  for (const pin of ['tx', 'rx', 'en', 'boot']) {
    const gpio = usb.uartBridge[pin];
    if (isReservedPin(project.board, gpio)) {
      fail(`usb.uartBridge.${pin}: GPIO ${gpio} is reserved on ${project.board}`);
    }
  }

  const rawPins = Array.isArray(config.hardware?.pins) ? config.hardware.pins : [];
  const pins = rawPins.map((pin, index) => {
    const label = `hardware.pins[${index}]`;
    if (!pin || typeof pin !== 'object') {
      fail(`${label}: expected object`);
      return null;
    }
    const gpio = integer(pin.gpio, null, `${label}.gpio`, 0, 48);
    if (gpio !== null && isReservedPin(project.board, gpio)) {
      fail(`${label}.gpio: GPIO ${gpio} is reserved on ${project.board}`);
    }
    const mode = pin.mode;
    if (!PIN_MODES[mode]) fail(`${label}.mode: expected one of ${Object.keys(PIN_MODES).join(', ')}`);
    if (mode === 'dac' && project.board !== 'esp32' && project.board !== 'pico32') {
      fail(`${label}.mode: "dac" is not supported on board "${project.board}"`);
    }
    if (project.board === 'esp32-s3' && mode === 'adc' && gpio !== null && (gpio < 1 || gpio > 18)) {
      fail(`${label}.gpio: GPIO ${gpio} is not an ADC pin on esp32-s3`);
    }
    const interrupt = pin.interrupt ?? 'off';
    if (!PIN_INTERRUPTS[interrupt]) fail(`${label}.interrupt: expected one of ${Object.keys(PIN_INTERRUPTS).join(', ')}`);
    return {
      id: optionalString(pin.id, `gpio${gpio ?? 0}`, `${label}.id`),
      gpio: gpio ?? 0,
      mode,
      value: pin.value === undefined ? null : integer(pin.value, 0, `${label}.value`, 0, 65535),
      interrupt,
      disabled: boolean(pin.disabled, false, `${label}.disabled`),
      button: boolean(pin.button, false, `${label}.button`),
    };
  }).filter(Boolean);
  unique(pins, 'gpio', 'hardware.pins');

  const rawScript = config.script ?? {};
  const maxCodeBytes = integer(rawScript.maxCodeBytes, profile?.maxCodeBytes ?? 512, 'script.maxCodeBytes', 64, 1024);
  if (![256, 512, 1024].includes(maxCodeBytes)) {
    fail(`script.maxCodeBytes: expected 256, 512 or 1024, got ${maxCodeBytes}`);
  }
  const cacheSlots = integer(rawScript.cacheSlots, profile?.cacheSlots ?? 6, 'script.cacheSlots', 1, 15);
  if (cacheSlots * maxCodeBytes > 12 * 1024) {
    fail(`script: cacheSlots * maxCodeBytes must be <= 12 KiB (${cacheSlots} * ${maxCodeBytes})`);
  }
  const rawVars = rawScript.vars ?? {};
  const vars = {
    u: integer(rawVars.u, 10, 'script.vars.u', 0, 40),
    i: integer(rawVars.i, 10, 'script.vars.i', 0, 40),
    f: integer(rawVars.f, 5, 'script.vars.f', 0, 40),
    s: integer(rawVars.s, 2, 'script.vars.s', 0, 40),
    a: integer(rawVars.a, 5, 'script.vars.a', 0, 40),
    p: integer(rawVars.p, 40, 'script.vars.p', 1, 64),
    e: integer(rawVars.e, 4, 'script.vars.e', 0, 40),
    c: integer(rawVars.c, 4, 'script.vars.c', 0, 40),
  };

  const maxEventParams = integer(rawScript.maxEventParams, 4, 'script.maxEventParams', 0, 4);
  const scriptLimits = {
    maxCodeBytes,
    cacheSlots,
    maxSavedScripts: integer(rawScript.maxSavedScripts, 15, 'script.maxSavedScripts', 1, 255),
    maxScripts: integer(rawScript.maxScripts, 15, 'script.maxScripts', 1, 255),
    maxContexts: integer(rawScript.maxContexts, 15, 'script.maxContexts', 1, 255),
    stackSize: integer(rawScript.stackSize, 64, 'script.stackSize', 1, 65535),
    scratchBytes: integer(rawScript.scratchBytes, 256, 'script.scratchBytes', 1, 65535),
    maxCallDepth: integer(rawScript.maxCallDepth, 4, 'script.maxCallDepth', 1, 15),
    vars,
    maxStringLen: integer(rawScript.maxStringLen, 32, 'script.maxStringLen', 1, 255),
    maxArrayLen: integer(rawScript.maxArrayLen, 64, 'script.maxArrayLen', 1, 255),
    maxPwmValue: integer(rawScript.maxPwmValue, 255, 'script.maxPwmValue', 1, 65535),
    maxExternalFunctions: integer(rawScript.maxExternalFunctions, 16, 'script.maxExternalFunctions', 1, 255),
    maxFunctionParams: integer(rawScript.maxFunctionParams, 5, 'script.maxFunctionParams', 1, 15),
    maxCallParams: integer(rawScript.maxCallParams, 4, 'script.maxCallParams', 0, 15),
    maxEventParams,
    varPoolBytes: integer(rawScript.varPoolBytes, 3072, 'script.varPoolBytes', 2048, 8192),
    instrPerTick: integer(rawScript.instrPerTick, 32, 'script.instrPerTick', 1, 65535),
    usPerTick: integer(rawScript.usPerTick, 300, 'script.usPerTick', 1, 65535),
    updateBudgetUs: integer(rawScript.updateBudgetUs, 3000, 'script.updateBudgetUs', 1, 65535),
  };

  if (scriptLimits.varPoolBytes % 8 !== 0) {
    fail('script.varPoolBytes: must be a multiple of 8');
  }

  const moduleScripts = FEATURES.filter((id) => features[id]).map((id) => modules[id]?.script ?? {});
  const moduleEvents = moduleScripts.flatMap((script) => (Array.isArray(script.events) ? script.events : []));
  const moduleFunctions = moduleScripts.flatMap((script) => (Array.isArray(script.functions) ? script.functions : []));

  const rawEvents = [...(Array.isArray(rawScript.events) ? rawScript.events : []), ...moduleEvents];
  const events = rawEvents.map((event, index) => {
    const label = `script.events[${index}]`;
    if (!event || typeof event !== 'object') {
      fail(`${label}: expected object`);
      return null;
    }
    const id = integer(event.id, null, `${label}.id`, 1, 255);
    const name = requiredString(event.name, `${label}.name`);
    const args = Array.isArray(event.args)
      ? event.args.map((arg) => requiredString(arg, `${label}.args`))
      : [];
    if (args.length > maxEventParams) {
      fail(`${label}.args: ${args.length} arguments exceed maxEventParams=${maxEventParams}`);
    }
    const dynamicArgs = boolean(event.dynamicArgs, false, `${label}.dynamicArgs`);
    if (dynamicArgs && args.length > 0) {
      fail(`${label}: dynamicArgs cannot be combined with args`);
    }
    if (event.requires !== undefined && !EVENT_REQUIRES.includes(event.requires)) {
      fail(`${label}.requires: expected one of ${EVENT_REQUIRES.join(', ')}`);
    }
    return {
      id: id ?? 0,
      name,
      args,
      params: args.length,
      dynamicArgs,
      description: optionalString(event.description, '', `${label}.description`),
      requires: event.requires ?? null,
    };
  }).filter(Boolean);
  unique(events, 'id', 'script.events');
  unique(events, 'name', 'script.events');

  let eventsTextPages = [];
  try {
    eventsTextPages = sliceEventPages(formatPublishedEventLines(events));
  } catch (error) {
    fail(`script.events: ${error.message}`);
  }

  const rawFunctions = [...(Array.isArray(rawScript.functions) ? rawScript.functions : []), ...moduleFunctions];
  const functions = rawFunctions.map((fn, index) => {
    const label = `script.functions[${index}]`;
    if (!fn || typeof fn !== 'object') {
      fail(`${label}: expected object`);
      return null;
    }
    const id = integer(fn.id, null, `${label}.id`, 1, 255);
    const name = requiredString(fn.name, `${label}.name`);
    const minArgs = integer(fn.minArgs, 0, `${label}.minArgs`, 0, scriptLimits.maxFunctionParams);
    const maxArgs = integer(fn.maxArgs, minArgs, `${label}.maxArgs`, minArgs, scriptLimits.maxFunctionParams);
    const ret = fn.ret ?? 'int';
    if (!FUNCTION_RETURNS.includes(ret)) {
      fail(`${label}.ret: expected one of ${FUNCTION_RETURNS.join(', ')}`);
    }
    if (fn.requires !== undefined && !FUNCTION_REQUIRES.includes(fn.requires)) {
      fail(`${label}.requires: expected one of ${FUNCTION_REQUIRES.join(', ')}`);
    }
    return {
      id: id ?? 0,
      name,
      minArgs,
      maxArgs,
      ret,
      description: optionalString(fn.description, '', `${label}.description`),
      requires: fn.requires ?? null,
    };
  }).filter(Boolean);
  unique(functions, 'id', 'script.functions');
  unique(functions, 'name', 'script.functions');

  const rawWeb = config.web ?? {};
  const rawPages = rawWeb.pages ?? {};
  for (const key of Object.keys(rawPages)) {
    if (!PAGES.includes(key)) fail(`web.pages.${key}: unknown page`);
  }
  const pages = {};
  for (const key of PAGES) {
    pages[key] = boolean(rawPages[key], true, `web.pages.${key}`);
  }

  const dashboardCards = Array.isArray(rawWeb.dashboard?.cards) ? rawWeb.dashboard.cards : [...DASHBOARD_CARDS];
  for (const card of dashboardCards) {
    if (!DASHBOARD_CARDS.includes(card)) fail(`web.dashboard.cards: unknown card "${card}"`);
  }
  if (new Set(dashboardCards).size !== dashboardCards.length) {
    fail('web.dashboard.cards: duplicate entries');
  }

  const locales = Array.isArray(rawWeb.locales) ? rawWeb.locales : ['ru', 'en'];
  for (const locale of locales) {
    if (typeof locale !== 'string') fail('web.locales: expected string');
    else if (!localeNames || !localeNames.includes(locale)) {
      fail(`web.locales: missing vue/json/locales/${locale}.json`);
    }
  }

  const menuAuto = boolean(rawWeb.menu?.auto, true, 'web.menu.auto');
  const menuExtra = Array.isArray(rawWeb.menu?.extra) ? rawWeb.menu.extra : [];
  const extraMenu = menuExtra.map((item, index) => {
    const label = `web.menu.extra[${index}]`;
    if (!item || typeof item !== 'object') {
      fail(`${label}: expected object`);
      return null;
    }
    const path = requiredString(item.path, `${label}.path`);
    if (!path.startsWith('/')) fail(`${label}.path: expected path starting with /`);
    const feature = optionalString(item.feature, '', `${label}.feature`);
    if (feature && !modules[feature]) {
      fail(`${label}.feature: unknown feature "${feature}"`);
    }
    if (feature && !features[feature]) return null;
    return {
      name: requiredString(item.name, `${label}.name`),
      icon: optionalString(item.icon, 'home', `${label}.icon`),
      path,
    };
  }).filter(Boolean);

  const menu = [];
  const addMenu = (item) => {
    if (menu.some((entry) => entry.path === item.path)) {
      fail(`web.menu: duplicate path "${item.path}"`);
      return;
    }
    menu.push(item);
  };
  if (menuAuto) {
    addMenu({ name: 'menu.home', icon: 'home', path: '/' });
    if (features.dashboard) addMenu({ name: 'menu.dashboard', icon: 'dashboard', path: '/dashboard/' });
    if (pages.settings) addMenu({ name: 'menu.settings', icon: 'settings', path: '/device/settings/' });
    if (pages.storage) addMenu({ name: 'menu.fs', icon: 'storage', path: '/device/storage/' });
    if (features.script) addMenu({ name: 'menu.script', icon: 'script', path: '/script/' });
    if (pages.gpio) addMenu({ name: 'GPIO', icon: 'gpio', path: '/device/gpio/' });
    if (features.i2c) addMenu({ name: 'I2C', icon: 'socket', path: '/device/i2c/' });
    if (features.serial) addMenu({ name: 'SERIAL', icon: 'plug', path: '/device/serial/' });
    if (features.usb) addMenu({ name: 'menu.usb', icon: 'plug', path: '/device/usb/' });
  }
  for (const item of extraMenu) addMenu(item);

  const web = {
    pages,
    dashboard: { cards: dashboardCards },
    locales,
    menu: { auto: menuAuto, items: menu },
  };

  const enabledServicePages = Object.entries(SERVICE_PAGE_COMPONENTS).filter(([id, meta]) => {
    if (meta.requires && !features[meta.requires]) return false;
    return pages[id] !== false;
  });

  const enabledDashboardCards = dashboardCards
    .filter((id) => DASHBOARD_COMPONENTS[id])
    .map((id) => [id, DASHBOARD_COMPONENTS[id]]);

  const disabledPages = [];
  for (const id of FEATURES) {
    if (features[id]) continue;
    for (const page of modules[id]?.web?.pages ?? []) disabledPages.push(`src/pages/${page}/**`);
  }

  const droppedLocaleSections = [];
  for (const id of FEATURES) {
    if (features[id]) continue;
    for (const section of modules[id]?.web?.locales ?? []) droppedLocaleSections.push(section);
  }

  const disabledSrcExcludes = [];
  for (const id of FEATURES) {
    if (features[id]) continue;
    const patterns = modules[id]?.firmware?.srcFilter?.exclude ?? [];
    for (const pattern of patterns) disabledSrcExcludes.push(pattern);
  }

  const moduleLifecycle = normalizeModuleLifecycle({ modules, moduleIds: FEATURES, diagnostics });

  return {
    version,
    project,
    features,
    modules,
    moduleIds: FEATURES,
    storage,
    network,
    logging,
    oneWireBuses,
    hardwareEthernet,
    hardwareSerial,
    usb,
    pins,
    scriptLimits,
    events,
    functions,
    eventsTextPages,
    web,
    pages,
    dashboardCards,
    locales,
    menu,
    enabledServicePages,
    enabledDashboardCards,
    disabledPages,
    droppedLocaleSections,
    disabledSrcExcludes,
    lifecycleActions: moduleLifecycle.actions.filter((action) => features[action.moduleId]),
    lifecycleIncludes: moduleLifecycle.includes.filter((item) => features[item.moduleId]),
    localeNames: localeNames ?? ['ru', 'en'],
    warnings: diagnostics.warnings,
  };
};
