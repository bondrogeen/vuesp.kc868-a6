#include "./modbus.h"

#include <Arduino.h>
#include <string.h>

#include "./modbus_master.h"
#include "./modbus_raw.h"
#include "./modbus_source.h"

#include "../config/ConfigStore.h"
#include "../device/device.h"
#include "../generated/modbusMap.h"
#include "../gpio/gpio.h"
#include "../init/init.h"
#include "../tasks/tasks.h"
#include "../webserver/webserver.h"

#if VUESP_SCRIPT
#include "../runner/bytecode/BytecodeService.h"
#endif

#include "./board.h"

#define MODBUS_FRAME_GAP_MS 5
#define MODBUS_MAX_FRAME 256
#define MODBUS_REG_COUNT (MODBUS_SLAVE_ADDR_START + MODBUS_SLAVE_REG_COUNT)
#define MODBUS_COIL_COUNT kModbusMapHardware.coils
#define MODBUS_DISCRETE_COUNT kModbusMapHardware.discretes

__attribute__((weak)) bool modbusBoardReadInput(uint16_t) { return false; }
__attribute__((weak)) bool modbusBoardReadOutput(uint16_t) { return false; }
__attribute__((weak)) bool modbusBoardWriteOutput(uint16_t, bool) { return false; }
__attribute__((weak)) bool modbusBoardReadInputRaw(uint16_t index) { return modbusBoardReadInput(index); }
__attribute__((weak)) bool modbusBoardReadOutputRaw(uint16_t index) { return modbusBoardReadOutput(index); }
__attribute__((weak)) bool modbusBoardWriteAnalog(uint8_t, uint16_t) { return false; }

#define MODBUS_EX_ILLEGAL_FUNCTION 1
#define MODBUS_EX_ILLEGAL_ADDRESS 2
#define MODBUS_EX_ILLEGAL_VALUE 3

Modbus modbus = {KEY_MODBUS, 0, MODBUS_DEFAULT_ROLE, MODBUS_DEFAULT_ADDRESS, MODBUS_DEFAULT_BAUD,
                 MODBUS_DATA_BITS, MODBUS_PARITY_NONE, 1, MODBUS_DEFAULT_TX_PIN, MODBUS_DEFAULT_RX_PIN,
                 MODBUS_DEFAULT_DE_PIN, 0, 0, 0, 0, 0, 0, 0, {0, 0, 0}, 0};
ModbusProfile modbusProfile;
static ModbusProfile* incomingProfile = nullptr;

uint8_t* modbusProfileBuffer() {
  if (!incomingProfile) incomingProfile = new ModbusProfile;
  return (uint8_t*)incomingProfile;
}

static uint8_t rxFrame[MODBUS_MAX_FRAME];
static uint16_t rxLen = 0;
static uint32_t lastByte = 0;
static uint32_t lastStatus = 0;
static bool uartStarted = false;
static bool statusDirty = false;

uint16_t modbusCrc16(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 1) ? (uint16_t)((crc >> 1) ^ 0xA001) : (uint16_t)(crc >> 1);
    }
  }
  return crc;
}

static bool frameCrcOk(const uint8_t* frame, size_t len) {
  if (len < 4) return false;
  const uint16_t crc = modbusCrc16(frame, len - 2);
  return frame[len - 2] == (uint8_t)(crc & 0xFF) && frame[len - 1] == (uint8_t)(crc >> 8);
}

void modbusAppendCrc(uint8_t* frame, size_t len) {
  const uint16_t crc = modbusCrc16(frame, len);
  frame[len] = (uint8_t)(crc & 0xFF);
  frame[len + 1] = (uint8_t)(crc >> 8);
}

void modbusRequestSend() { statusDirty = true; }

static uint16_t baudIndex() {
  if (modbus.baud == 4800) return 0;
  if (modbus.baud == 19200) return 2;
  return 1;
}

static int readCoil(uint16_t index) {
  if (index >= MODBUS_COIL_COUNT) return -1;
  bool on = modbusBoardReadOutput(index);
  if (kModbusMapHardware.coilInvert) on = !on;
  return on ? 1 : 0;
}

static int readDiscrete(uint16_t index) {
  if (index >= MODBUS_DISCRETE_COUNT) return -1;
  bool on = modbusBoardReadInput(index);
  if (kModbusMapHardware.discreteInvert) on = !on;
  return on ? 1 : 0;
}

static bool writeCoil(uint16_t index, bool on) {
  if (index >= MODBUS_COIL_COUNT) return false;
  if (kModbusMapHardware.coilInvert) on = !on;
  return modbusBoardWriteOutput(index, on);
}

static uint16_t mapMask(bool coils) {
  const uint16_t count = coils ? MODBUS_COIL_COUNT : MODBUS_DISCRETE_COUNT;
  uint16_t mask = 0;
  for (uint16_t i = 0; i < count && i < 16; i++) {
    const int value = coils ? readCoil(i) : readDiscrete(i);
    if (value > 0) mask |= (uint16_t)(1u << i);
  }
  return mask;
}

