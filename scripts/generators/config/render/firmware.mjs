// Firmware C++ renderers. Pure functions over the normalized model.

import { posix } from 'node:path';

import { PIN_INTERRUPTS, PIN_MODES } from '../constants.mjs';

const cString = (value) =>
  `"${String(value)
    .replace(/\\/g, '\\\\')
    .replace(/"/g, '\\"')
    .replace(/\n/g, '\\n')
    .replace(/\r/g, '\\r')}"`;

const cArray = (values) => `{${values.join(', ')}}`;

export const renderConfigHeader = (model) => {
  const {
    version,
    project,
    features,
    moduleIds,
    storage,
    usb,
    logging,
    network,
    hardwareEthernet,
    hardwareSerial,
    scriptLimits,
  } = model;

  const featureMacros = moduleIds
    .map((id) => {
      const macro = `VUESP_${id.toUpperCase().replace(/-/g, '_')}`;
      return `#ifndef ${macro}\n#define ${macro} ${features[id] ? 1 : 0}\n#endif`;
    })
    .join('\n');

  const storageMacros = [
    `#ifndef VUESP_STORAGE_FS`,
    `#define VUESP_STORAGE_FS ${storage.fs ? 1 : 0}`,
    `#endif`,
    `#ifndef VUESP_STORAGE_SD`,
    `#define VUESP_STORAGE_SD ${storage.sd.enabled ? 1 : 0}`,
    `#endif`,
    `#ifndef VUESP_SD_MMC`,
    `#define VUESP_SD_MMC ${storage.sd.bus === 'mmc' ? 1 : 0}`,
    `#endif`,
    `#ifndef VUESP_SD_CS`,
    `#define VUESP_SD_CS ${storage.sd.cs}`,
    `#endif`,
    `#ifndef VUESP_SD_CLK`,
    `#define VUESP_SD_CLK ${storage.sd.clk}`,
    `#endif`,
    `#ifndef VUESP_SD_CMD`,
    `#define VUESP_SD_CMD ${storage.sd.cmd}`,
    `#endif`,
    `#ifndef VUESP_SD_D0`,
    `#define VUESP_SD_D0 ${storage.sd.d0}`,
    `#endif`,
    `#ifndef VUESP_SD_FREQ`,
    `#define VUESP_SD_FREQ ${storage.sd.frequency}`,
    `#endif`,
    `#ifndef VUESP_STORAGE_SD_FORMAT`,
    `#define VUESP_STORAGE_SD_FORMAT ${storage.sd.enabled && storage.sd.bus === 'spi' && project.board === 'esp8266' ? 1 : 0}`,
    `#endif`,
  ].join('\n');

  const usbMacros = [
    `#ifndef VUESP_USB_UART_TX`,
    `#define VUESP_USB_UART_TX ${usb.uartBridge.tx}`,
    `#endif`,
    `#ifndef VUESP_USB_UART_RX`,
    `#define VUESP_USB_UART_RX ${usb.uartBridge.rx}`,
    `#endif`,
    `#ifndef VUESP_USB_UART_EN`,
    `#define VUESP_USB_UART_EN ${usb.uartBridge.en}`,
    `#endif`,
    `#ifndef VUESP_USB_UART_BOOT`,
    `#define VUESP_USB_UART_BOOT ${usb.uartBridge.boot}`,
    `#endif`,
  ].join('\n');

  return `#ifndef VUESP_GENERATED_CONFIG_H
#define VUESP_GENERATED_CONFIG_H

// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/config.mjs

#define VUESP_CONFIG_VERSION ${version}
#define VUESP_PROJECT_NAME ${cString(project.name)}
#define VUESP_BOARD ${project.boardId}
#define VUESP_FIRMWARE_MAJOR ${project.firmwareMajor}
#define VUESP_FIRMWARE_MINOR ${project.firmwareMinor}
#define VUESP_FIRMWARE_PATCH ${project.firmwarePatch}

// Features. Build flags may override these values.
${featureMacros}

// Storage sub-features (LittleFS browser and optional SD card).
${storageMacros}

// USB UART bridge pins (usb.uartBridge).
${usbMacros}

// Logging and network defaults.
#ifndef VUESP_LOG_LEVEL
#define VUESP_LOG_LEVEL ${logging.level}
#endif
#ifndef DEF_WIFI_DHCP
#define DEF_WIFI_DHCP ${network.wifi.dhcp ? 1 : 0}
#endif
#ifndef DEF_WIFI_IP
#define DEF_WIFI_IP ${cArray(network.wifi.ip)}
#endif
#ifndef DEF_WIFI_SUBNET
#define DEF_WIFI_SUBNET ${cArray(network.wifi.subnet)}
#endif
#ifndef DEF_WIFI_GETEWAY
#define DEF_WIFI_GETEWAY ${cArray(network.wifi.gateway)}
#endif
#ifndef DEF_WIFI_DNS
#define DEF_WIFI_DNS ${cArray(network.wifi.dns)}
#endif
#ifndef DEF_WIFI_SSID
#define DEF_WIFI_SSID ${cString(network.wifi.ssid)}
#endif
#ifndef DEF_WIFI_PASS
#define DEF_WIFI_PASS ${cString(network.wifi.password)}
#endif
// Ethernet defaults stay in Settings even when the ethernet module is off:
// the binary layout must match between firmware and web builds.
#ifndef DEF_ETH_ENABLED
#define DEF_ETH_ENABLED ${network.ethernet.enabled ? 1 : 0}
#endif
#ifndef DEF_ETH_DHCP
#define DEF_ETH_DHCP ${network.ethernet.dhcp ? 1 : 0}
#endif
#ifndef DEF_ETH_IP
#define DEF_ETH_IP ${cArray(network.ethernet.ip)}
#endif
#ifndef DEF_ETH_SUBNET
#define DEF_ETH_SUBNET ${cArray(network.ethernet.subnet)}
#endif
#ifndef DEF_ETH_GETEWAY
#define DEF_ETH_GETEWAY ${cArray(network.ethernet.gateway)}
#endif
#ifndef DEF_ETH_DNS
#define DEF_ETH_DNS ${cArray(network.ethernet.dns)}
#endif
${hardwareEthernet ? `// Ethernet PHY (hardware.ethernet).
#ifndef ETH_TYPE
#define ETH_TYPE ${hardwareEthernet.type}
#endif
#ifndef ETH_ADDR
#define ETH_ADDR ${hardwareEthernet.addr}
#endif
#ifndef ETH_MDC_PIN
#define ETH_MDC_PIN ${hardwareEthernet.mdc}
#endif
#ifndef ETH_MDIO_PIN
#define ETH_MDIO_PIN ${hardwareEthernet.mdio}
#endif
#ifndef ETH_POWER_PIN
#define ETH_POWER_PIN ${hardwareEthernet.power}
#endif
#ifndef ETH_CLK_MODE
#define ETH_CLK_MODE ${hardwareEthernet.clock}
#endif
` : ''}${hardwareSerial ? `// Serial console UART (hardware.serial).
#ifndef SERIAL_RX_PIN
#define SERIAL_RX_PIN ${hardwareSerial.rx}
#endif
#ifndef SERIAL_TX_PIN
#define SERIAL_TX_PIN ${hardwareSerial.tx}
#endif
` : ''}#ifndef DEF_AUTH_MODE
#define DEF_AUTH_MODE ${network.auth.enabled ? 1 : 0}
#endif
#ifndef DEF_AUTH_LOGIN
#define DEF_AUTH_LOGIN ${cString(network.auth.login)}
#endif
#ifndef DEF_AUTH_PASS
#define DEF_AUTH_PASS ${cString(network.auth.password)}
#endif
#ifndef DEF_DISCOVERY
#define DEF_DISCOVERY ${network.discovery.enabled ? 1 : 0}
#endif
#ifndef DEF_DISCOVERY_INTERVAL
#define DEF_DISCOVERY_INTERVAL ${network.discovery.interval}
#endif
#ifndef DEF_DISCOVERY_PORT
#define DEF_DISCOVERY_PORT ${network.discovery.port}
#endif
#ifndef DEF_DEVICE_NAME
#define DEF_DEVICE_NAME ${cString(project.deviceName)}
#endif
#ifndef DEF_DEVICE_FIRMWARE
#define DEF_DEVICE_FIRMWARE ${cArray([project.firmwareMajor, project.firmwareMinor, project.firmwarePatch])}
#endif
#ifndef DEF_BOARD
#define DEF_BOARD ${project.boardId}
#endif

// Script engine limits.
#ifndef VBC_MAX_CODE_BYTES
#define VBC_MAX_CODE_BYTES ${scriptLimits.maxCodeBytes}
#endif
#ifndef VBC_CACHE_SLOTS
#define VBC_CACHE_SLOTS ${scriptLimits.cacheSlots}
#endif
#ifndef VBC_MAX_SCRIPTS
#define VBC_MAX_SCRIPTS ${scriptLimits.maxScripts}
#endif
#ifndef VBC_MAX_SAVED_SCRIPTS
#define VBC_MAX_SAVED_SCRIPTS ${scriptLimits.maxSavedScripts}
#endif
#ifndef VBC_MAX_CONTEXTS
#define VBC_MAX_CONTEXTS ${scriptLimits.maxContexts}
#endif
#ifndef VBC_STACK_SIZE
#define VBC_STACK_SIZE ${scriptLimits.stackSize}
#endif
#ifndef VBC_SCRATCH_BYTES
#define VBC_SCRATCH_BYTES ${scriptLimits.scratchBytes}
#endif
#ifndef VBC_MAX_CALL_DEPTH
#define VBC_MAX_CALL_DEPTH ${scriptLimits.maxCallDepth}
#endif
#ifndef MAX_UINT_VARS
#define MAX_UINT_VARS ${scriptLimits.vars.u}
#endif
#ifndef MAX_INT_VARS
#define MAX_INT_VARS ${scriptLimits.vars.i}
#endif
#ifndef MAX_FLOAT_VARS
#define MAX_FLOAT_VARS ${scriptLimits.vars.f}
#endif
#ifndef MAX_STRING_VARS
#define MAX_STRING_VARS ${scriptLimits.vars.s}
#endif
#ifndef MAX_ARRAY_VARS
#define MAX_ARRAY_VARS ${scriptLimits.vars.a}
#endif
#ifndef VBC_VAR_POOL_BYTES
#define VBC_VAR_POOL_BYTES ${scriptLimits.varPoolBytes}
#endif
#ifndef MAX_STRING_LEN
#define MAX_STRING_LEN ${scriptLimits.maxStringLen}
#endif
#ifndef MAX_ARRAY_SIZE
#define MAX_ARRAY_SIZE ${scriptLimits.maxArrayLen}
#endif
#ifndef MAX_PWM_VALUE
#define MAX_PWM_VALUE ${scriptLimits.maxPwmValue}
#endif
#ifndef MAX_EXTERNAL_FUNCTIONS
#define MAX_EXTERNAL_FUNCTIONS ${scriptLimits.maxExternalFunctions}
#endif
#ifndef MAX_FUNCTION_PARAMS
#define MAX_FUNCTION_PARAMS ${scriptLimits.maxFunctionParams}
#endif
#ifndef MAX_CALL_PARAMS
#define MAX_CALL_PARAMS ${scriptLimits.maxCallParams}
#endif
#ifndef MAX_EVENT_PARAMS
#define MAX_EVENT_PARAMS ${scriptLimits.maxEventParams}
#endif

#endif
`;
};

