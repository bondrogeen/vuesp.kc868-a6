#ifndef VUESP_SCRIPT_MANIFEST_H
#define VUESP_SCRIPT_MANIFEST_H

#include <stdint.h>

#include "../const/features.h"
#include "../runner/bytecode/BytecodeCapabilities.h"

// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/config.mjs

struct ScriptLimits {
  uint8_t maxSavedScripts;
  uint8_t cacheSlots;
  uint8_t maxScripts;
  uint8_t maxContexts;
  uint16_t maxCodeBytes;
  uint16_t stackSize;
  uint16_t scratchBytes;
  uint8_t maxStringLen;
  uint8_t maxArrayLen;
  uint8_t vars[8];  // u, i, f, s, a, p, e, c
  uint8_t maxEventParams;
  uint16_t instrPerTick;
  uint16_t usPerTick;
  uint16_t updateBudgetUs;
};

static const ScriptLimits kScriptLimits = {
    VBC_MAX_SAVED_SCRIPTS,
    VBC_CACHE_SLOTS,
    VBC_MAX_SCRIPTS,
    VBC_MAX_CONTEXTS,
    VBC_MAX_CODE_BYTES,
    VBC_STACK_SIZE,
    VBC_SCRATCH_BYTES,
    MAX_STRING_LEN,
    MAX_ARRAY_SIZE,
    {MAX_UINT_VARS, MAX_INT_VARS, MAX_FLOAT_VARS, MAX_STRING_VARS, MAX_ARRAY_VARS,
     40, 4, 4},
    MAX_EVENT_PARAMS,
    32,
    300,
    3000,
};

static const vuesp::bytecode::EventSpec kScriptEvents[] = {
    {1, "btn", 2, "gpio,value", "button edge"},
    {2, "btn_c", 3, "gpio,value,count", "button click"},
    {3, "btn_l", 2, "gpio,value", "button long press"},
    {4, "btn_r", 2, "gpio,value", "button hold repeat"},
    {6, "time", 2, "hours,minutes", "uptime clock"},
    {7, "port_c", 3, "gpio,value,count", "input click"},
    {8, "port_l", 2, "gpio,value", "input long press"},
    {9, "port_r", 2, "gpio,value", "input hold repeat"},
    {5, "modbus", 0, "", "Modbus event"},
    {20, "modbus_slave_read", 3, "address,count,fc", "slave bank read"},
    {21, "modbus_slave_write", 3, "address,count,fc", "slave bank write"},
};

static const vuesp::bytecode::FunctionSpec kScriptFunctions[] = {
    {6, "input", 1, 1, vuesp::bytecode::VALUE_UINT, "read input"},
    {7, "output", 1, 2, vuesp::bytecode::VALUE_UINT, "read/write relay"},
    {1, "fade", 3, 3, vuesp::bytecode::VALUE_INT, "PWM fade"},
    {2, "udp", 2, 2, vuesp::bytecode::VALUE_INT, "send UDP data"},
    {8, "udpData", 1, 1, vuesp::bytecode::VALUE_ANY, "read UDP payload"},
    {14, "ds", 1, 1, vuesp::bytecode::VALUE_FLOAT, "Dallas temperature"},
    {15, "dsCount", 0, 0, vuesp::bytecode::VALUE_UINT, "Dallas sensor count"},
    {4, "var", 1, 2, vuesp::bytecode::VALUE_FLOAT, "Modbus variable"},
    {5, "modbus", 2, 3, vuesp::bytecode::VALUE_FLOAT, "Modbus operation"},
    {9, "slaveRead", 2, 3, vuesp::bytecode::VALUE_ANY, "read slave bank value"},
    {10, "slaveWrite", 3, 4, vuesp::bytecode::VALUE_INT, "write slave bank value"},
    {11, "slaveWritable", 2, 3, vuesp::bytecode::VALUE_INT, "allow slave bank writes"},
};

static const uint8_t kScriptEventCount =
    (uint8_t)(sizeof(kScriptEvents) / sizeof(kScriptEvents[0]));
static const uint8_t kScriptFunctionCount =
    (uint8_t)(sizeof(kScriptFunctions) / sizeof(kScriptFunctions[0]));

#endif