static uint16_t mapMaskRaw(bool coils) {
  const uint16_t count = coils ? MODBUS_COIL_COUNT : MODBUS_DISCRETE_COUNT;
  uint16_t mask = 0;
  for (uint16_t i = 0; i < count && i < 16; i++) {
    const bool on = coils ? modbusBoardReadOutputRaw(i) : modbusBoardReadInputRaw(i);
    if (on) mask |= (uint16_t)(1u << i);
  }
  return mask;
}

static const ModbusMapSystem* findMapSystem(uint16_t index, uint8_t& offset) {
  for (uint8_t i = 0; i < kModbusMapSystemCount; i++) {
    const ModbusMapSystem& entry = kModbusMapSystem[i];
    if (index >= entry.reg && index < (uint16_t)(entry.reg + entry.count)) {
      offset = (uint8_t)(index - entry.reg);
      return &entry;
    }
  }
  offset = 0;
  return nullptr;
}

static bool readSystemRegister(uint16_t index, uint16_t& value) {
  uint8_t offset = 0;
  const ModbusMapSystem* entry = findMapSystem(index, offset);
  if (!entry) {
    value = 0;
    return true;
  }

  switch (entry->source) {
    case MODBUS_MAP_SRC_FIRMWARE:
      value = offset < 3 ? infoFS.firmware[offset] : 0;
      return true;
    case MODBUS_MAP_SRC_UPTIME: {
      const uint32_t uptime = (uint32_t)infoFS.uptime;
      value = offset == 0 ? (uint16_t)(uptime & 0xFFFF) : (uint16_t)((uptime >> 16) & 0xFFFF);
      return true;
    }
    case MODBUS_MAP_SRC_ADDRESS:
      value = modbus.address;
      return true;
    case MODBUS_MAP_SRC_BAUD:
      value = baudIndex();
      return true;
    case MODBUS_MAP_SRC_ROLE:
      value = modbus.role;
      return true;
    case MODBUS_MAP_SRC_LAST_ERROR:
      value = modbus.lastError;
      return true;
    case MODBUS_MAP_SRC_REQUESTS:
      value = (uint16_t)(modbus.requests & 0xFFFF);
      return true;
    case MODBUS_MAP_SRC_ERRORS:
      value = (uint16_t)(modbus.errors & 0xFFFF);
      return true;
    case MODBUS_MAP_SRC_RTC:
      value = offset == 0 ? (uint16_t)(device.now & 0xFFFF) : (uint16_t)((device.now >> 16) & 0xFFFF);
      return true;
    case MODBUS_MAP_SRC_INPUT_MASK:
      value = mapMask(false);
      return true;
    case MODBUS_MAP_SRC_OUTPUT_MASK:
      value = mapMask(true);
      return true;
    case MODBUS_MAP_SRC_INPUT:
      value = mapMask(false);
      return true;
    case MODBUS_MAP_SRC_OUTPUT:
      value = mapMask(true);
      return true;
    case MODBUS_MAP_SRC_INPUT_RAW:
      value = mapMaskRaw(false);
      return true;
    case MODBUS_MAP_SRC_OUTPUT_RAW:
      value = mapMaskRaw(true);
      return true;
    case MODBUS_MAP_SRC_ADC: {
      const uint16_t analogIndex = (uint16_t)entry->index + offset;
      uint16_t analog = 0;
      if (analogIndex < kModbusMapAdcCount && getValue(kModbusMapAdc[analogIndex].gpio, analog)) {
        value = analog;
      } else {
        value = 0;
      }
      return true;
    }
    case MODBUS_MAP_SRC_DAC: {
      const uint16_t analogIndex = (uint16_t)entry->index + offset;
      uint16_t analog = 0;
      if (analogIndex < kModbusMapDacCount && getValue(kModbusMapDac[analogIndex].gpio, analog)) {
        value = analog;
      } else {
        value = 0;
      }
      return true;
    }
    case MODBUS_MAP_SRC_PORT: {
      uint16_t portValue = 0;
      value = getValue(entry->index, portValue) ? portValue : 0;
      return true;
    }
    case MODBUS_MAP_SRC_VAR: {
      if (entry->index >= modbusProfile.varCount) {
        value = 0;
        return true;
      }
      const ModbusVar& variable = modbusProfile.vars[entry->index];
      ModbusPoint point = {};
      point.type = variable.type;
      point.registers = entry->count;
      point.decimals = variable.decimals;
      uint8_t encoded[MODBUS_ENCODE_MAX_REGS * 2] = {0};
      const ModbusVarValue& live = modbus.vars[entry->index];
      modbusEncodeRegisters(point, live.value, live.text, encoded);
      value = (uint16_t)((encoded[offset * 2] << 8) | encoded[offset * 2 + 1]);
      return true;
    }
    case MODBUS_MAP_SRC_NONE:
    default:
      value = 0;
      return true;
  }
}

#if MODBUS_SLAVE_REG_COUNT > 0
static uint16_t slaveBank[MODBUS_SLAVE_REG_COUNT];
static uint8_t slaveWritableMask[(MODBUS_SLAVE_REG_COUNT + 7) / 8];
#else
static uint16_t slaveBank[1];
static uint8_t slaveWritableMask[1];
#endif

static bool bankAddress(uint16_t address, uint16_t& offset) {
  if (address < MODBUS_SLAVE_ADDR_START) return false;
  const uint32_t index = (uint32_t)address - MODBUS_SLAVE_ADDR_START;
  if (index >= MODBUS_SLAVE_REG_COUNT) return false;
  offset = (uint16_t)index;
  return true;
}