export const renderModuleLifecycle = (model) => {
  const { lifecycleActions, lifecycleIncludes } = model;
  const featureMacro = (id) => `VUESP_${id.toUpperCase().replace(/-/g, '_')}`;
  const stages = [
    { hook: 'first', stage: 'first-before-device', name: 'moduleFirstSetupBeforeDevice', param: '', arg: '' },
    { hook: 'first', stage: 'first', name: 'moduleFirstSetup', param: '', arg: '' },
    { hook: 'setup', stage: 'setup-before-device', name: 'moduleSetupBeforeDevice', param: '', arg: '' },
    { hook: 'setup', stage: 'setup', name: 'moduleSetup', param: '', arg: '' },
    { hook: 'setup', stage: 'setup-after-server', name: 'moduleSetupAfterServer', param: '', arg: '' },
    { hook: 'loop', stage: 'loop-before-server', name: 'moduleLoopBeforeServer', param: 'uint32_t now', arg: 'now' },
    { hook: 'loop', stage: 'loop', name: 'moduleLoop', param: 'uint32_t now', arg: 'now' },
    { hook: 'loop', stage: 'loop-after-wifi', name: 'moduleLoopAfterWifi', param: 'uint32_t now', arg: 'now' },
    { hook: 'time', stage: 'time', name: 'moduleTimeEvent', param: 'uint32_t seconds', arg: 'seconds' },
  ];

  const lines = [
    '#ifndef VUESP_GENERATED_MODULE_LIFECYCLE_H',
    '#define VUESP_GENERATED_MODULE_LIFECYCLE_H',
    '',
    '#include <stdint.h>',
    '',
    '#include "../const/features.h"',
    '',
    '// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.',
    '// Run: node scripts/generators/config.mjs',
    '//',
    '// Lifecycle stages are called from main.cpp at fixed points. Each call keeps',
    '// the preprocessor guard so build flags can disable a module at compile time.',
    '',
  ];

  for (const include of lifecycleIncludes) {
    const relative = posix.relative('src/generated', include.path);
    lines.push(`#if ${featureMacro(include.moduleId)}`);
    lines.push(`#include "${relative}"`);
    lines.push('#endif');
  }
  if (lifecycleIncludes.length > 0) lines.push('');

  for (const entry of stages) {
    const actions = lifecycleActions.filter(
      (action) => action.hook === entry.hook && action.stage === entry.stage,
    );
    lines.push(`static inline void ${entry.name}(${entry.param}) {`);
    for (const action of actions) {
      lines.push(`#if ${featureMacro(action.moduleId)}`);
      lines.push(`  ${action.call}(${entry.arg});`);
      lines.push('#endif');
    }
    lines.push('}');
    lines.push('');
  }

  lines.push('#endif');
  lines.push('');
  return lines.join('\n');
};

