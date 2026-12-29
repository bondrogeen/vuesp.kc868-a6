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
    {1, "btn", 2, "gpio,value", "button edge", false},
    {2, "btn_c", 3, "gpio,value,count", "button click", false},
    {3, "btn_l", 2, "gpio,value", "button long press", false},
    {4, "btn_r", 2, "gpio,value", "button hold repeat", false},
    {5, "port", 2, "gpio,value", "input state", false},
    {6, "time", 2, "hours,minutes", "uptime clock", false},
    {7, "port_c", 3, "gpio,value,count", "input click", false},
    {8, "port_l", 2, "gpio,value", "input long press", false},
    {9, "port_r", 2, "gpio,value", "input hold repeat", false},
    {10, "udp", 3, "peer,type,size", "UDP packet", false},
    {30, "remote", 0, "", "remote event from peer", true},
    {20, "modbus_read", 3, "address,count,fc", "bank read / master poll update", false},
    {21, "modbus_write", 3, "address,count,fc", "bank write / master write ack", false},
    {22, "modbus_error", 2, "address,error", "master poll or write failure", false},
};

static const vuesp::bytecode::FunctionSpec kScriptFunctions[] = {
    {6, "input", 1, 1, vuesp::bytecode::VALUE_UINT, "read input"},
    {7, "output", 1, 2, vuesp::bytecode::VALUE_UINT, "read/write relay"},
    {1, "fade", 3, 3, vuesp::bytecode::VALUE_INT, "PWM fade"},
    {2, "udp", 2, 2, vuesp::bytecode::VALUE_INT, "send UDP data"},
    {3, "subscribe", 2, 3, vuesp::bytecode::VALUE_INT, "subscribe to peer event"},
    {4, "unsubscribe", 1, 2, vuesp::bytecode::VALUE_INT, "unsubscribe from peer event"},
    {5, "emit", 2, 2, vuesp::bytecode::VALUE_INT, "publish typed event"},
    {8, "getData", 1, 1, vuesp::bytecode::VALUE_ANY, "read event payload"},
    {14, "ds", 1, 1, vuesp::bytecode::VALUE_FLOAT, "Dallas temperature"},
    {15, "dsCount", 0, 0, vuesp::bytecode::VALUE_UINT, "Dallas sensor count"},
    {23, "i2cScan", 0, 0, vuesp::bytecode::VALUE_ARRAY, "scan I2C bus addresses"},
    {24, "i2cRead", 2, 3, vuesp::bytecode::VALUE_ARRAY, "read I2C bytes or register"},
    {25, "i2cWrite", 2, 3, vuesp::bytecode::VALUE_INT, "write I2C bytes or register"},
    {9, "mbRead", 2, 3, vuesp::bytecode::VALUE_ANY, "read bank or system register"},
    {10, "mbWrite", 3, 4, vuesp::bytecode::VALUE_INT, "write bank or queue master point"},
    {11, "mbWritable", 2, 3, vuesp::bytecode::VALUE_INT, "allow bank writes"},
    {12, "mbQuality", 1, 1, vuesp::bytecode::VALUE_INT, "point quality by address"},
};

static const uint8_t kScriptEventCount =
    (uint8_t)(sizeof(kScriptEvents) / sizeof(kScriptEvents[0]));
static const uint8_t kScriptFunctionCount =
    (uint8_t)(sizeof(kScriptFunctions) / sizeof(kScriptFunctions[0]));

#endif