static bool bankRange(uint16_t address, uint16_t count, uint16_t& offset) {
  if (count == 0 || !bankAddress(address, offset)) return false;
  return (uint32_t)offset + count <= MODBUS_SLAVE_REG_COUNT;
}

static bool bankWritable(uint16_t offset) {
  return (slaveWritableMask[offset >> 3] & (uint8_t)(1u << (offset & 7))) != 0;
}

static void bankSetWritable(uint16_t offset, bool writable) {
  const uint8_t bit = (uint8_t)(1u << (offset & 7));
  if (writable) slaveWritableMask[offset >> 3] |= bit;
  else slaveWritableMask[offset >> 3] &= (uint8_t)~bit;
}

static bool bankRead(uint16_t address, uint16_t count, uint16_t* out) {
  uint16_t offset = 0;
  if (!out || !bankRange(address, count, offset)) return false;
  for (uint16_t i = 0; i < count; i++) out[i] = slaveBank[offset + i];
  return true;
}

static bool bankWrite(uint16_t address, uint16_t count, const uint16_t* in) {
  uint16_t offset = 0;
  if (!in || !bankRange(address, count, offset)) return false;
  for (uint16_t i = 0; i < count; i++) slaveBank[offset + i] = in[i];
  return true;
}

static void emitSlaveRead(uint16_t start, uint16_t count, uint8_t function) {
#if VUESP_SCRIPT
  const uint32_t bankStart = MODBUS_SLAVE_ADDR_START;
  const uint32_t bankEnd = bankStart + MODBUS_SLAVE_REG_COUNT;
  const uint32_t lo = start > bankStart ? start : bankStart;
  const uint32_t hi = (uint32_t)start + count < bankEnd ? (uint32_t)start + count : bankEnd;
  if (hi > lo) bytecodeService.vm().emitEvent("modbus_slave_read", 3, (int)lo, (int)(hi - lo), (int)function);
#else
  (void)start;
  (void)count;
  (void)function;
#endif
}

static void emitSlaveWrite(uint16_t start, uint16_t count, uint8_t function) {
#if VUESP_SCRIPT
  const uint32_t bankStart = MODBUS_SLAVE_ADDR_START;
  const uint32_t bankEnd = bankStart + MODBUS_SLAVE_REG_COUNT;
  const uint32_t lo = start > bankStart ? start : bankStart;
  const uint32_t hi = (uint32_t)start + count < bankEnd ? (uint32_t)start + count : bankEnd;
  if (hi > lo) bytecodeService.vm().emitEvent("modbus_slave_write", 3, (int)lo, (int)(hi - lo), (int)function);
#else
  (void)start;
  (void)count;
  (void)function;
#endif
}

static bool readRegister(uint16_t index, uint16_t& value) {
  if (index < MODBUS_SLAVE_ADDR_START) return readSystemRegister(index, value);
  uint16_t offset = 0;
  if (!bankAddress(index, offset)) {
    value = 0;
    return true;
  }
  value = slaveBank[offset];
  return true;
}

static bool writeSystemRegister(uint16_t index, uint16_t value) {
  uint8_t offset = 0;
  const ModbusMapSystem* entry = findMapSystem(index, offset);
  if (!entry || !entry->access || offset >= entry->count) return false;

  switch (entry->source) {
    case MODBUS_MAP_SRC_DAC: {
      const uint16_t analogIndex = (uint16_t)entry->index + offset;
      if (analogIndex >= kModbusMapDacCount) return false;
      return modbusBoardWriteAnalog(kModbusMapDac[analogIndex].gpio, value);
    }
    case MODBUS_MAP_SRC_PORT: {
      uint16_t current = 0;
      if (!getValue(entry->index, current)) return false;
      setValue(entry->index, value);
      updatePort(entry->index, value);
      return true;
    }
    default:
      return false;
  }
}

static bool writeHolding(uint16_t index, uint16_t value) {
  if (index < MODBUS_SLAVE_ADDR_START) return writeSystemRegister(index, value);
  uint16_t offset = 0;
  if (!bankAddress(index, offset) || !bankWritable(offset)) return false;
  slaveBank[offset] = value;
  return true;
}

#if VUESP_SCRIPT
#if MODBUS_SLAVE_REG_COUNT > 0
static uint16_t bankScratch[MODBUS_SLAVE_REG_COUNT];
static uint8_t bankScratchBytes[MODBUS_SLAVE_REG_COUNT * 2];
static char bankScratchText[MODBUS_SLAVE_REG_COUNT * 2 + 1];
#else
static uint16_t bankScratch[1];
static uint8_t bankScratchBytes[2];
static char bankScratchText[3];
#endif

static bool bankParamNumber(const Value& value, double& out) {
  switch (value.type) {
    case VAL_INT:
      out = (double)value.intVal;
      return true;
    case VAL_UINT:
      out = (double)value.uintVal;
      return true;
    case VAL_FLOAT:
      out = (double)value.floatVal;
      return true;
    default:
      return false;
  }
}

static bool bankParamIndex(const Value& value, uint16_t& out) {
  double number = 0;
  if (!bankParamNumber(value, number) || number < 0 || number > 65535) return false;
  out = (uint16_t)number;
  return true;
}