export const renderScriptManifest = (model) => {
  const { events, functions, scriptLimits } = model;
  const lines = [];
  lines.push('#ifndef VUESP_SCRIPT_MANIFEST_H');
  lines.push('#define VUESP_SCRIPT_MANIFEST_H');
  lines.push('');
  lines.push('#include <stdint.h>');
  lines.push('');
  lines.push('#include "../const/features.h"');
  lines.push('#include "../runner/bytecode/BytecodeCapabilities.h"');
  lines.push('');
  lines.push('// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.');
  lines.push('// Run: node scripts/generators/config.mjs');
  lines.push('');
  lines.push('struct ScriptLimits {');
  lines.push('  uint8_t maxSavedScripts;');
  lines.push('  uint8_t cacheSlots;');
  lines.push('  uint8_t maxScripts;');
  lines.push('  uint8_t maxContexts;');
  lines.push('  uint16_t maxCodeBytes;');
  lines.push('  uint16_t stackSize;');
  lines.push('  uint16_t scratchBytes;');
  lines.push('  uint8_t maxStringLen;');
  lines.push('  uint8_t maxArrayLen;');
  lines.push('  uint8_t vars[8];  // u, i, f, s, a, p, e, c');
  lines.push('  uint8_t maxEventParams;');
  lines.push('  uint16_t instrPerTick;');
  lines.push('  uint16_t usPerTick;');
  lines.push('  uint16_t updateBudgetUs;');
  lines.push('};');
  lines.push('');
  lines.push('static const ScriptLimits kScriptLimits = {');
  lines.push(`    VBC_MAX_SAVED_SCRIPTS,`);
  lines.push(`    VBC_CACHE_SLOTS,`);
  lines.push(`    VBC_MAX_SCRIPTS,`);
  lines.push(`    VBC_MAX_CONTEXTS,`);
  lines.push(`    VBC_MAX_CODE_BYTES,`);
  lines.push(`    VBC_STACK_SIZE,`);
  lines.push(`    VBC_SCRATCH_BYTES,`);
  lines.push(`    MAX_STRING_LEN,`);
  lines.push(`    MAX_ARRAY_SIZE,`);
  lines.push(`    {MAX_UINT_VARS, MAX_INT_VARS, MAX_FLOAT_VARS, MAX_STRING_VARS, MAX_ARRAY_VARS,`);
  lines.push(`     ${scriptLimits.vars.p}, ${scriptLimits.vars.e}, ${scriptLimits.vars.c}},`);
  lines.push(`    MAX_EVENT_PARAMS,`);
  lines.push(`    ${scriptLimits.instrPerTick},`);
  lines.push(`    ${scriptLimits.usPerTick},`);
  lines.push(`    ${scriptLimits.updateBudgetUs},`);
  lines.push('};');
  lines.push('');
  lines.push('static const vuesp::bytecode::EventSpec kScriptEvents[] = {');
  for (const event of events) {
    if (event.requires === 'modbus') lines.push('#if VUESP_MODBUS');
    lines.push(
      `    {${event.id}, ${cString(event.name)}, ${event.params}, ${cString(event.args.join(','))}, ${cString(event.description)}, ${event.dynamicArgs ? 'true' : 'false'}},`,
    );
    if (event.requires === 'modbus') lines.push('#endif');
  }
  lines.push('};');
  lines.push('');
  lines.push('static const vuesp::bytecode::FunctionSpec kScriptFunctions[] = {');
  const retMap = {
    int: 'vuesp::bytecode::VALUE_INT',
    uint: 'vuesp::bytecode::VALUE_UINT',
    float: 'vuesp::bytecode::VALUE_FLOAT',
    string: 'vuesp::bytecode::VALUE_STRING',
    array: 'vuesp::bytecode::VALUE_ARRAY',
    none: 'vuesp::bytecode::VALUE_NONE',
    any: 'vuesp::bytecode::VALUE_ANY',
  };
  for (const fn of functions) {
    if (fn.requires === 'modbus') lines.push('#if VUESP_MODBUS');
    lines.push(
      `    {${fn.id}, ${cString(fn.name)}, ${fn.minArgs}, ${fn.maxArgs}, ${retMap[fn.ret]}, ${cString(fn.description)}},`,
    );
    if (fn.requires === 'modbus') lines.push('#endif');
  }
  lines.push('};');
  lines.push('');
  lines.push('static const uint8_t kScriptEventCount =');
  lines.push('    (uint8_t)(sizeof(kScriptEvents) / sizeof(kScriptEvents[0]));');
  lines.push('static const uint8_t kScriptFunctionCount =');
  lines.push('    (uint8_t)(sizeof(kScriptFunctions) / sizeof(kScriptFunctions[0]));');
  lines.push('');
  lines.push('#endif');
  lines.push('');
  return lines.join('\n');
};

