#include "./modbus_internal.h"

#include "../device/device.h"
#include "../generated/modbusMap.h"
#include "../gpio/gpio.h"
#include "../init/init.h"
#include "./modbus_bank.h"

// Optional board hooks. The template returns "no board data"; a device
// project can override them in its own .cpp to expose PCF8574/relay inputs
// and outputs without forking the Modbus module.
__attribute__((weak)) bool modbusBoardReadInput(uint16_t) { return false; }
__attribute__((weak)) bool modbusBoardReadOutput(uint16_t) { return false; }
__attribute__((weak)) bool modbusBoardWriteOutput(uint16_t, bool) { return false; }
__attribute__((weak)) bool modbusBoardReadInputRaw(uint16_t index) { return modbusBoardReadInput(index); }
__attribute__((weak)) bool modbusBoardReadOutputRaw(uint16_t index) { return modbusBoardReadOutput(index); }
__attribute__((weak)) bool modbusBoardWriteAnalog(uint8_t, uint16_t) { return false; }

uint16_t modbusCoilCount() { return kModbusMapHardware.coils; }

uint16_t modbusDiscreteCount() { return kModbusMapHardware.discretes; }

static uint16_t baudIndex() {
  if (modbus.baud == 4800) return 0;
  if (modbus.baud == 19200) return 2;
  return 1;
}

int modbusReadCoil(uint16_t index) {
  if (index >= modbusCoilCount()) return -1;
  bool on = modbusBoardReadOutput(index);
  if (kModbusMapHardware.coilInvert) on = !on;
  return on ? 1 : 0;
}

int modbusReadDiscrete(uint16_t index) {
  if (index >= modbusDiscreteCount()) return -1;
  bool on = modbusBoardReadInput(index);
  if (kModbusMapHardware.discreteInvert) on = !on;
  return on ? 1 : 0;
}

bool modbusWriteCoil(uint16_t index, bool on) {
  if (index >= modbusCoilCount()) return false;
  if (kModbusMapHardware.coilInvert) on = !on;
  return modbusBoardWriteOutput(index, on);
}

static uint16_t mapMask(bool coils) {
  const uint16_t count = coils ? modbusCoilCount() : modbusDiscreteCount();
  uint16_t mask = 0;
  for (uint16_t i = 0; i < count && i < 16; i++) {
    const int value = coils ? modbusReadCoil(i) : modbusReadDiscrete(i);
    if (value > 0) mask |= (uint16_t)(1u << i);
  }
  return mask;
}

static uint16_t mapMaskRaw(bool coils) {
  const uint16_t count = coils ? modbusCoilCount() : modbusDiscreteCount();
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

bool readSystemRegister(uint16_t index, uint16_t& value) {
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
    case MODBUS_MAP_SRC_NONE:
    default:
      value = 0;
      return true;
  }
}

bool writeSystemRegister(uint16_t index, uint16_t value) {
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

bool modbusReadHolding(uint16_t index, uint16_t& value) {
  if (index < MODBUS_BANK_START) return readSystemRegister(index, value);
  uint16_t cell = 0;
  if (!mbBankRead(index, 1, &cell)) {
    value = 0;
    return true;
  }
  value = cell;
  return true;
}

bool modbusWriteHolding(uint16_t index, uint16_t value) {
  if (index < MODBUS_BANK_START) return writeSystemRegister(index, value);
  if (!mbBankWritable(index)) return false;
  return mbBankWrite(index, 1, &value);
}

bool modbusHoldingWritable(uint16_t index) {
  if (index < MODBUS_BANK_START) {
    uint8_t offset = 0;
    const ModbusMapSystem* entry = findMapSystem(index, offset);
    return entry && entry->access;
  }
  return mbBankWritable(index);
}