static uint8_t bankTypeRegisters(uint8_t type) {
  switch (type) {
    case MODBUS_SLAVE_TYPE_U16:
    case MODBUS_SLAVE_TYPE_S16:
    case MODBUS_SLAVE_TYPE_BOOL:
      return 1;
    case MODBUS_SLAVE_TYPE_U32:
    case MODBUS_SLAVE_TYPE_S32:
    case MODBUS_SLAVE_TYPE_F32:
      return 2;
    default:
      return 0;
  }
}

static uint8_t bankTypePoint(uint8_t type) {
  switch (type) {
    case MODBUS_SLAVE_TYPE_U16:
      return MODBUS_TYPE_U16;
    case MODBUS_SLAVE_TYPE_S16:
      return MODBUS_TYPE_S16;
    case MODBUS_SLAVE_TYPE_U32:
      return MODBUS_TYPE_U32;
    case MODBUS_SLAVE_TYPE_S32:
      return MODBUS_TYPE_S32;
    case MODBUS_SLAVE_TYPE_F32:
      return MODBUS_TYPE_FLOAT32;
    case MODBUS_SLAVE_TYPE_BOOL:
      return MODBUS_TYPE_BOOL;
    default:
      return MODBUS_TYPE_U16;
  }
}

static void bankRegistersToBytes(const uint16_t* regs, uint8_t count) {
  for (uint8_t i = 0; i < count; i++) {
    bankScratchBytes[i * 2] = (uint8_t)(regs[i] >> 8);
    bankScratchBytes[i * 2 + 1] = (uint8_t)(regs[i] & 0xFF);
  }
}

static void bankBytesToRegisters(const uint8_t* bytes, uint8_t count, uint16_t* regs) {
  for (uint8_t i = 0; i < count; i++) {
    regs[i] = (uint16_t)(((uint16_t)bytes[i * 2] << 8) | bytes[i * 2 + 1]);
  }
}

static bool slaveReadHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  if (paramCount < 2 || paramCount > 3) return false;

  uint16_t address = 0;
  uint16_t count = 0;
  if (!bankParamIndex(params[0], address)) return false;
  double typeNumber = 0;
  if (!bankParamNumber(params[1], typeNumber) || typeNumber < 0 || typeNumber > 7) return false;
  const uint8_t type = (uint8_t)typeNumber;

  if (type == MODBUS_SLAVE_TYPE_STR || type == MODBUS_SLAVE_TYPE_RAW) {
    if (paramCount < 3 || !bankParamIndex(params[2], count) || count == 0 || count > 125) return false;
  } else {
    count = bankTypeRegisters(type);
    if (count == 0) return false;
    if (paramCount == 3) {
      uint16_t requested = 0;
      if (!bankParamIndex(params[2], requested) || requested != count) return false;
    }
  }

  if (!bankRead(address, count, bankScratch)) return false;
  bankRegistersToBytes(bankScratch, (uint8_t)count);

  if (type == MODBUS_SLAVE_TYPE_RAW) {
    result.type = VAL_ARRAY;
    result.arrayVal.data = bankScratchBytes;
    result.arrayVal.len = (uint8_t)(count * 2);
    return true;
  }

  if (type == MODBUS_SLAVE_TYPE_STR) {
    size_t out = 0;
    for (uint16_t i = 0; i < count && out + 1 < sizeof(bankScratchText); i++) {
      const uint8_t hi = (uint8_t)(bankScratch[i] >> 8);
      const uint8_t lo = (uint8_t)(bankScratch[i] & 0xFF);
      if (hi) bankScratchText[out++] = (char)hi;
      if (lo && out + 1 < sizeof(bankScratchText)) bankScratchText[out++] = (char)lo;
    }
    bankScratchText[out] = '\0';
    result.type = VAL_STRING;
    result.stringVal.data = bankScratchText;
    result.stringVal.len = (uint8_t)out;
    return true;
  }

  ModbusPoint point = {};
  point.type = bankTypePoint(type);
  point.registers = (uint8_t)count;
  point.scale = 1;
  point.offset = 0;
  char text[8] = {0};
  const double value = modbusDecodeRegisters(point, bankScratchBytes, (uint8_t)count, text, sizeof(text));

  switch (type) {
    case MODBUS_SLAVE_TYPE_S16:
    case MODBUS_SLAVE_TYPE_S32:
      result.type = VAL_INT;
      result.intVal = (int32_t)value;
      break;
    case MODBUS_SLAVE_TYPE_F32:
      result.type = VAL_FLOAT;
      result.floatVal = (float)value;
      break;
    default:
      result.type = VAL_UINT;
      result.uintVal = (uint32_t)value;
      break;
  }
  return true;
}