export const renderScriptEventsText = (model) => {
  const { eventsTextPages } = model;
  const lines = [
    '#ifndef VUESP_SCRIPT_EVENTS_TEXT_H',
    '#define VUESP_SCRIPT_EVENTS_TEXT_H',
    '',
    '#include <stdint.h>',
    '',
    '// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.',
    '// Run: node scripts/generators/config.mjs',
    '',
  ];
  if (eventsTextPages.length === 0) {
    lines.push('static const char* const kScriptEventsPages[] = {""};');
    lines.push('static const uint8_t kScriptEventsPageCount = 0;');
  } else {
    lines.push('static const char* const kScriptEventsPages[] = {');
    for (const page of eventsTextPages) {
      lines.push(`    ${cString(page)},`);
    }
    lines.push('};');
    lines.push('static const uint8_t kScriptEventsPageCount =');
    lines.push('    (uint8_t)(sizeof(kScriptEventsPages) / sizeof(kScriptEventsPages[0]));');
  }
  lines.push('', '#endif', '');
  return lines.join('\n');
};

export const renderGpioConfig = (model) => {
  const { oneWireBuses, pins } = model;
  const lines = [
    '#ifndef VUESP_GENERATED_GPIO_CONFIG_H',
    '#define VUESP_GENERATED_GPIO_CONFIG_H',
    '',
    '// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.',
    '// Included by src/gpio/gpio.cpp after gpio.h.',
    '',
    '#ifndef MAX_ONEWIRE_BUSES',
    `#define MAX_ONEWIRE_BUSES ${oneWireBuses}`,
    '#endif',
    '',
    'struct PinOverride {',
    '  uint8_t gpio;',
    '  uint8_t mode;',
    '  uint8_t interrupt;',
    '  uint8_t disabled;',
    '  uint8_t isButton;',
    '  uint8_t hasValue;',
    '  uint16_t value;',
    '};',
    '',
  ];
  if (pins.length > 0) {
    lines.push('static const PinOverride kPinOverrides[] = {');
    for (const pin of pins) {
      lines.push(
        `    {${pin.gpio}, ${PIN_MODES[pin.mode]}, ${PIN_INTERRUPTS[pin.interrupt]}, ` +
          `${pin.disabled ? 'GPIO_DISABLED_ON' : 'GPIO_DISABLED_OFF'}, ` +
          `${pin.button ? 'GPIO_EVENT_ON' : 'GPIO_EVENT_OFF'}, ` +
          `${pin.value === null ? 0 : 1}, ${pin.value ?? 0}},`,
      );
    }
    lines.push('};');
    lines.push('static const uint8_t kPinOverrideCount = (uint8_t)(sizeof(kPinOverrides) / sizeof(kPinOverrides[0]));');
  } else {
    lines.push('static const PinOverride kPinOverrides[1] = {{0, 0, 0, 0, 0, 0, 0}};');
    lines.push('static const uint8_t kPinOverrideCount = 0;');
  }
  lines.push('', '#endif', '');
  return lines.join('\n');
};

export const renderProtocolModulesHeader = (model) => {
  const { moduleIds, features, modules } = model;
  const lines = [
    '// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.',
    '// Run: node scripts/generators/config.mjs',
    '#pragma once',
  ];
  for (const id of moduleIds.filter((item) => features[item]).sort()) {
    const file = modules[id]?.firmware?.protocol?.file;
    if (typeof file !== 'string' || file.length === 0) continue;
    lines.push(`#include "${posix.relative('src/generated', file)}"`);
  }
  return `${lines.join('\n')}\n`;
};
