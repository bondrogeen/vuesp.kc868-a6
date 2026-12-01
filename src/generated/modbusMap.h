#ifndef VUESP_GENERATED_MODBUS_MAP_H
#define VUESP_GENERATED_MODBUS_MAP_H

// AUTO-GENERATED from config/modbus/map.yaml — do not edit by hand.
// Run: node scripts/generators/modbus-map.mjs

#include "../modbus/map.h"

#define VUESP_MODBUS_MAP_VERSION 1

static const ModbusMapHardware kModbusMapHardware = {
    MODBUS_MAP_ROLE_SLAVE,
    14,
    27,
    -1,
    6,
    6,
    1,
    1,
};

static const ModbusMapAnalog kModbusMapAdc[] = {
    {36, 2},
    {39, 3},
    {34, 4},
    {35, 5},
};
static const uint8_t kModbusMapAdcCount = 4;

static const ModbusMapAnalog kModbusMapDac[] = {
    {26, 6},
    {25, 7},
};
static const uint8_t kModbusMapDacCount = 2;

static const ModbusMapSystem kModbusMapSystem[] = {
    {0, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_INPUT_MASK, 0, "modbus.kcInputMask"},
    {1, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_OUTPUT_MASK, 0, "modbus.kcOutputMask"},
    {2, 4, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_ADC, 0, "ADC1–4"},
    {6, 2, MODBUS_MAP_TYPE_U16, 1, MODBUS_MAP_SRC_DAC, 0, "DAC1–2"},
    {8, 3, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_FIRMWARE, 0, "modbus.sysFirmware"},
    {11, 2, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_UPTIME, 0, "Uptime"},
    {13, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_ADDRESS, 0, "Modbus address"},
    {14, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_BAUD, 0, "Baud rate"},
    {15, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_ROLE, 0, "modbus.sysRole"},
    {16, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_LAST_ERROR, 0, "modbus.sysLastError"},
    {17, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_REQUESTS, 0, "modbus.sysRequests"},
    {18, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_ERRORS, 0, "modbus.sysErrors"},
    {19, 2, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_RTC, 0, "RTC (Unix time)"},
    {21, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_INPUT_RAW, 0, "modbus.kcRawInput"},
    {22, 1, MODBUS_MAP_TYPE_U16, 0, MODBUS_MAP_SRC_OUTPUT_RAW, 0, "modbus.kcRawOutput"},
};
static const uint8_t kModbusMapSystemCount = 15;

static const ModbusMapSlave kModbusMapSlave[1] = {{0}};
static const uint8_t kModbusMapSlaveCount = 0;

#endif