static bool slaveWriteHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  result.type = VAL_INT;
  result.intVal = 0;
  if (paramCount < 3 || paramCount > 4) return true;

  uint16_t address = 0;
  if (!bankParamIndex(params[0], address)) return true;
  double typeNumber = 0;
  if (!bankParamNumber(params[1], typeNumber) || typeNumber < 0 || typeNumber > 7) return true;
  const uint8_t type = (uint8_t)typeNumber;

  uint16_t count = 0;
  if (type == MODBUS_SLAVE_TYPE_STR || type == MODBUS_SLAVE_TYPE_RAW) {
    if (paramCount < 4 || !bankParamIndex(params[3], count) || count == 0 || count > 125) return true;
  } else {
    count = bankTypeRegisters(type);
    if (count == 0) return true;
    if (paramCount == 4) {
      uint16_t requested = 0;
      if (!bankParamIndex(params[3], requested) || requested != count) return true;
    }
  }

  if (type == MODBUS_SLAVE_TYPE_RAW) {
    if (params[2].type != VAL_ARRAY || params[2].arrayVal.len < count * 2) return true;
    bankBytesToRegisters(params[2].arrayVal.data, (uint8_t)count, bankScratch);
    result.intVal = bankWrite(address, count, bankScratch) ? 1 : 0;
    return true;
  }

  if (type == MODBUS_SLAVE_TYPE_STR) {
    if (params[2].type != VAL_STRING) return true;
    const char* text = params[2].stringVal.data;
    const uint8_t len = params[2].stringVal.len;
    for (uint16_t i = 0; i < count; i++) {
      const uint8_t hi = i * 2 < len ? (uint8_t)text[i * 2] : 0;
      const uint8_t lo = i * 2 + 1 < len ? (uint8_t)text[i * 2 + 1] : 0;
      bankScratch[i] = (uint16_t)((hi << 8) | lo);
    }
    result.intVal = bankWrite(address, count, bankScratch) ? 1 : 0;
    return true;
  }

  double number = 0;
  if (!bankParamNumber(params[2], number)) return true;
  ModbusPoint point = {};
  point.type = bankTypePoint(type);
  point.registers = (uint8_t)count;
  point.scale = 1;
  point.offset = 0;
  modbusEncodeRegisters(point, number, nullptr, bankScratchBytes);
  bankBytesToRegisters(bankScratchBytes, (uint8_t)count, bankScratch);
  result.intVal = bankWrite(address, count, bankScratch) ? 1 : 0;
  return true;
}

static bool slaveWritableHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  result.type = VAL_INT;
  result.intVal = 0;
  if (paramCount < 2 || paramCount > 3) return true;

  uint16_t address = 0;
  uint16_t count = 0;
  if (!bankParamIndex(params[0], address) || !bankParamIndex(params[1], count)) return true;
  uint16_t offset = 0;
  if (!bankRange(address, count, offset)) return true;

  bool writable = true;
  if (paramCount == 3) {
    double enabled = 0;
    if (!bankParamNumber(params[2], enabled)) return true;
    writable = enabled != 0;
  }

  for (uint16_t i = 0; i < count; i++) bankSetWritable((uint16_t)(offset + i), writable);
  result.intVal = 1;
  return true;
}
#endif

static void loopLocalSources(uint32_t now) {
  static uint32_t lastLocal = 0;
  if ((uint32_t)(now - lastLocal) < 1000) return;
  lastLocal = now;

  for (uint8_t i = 0; i < modbusProfile.varCount; i++) {
    const ModbusVar& variable = modbusProfile.vars[i];
    if (!variable.source[0]) continue;

    double value = 0;
    uint8_t quality = MODBUS_Q_DISABLED;
    char text[16] = {0};
    modbusReadVarSource(i, value, text, sizeof(text), quality);
    modbusUpdateVarValue(i, value, text[0] ? text : nullptr, quality);
  }
}

bool modbusTransmit(const uint8_t* data, size_t len) {
  if (!uartStarted) return false;
  if (!data || len == 0 || len > MODBUS_MAX_FRAME) return false;
  if (modbus.dePin >= 0) digitalWrite((uint8_t)modbus.dePin, HIGH);
  Serial1.write(data, len);
  Serial1.flush();
  if (modbus.dePin >= 0) digitalWrite((uint8_t)modbus.dePin, LOW);
  return true;
}

static void sendFrame(uint8_t address, const uint8_t* data, size_t len) {
  if (address == 0) return;
  modbusTransmit(data, len);
}

static void sendException(uint8_t address, uint8_t function, uint8_t code) {
  modbus.errors++;
  modbus.lastError = (code == MODBUS_EX_ILLEGAL_FUNCTION)
                         ? MODBUS_ERR_FUNCTION
                         : (code == MODBUS_EX_ILLEGAL_ADDRESS ? MODBUS_ERR_RANGE : MODBUS_ERR_FRAME);

  if (address == 0) return;

  uint8_t out[5] = {address, (uint8_t)(function | 0x80), code, 0, 0};
  modbusAppendCrc(out, 3);
  sendFrame(address, out, sizeof(out));
}

static void processReadBits(uint8_t address, uint8_t function, const uint8_t* frame, size_t len, bool coils) {
  if (len != 8) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t start = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t count = (uint16_t)((frame[4] << 8) | frame[5]);
  const uint16_t total = coils ? MODBUS_COIL_COUNT : MODBUS_DISCRETE_COUNT;

  if (count < 1 || count > 2000) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if ((uint32_t)start + count > total) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  const uint8_t bytes = (uint8_t)((count + 7) / 8);
  uint8_t out[MODBUS_MAX_FRAME];
  out[0] = address;
  out[1] = function;
  out[2] = bytes;
  memset(out + 3, 0, bytes);

  for (uint16_t i = 0; i < count; i++) {
    const int value = coils ? readCoil((uint16_t)(start + i)) : readDiscrete((uint16_t)(start + i));
    if (value < 0) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
    if (value) out[3 + (i / 8)] |= (uint8_t)(1u << (i % 8));
  }

  modbusAppendCrc(out, (size_t)3 + bytes);
  sendFrame(address, out, (size_t)3 + bytes + 2);
}

static void processReadRegisters(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len != 8) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t start = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t count = (uint16_t)((frame[4] << 8) | frame[5]);

  if (count < 1 || count > 125) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if ((uint32_t)start + count > MODBUS_REG_COUNT) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  uint8_t out[MODBUS_MAX_FRAME];
  out[0] = address;
  out[1] = function;
  out[2] = (uint8_t)(count * 2);

  for (uint16_t i = 0; i < count; i++) {
    uint16_t value = 0;
    if (!readRegister((uint16_t)(start + i), value)) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
    out[3 + i * 2] = (uint8_t)(value >> 8);
    out[4 + i * 2] = (uint8_t)(value & 0xFF);
  }

  modbusAppendCrc(out, (size_t)3 + count * 2);
  sendFrame(address, out, (size_t)3 + count * 2 + 2);
  emitSlaveRead(start, count, function);
}

static void processWriteSingleCoil(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len != 8) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t index = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t value = (uint16_t)((frame[4] << 8) | frame[5]);

  if (value != 0xFF00 && value != 0x0000) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if (!writeCoil(index, value == 0xFF00)) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  sendFrame(address, frame, len);
}

static void processWriteMultipleCoils(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len < 9) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t start = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t count = (uint16_t)((frame[4] << 8) | frame[5]);
  const uint8_t bytes = frame[6];

  if (count < 1 || count > MODBUS_COIL_COUNT) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if (bytes != (uint8_t)((count + 7) / 8) || len != (size_t)9 + bytes) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if ((uint32_t)start + count > MODBUS_COIL_COUNT) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  for (uint16_t i = 0; i < count; i++) {
    const bool on = (frame[7 + (i / 8)] & (uint8_t)(1u << (i % 8))) != 0;
    if (!writeCoil((uint16_t)(start + i), on)) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
  }

  uint8_t out[8] = {address, function, frame[2], frame[3], frame[4], frame[5], 0, 0};
  modbusAppendCrc(out, 6);
  sendFrame(address, out, sizeof(out));
}

static void processWriteSingleRegister(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len != 8) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t index = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t value = (uint16_t)((frame[4] << 8) | frame[5]);

  if (index >= MODBUS_REG_COUNT) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }
  if (!writeHolding(index, value)) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  sendFrame(address, frame, len);
  emitSlaveWrite(index, 1, function);
}

static void processWriteMultipleRegisters(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len < 11) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t start = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t count = (uint16_t)((frame[4] << 8) | frame[5]);
  const uint8_t bytes = frame[6];

  if (count < 1 || count > 123) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if (bytes != (uint8_t)(count * 2) || len != (size_t)9 + bytes) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if ((uint32_t)start + count > MODBUS_REG_COUNT) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  // Validate the whole range before writing. A rejected range must not leave
  // half of the registers updated.
  for (uint16_t i = 0; i < count; i++) {
    const uint16_t current = (uint16_t)(start + i);
    if (current < MODBUS_SLAVE_ADDR_START) {
      uint8_t systemOffset = 0;
      const ModbusMapSystem* systemEntry = findMapSystem(current, systemOffset);
      if (!systemEntry || !systemEntry->access) {
        sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
        return;
      }
      continue;
    }

    uint16_t offset = 0;
    if (!bankAddress(current, offset) || !bankWritable(offset)) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
  }

  for (uint16_t i = 0; i < count; i++) {
    const uint16_t value = (uint16_t)((frame[7 + i * 2] << 8) | frame[8 + i * 2]);
    if (!writeHolding((uint16_t)(start + i), value)) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
  }

  uint8_t out[8] = {address, function, frame[2], frame[3], frame[4], frame[5], 0, 0};
  modbusAppendCrc(out, 6);
  sendFrame(address, out, sizeof(out));
  emitSlaveWrite(start, count, function);
}

static void processFrame(const uint8_t* frame, size_t len) {
  if (len < 4 || len > MODBUS_MAX_FRAME) {
    modbus.errors++;
    modbus.lastError = MODBUS_ERR_FRAME;
    return;
  }

  if (!frameCrcOk(frame, len)) {
    modbus.errors++;
    modbus.lastError = MODBUS_ERR_CRC;
    return;
  }

  const uint8_t address = frame[0];
  if (address != modbus.address && address != 0) return;

  const uint8_t function = frame[1];
  modbus.requests++;
  modbus.lastAddress = address;
  modbus.lastFunction = function;
  modbus.lastError = MODBUS_ERR_NONE;

  if (address == 0 && function >= 0x01 && function <= 0x04) return;

  switch (function) {
    case 0x01:
      processReadBits(address, function, frame, len, true);
      return;
    case 0x02:
      processReadBits(address, function, frame, len, false);
      return;
    case 0x03:
    case 0x04:
      processReadRegisters(address, function, frame, len);
      return;
    case 0x05:
      processWriteSingleCoil(address, function, frame, len);
      return;
    case 0x06:
      processWriteSingleRegister(address, function, frame, len);
      return;
    case 0x10:
      processWriteMultipleRegisters(address, function, frame, len);
      return;
    case 0x0F:
      processWriteMultipleCoils(address, function, frame, len);
      return;
    default:
      sendException(address, function, MODBUS_EX_ILLEGAL_FUNCTION);
      return;
  }
}

static void sendModbus() {
  if (wsClientCount() > 0) wsSendAll((uint8_t*)&modbus, sizeof(modbus));
}

static void saveConfig() {
  modbus.key = KEY_MODBUS;
  const TConfigStatus status = configStore.write("modbus", &modbus, sizeof(modbus), CONFIG_MODBUS_VERSION);
#if VUESP_LOG_LEVEL >= 1
  if (status != TConfigStatus::Ok) {
    Serial.printf("[config] modbus write: %d\n", (int)status);
  }
#endif
}

static void stopUart() {
  if (uartStarted) {
    Serial1.end();
    uartStarted = false;
  }
  if (modbus.dePin >= 0) {
    pinMode((uint8_t)modbus.dePin, OUTPUT);
    digitalWrite((uint8_t)modbus.dePin, LOW);
  }
  rxLen = 0;
}

static void startUart() {
  stopUart();
#if defined(ARDUINO_ARCH_ESP32)
  if (modbus.dePin >= 0) {
    pinMode((uint8_t)modbus.dePin, OUTPUT);
    digitalWrite((uint8_t)modbus.dePin, LOW);
  }

  uint32_t config = SERIAL_8N1;
  if (modbus.parity == MODBUS_PARITY_EVEN) {
    config = (modbus.stopBits == 2) ? SERIAL_8E2 : SERIAL_8E1;
  } else if (modbus.parity == MODBUS_PARITY_ODD) {
    config = (modbus.stopBits == 2) ? SERIAL_8O2 : SERIAL_8O1;
  } else if (modbus.stopBits == 2) {
    config = SERIAL_8N2;
  }

  Serial1.begin(modbus.baud, config, modbus.rxPin, modbus.txPin);
  uartStarted = true;
#endif
}

static void applyConfig() {
  if (modbus.dataBits != MODBUS_DATA_BITS) modbus.dataBits = MODBUS_DATA_BITS;
  if (modbus.parity > MODBUS_PARITY_ODD) modbus.parity = MODBUS_PARITY_NONE;
  if (modbus.stopBits != 1 && modbus.stopBits != 2) modbus.stopBits = 1;
  if (modbus.txPin > 48) modbus.txPin = MODBUS_DEFAULT_TX_PIN;
  if (modbus.rxPin > 48) modbus.rxPin = MODBUS_DEFAULT_RX_PIN;
  if (modbus.dePin < -1 || modbus.dePin > 48) modbus.dePin = MODBUS_DEFAULT_DE_PIN;

  if (modbus.role == MODBUS_ROLE_SLAVE) {
    if (modbus.address < 1 || modbus.address > 247) modbus.address = MODBUS_DEFAULT_ADDRESS;
    if (modbus.baud != 4800 && modbus.baud != 9600 && modbus.baud != 19200) modbus.baud = MODBUS_DEFAULT_BAUD;
    startUart();
#if defined(ARDUINO_ARCH_ESP32)
    modbus.status = 1;
#else
    modbus.status = 0;
#endif
  } else if (modbus.role == MODBUS_ROLE_MASTER) {
    if (modbus.baud != 4800 && modbus.baud != 9600 && modbus.baud != 19200) modbus.baud = MODBUS_DEFAULT_BAUD;
    resetMaster();
    startUart();
#if defined(ARDUINO_ARCH_ESP32)
    modbus.status = 1;
#else
    modbus.status = 0;
#endif
  } else {
    stopUart();
    modbus.status = 0;
  }
}

static void handleCommand() {
  if (!tasks[KEY_MODBUS]) return;
  tasks[KEY_MODBUS] = 0;

  if (modbus.command == CMD_SAVE) {
    if (modbus.role > MODBUS_ROLE_MASTER) modbus.role = MODBUS_ROLE_OFF;
    applyConfig();
    saveConfig();
  } else if (modbus.command == CMD_SET) {
    if (modbus.role > MODBUS_ROLE_MASTER) modbus.role = MODBUS_ROLE_OFF;
    applyConfig();
  } else if (modbus.command == CMD_WRITE) {
    if (modbus.role == MODBUS_ROLE_MASTER) {
      // 1 = queued, 0 = point missing or not writable. Visible in MODBUS.
      modbus.ok = masterQueueWrite(modbus.point, modbus.value, modbus.text) ? 1 : 0;
    }
  }

  modbus.command = 0;
  sendModbus();
}

void setupFirstModbus() {
  if (!loadModbusProfile(modbusProfile)) {
    defaultModbusProfile(modbusProfile);
  }

  const TConfigStatus status = configStore.read("modbus", &modbus, sizeof(modbus), CONFIG_MODBUS_VERSION);
  if (status == TConfigStatus::Ok) {
    modbus.key = KEY_MODBUS;
    modbus.command = 0;
    modbus.status = 0;
    modbus.lastFunction = 0;
    modbus.lastAddress = 0;
    modbus.lastError = MODBUS_ERR_NONE;
    modbus.requests = 0;
    modbus.errors = 0;
  } else {
    modbus = {KEY_MODBUS, 0, MODBUS_DEFAULT_ROLE, MODBUS_DEFAULT_ADDRESS, MODBUS_DEFAULT_BAUD,
              MODBUS_DATA_BITS, MODBUS_PARITY_NONE, 1, MODBUS_DEFAULT_TX_PIN, MODBUS_DEFAULT_RX_PIN,
              MODBUS_DEFAULT_DE_PIN, 0, 0, 0, 0, 0, 0, 0, {0, 0, 0}, 0};
  }

  if (modbus.role > MODBUS_ROLE_MASTER) modbus.role = MODBUS_ROLE_OFF;
}

void setupModbus() {
  modbus.key = KEY_MODBUS;
  modbus.command = 0;
  setupRaw();
  registerMasterFunctions();
#if VUESP_SCRIPT
  bytecodeService.vm().registerFunction(9, slaveReadHandler);
  bytecodeService.vm().registerFunction(10, slaveWriteHandler);
  bytecodeService.vm().registerFunction(11, slaveWritableHandler);
#endif
  applyConfig();
  resetMaster();
}

void onWsEventModbus(void* arg, uint8_t* data, size_t len, uint32_t clientId, uint8_t task) {
  if (!arg || !data || task != KEY_MODBUS) return;

  AwsFrameInfo* info = (AwsFrameInfo*)arg;
  if (info->len != sizeof(modbus)) return;

  Modbus incoming;
  memcpy(&incoming, data, sizeof(incoming));
  incoming.key = KEY_MODBUS;

  // GET is a request with a full-size zeroed payload. Write carries only the
  // write fields; everything else must keep the current runtime state.
  if (incoming.command == CMD_SET || incoming.command == CMD_SAVE) {
    modbus.role = incoming.role;
    modbus.address = incoming.address;
    modbus.baud = incoming.baud;
    modbus.dataBits = incoming.dataBits;
    modbus.parity = incoming.parity;
    modbus.stopBits = incoming.stopBits;
    modbus.txPin = incoming.txPin;
    modbus.rxPin = incoming.rxPin;
    modbus.dePin = incoming.dePin;
    modbus.command = incoming.command;
  } else if (incoming.command == CMD_WRITE) {
    modbus.point = incoming.point;
    modbus.value = incoming.value;
    memcpy(modbus.text, incoming.text, sizeof(modbus.text));
    modbus.command = CMD_WRITE;
  }

  tasks[KEY_MODBUS] = 1;
}

static void sendProfile() {
  if (wsClientCount() > 0) wsSendAll((uint8_t*)&modbusProfile, sizeof(modbusProfile));
}

static void handleProfileCommand() {
  if (!tasks[KEY_MODBUSPROFILE]) return;
  tasks[KEY_MODBUSPROFILE] = 0;

  if (incomingProfile &&
      (incomingProfile->command == CMD_SET || incomingProfile->command == CMD_SAVE)) {
    if (validateModbusProfile(*incomingProfile)) {
      modbusProfile = *incomingProfile;
      modbus.varCount = modbusProfile.varCount;
      resetMaster();
      if (incomingProfile->command == CMD_SAVE) saveModbusProfile(modbusProfile);
    }
  }

  if (incomingProfile) {
    delete incomingProfile;
    incomingProfile = nullptr;
  }
  modbusProfile.command = 0;
  sendProfile();
}

void onWsEventModbusProfile(void* arg, uint8_t* data, size_t len, uint32_t clientId, uint8_t task) {
  if (!arg || !data || task != KEY_MODBUSPROFILE) return;

  AwsFrameInfo* info = (AwsFrameInfo*)arg;
  if (info->len != sizeof(ModbusProfile)) return;

  uint8_t* buffer = modbusProfileBuffer();
  if (!buffer) return;
  if (data != buffer) {
    memcpy(buffer, data, sizeof(ModbusProfile));
  }
  incomingProfile->key = KEY_MODBUSPROFILE;
  tasks[KEY_MODBUSPROFILE] = 1;
}

void loopModbus(uint32_t now) {
  handleProfileCommand();
  handleCommand();
  loopLocalSources(now);
  loopRaw(now);

  if (modbus.role == MODBUS_ROLE_SLAVE && uartStarted) {
    while (Serial1.available() > 0) {
      const int value = Serial1.read();
      if (value < 0) break;

      if (rxLen < MODBUS_MAX_FRAME) {
        rxFrame[rxLen++] = (uint8_t)value;
      } else {
        rxLen = 0;
        modbus.errors++;
        modbus.lastError = MODBUS_ERR_FRAME;
      }
      lastByte = now;
    }

    if (rxLen > 0 && (uint32_t)(now - lastByte) >= MODBUS_FRAME_GAP_MS) {
      processFrame(rxFrame, rxLen);
      rxLen = 0;
    }
  } else if (modbus.role == MODBUS_ROLE_MASTER && uartStarted && !rawBusy()) {
    loopMaster(now);
  }

  if (wsClientCount() > 0 && (statusDirty || (uint32_t)(now - lastStatus) >= 5000)) {
    lastStatus = now;
    statusDirty = false;
    sendModbus();
  }
}
