#include "./gpioInternal.h"

#include "../generated/gpioConfig.h"
#include "../webserver/ws.h"

// Future OneWire expansion: keep temperature in ds(), but add a driver
// registry by family code for other devices (DS2438 humidity, DS2408/DS2413
// PIO, DS2450 ADC). Planned API: ow(id, field) / owSet(id, field, value).
// See DOCS.md and the OneWire discussion in the workspace.

struct OneWireBus {
  OneWire* wire;
  uint8_t gpio;
};

static OneWireBus oneWireBuses[MAX_ONEWIRE_BUSES];
static uint8_t oneWireCount = 0;
uint16_t dallasCount = 0;

static uint32_t lastTimeDallas = 0;

void clearOneWireBuses() {
  for (uint8_t i = 0; i < oneWireCount; i++) {
    delete oneWireBuses[i].wire;
    oneWireBuses[i].wire = nullptr;
  }
  oneWireCount = 0;
  dallasCount = 0;
}

bool addOneWireBus(uint8_t gpio) {
  if (oneWireCount >= MAX_ONEWIRE_BUSES) return false;
  oneWireBuses[oneWireCount].wire = new OneWire(gpio);
  oneWireBuses[oneWireCount].gpio = gpio;
  oneWireCount++;
  return true;
}

static float readTemperature(OneWire* wire, const uint8_t address[8]) {
  if (!wire || !wire->reset()) return -127.0f;

  wire->select(address);
  wire->write(0xBE);
  uint8_t data[9];
  for (uint8_t i = 0; i < sizeof(data); i++) {
    data[i] = (uint8_t)wire->read();
  }
  if (OneWire::crc8(data, 8) != data[8]) return -127.0f;

  const int16_t raw = (int16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));

  wire->reset();
  wire->select(address);
  wire->write(0x44, 1);

  // DS18S20 reports 0.5 C steps; DS18B20/DS1822/DS1825 use 1/16 C.
  if (address[0] == 0x10) return (float)raw * 0.5f;
  return (float)raw / 16.0f;
}

static void findDallas() {
  if (oneWireCount == 0) {
    dallasCount = 0;
    return;
  }

  uint16_t index = 0;
  Dallas packet = {KEY_DALLAS};
  for (uint8_t bus = 0; bus < oneWireCount; bus++) {
    OneWire* wire = oneWireBuses[bus].wire;
    if (!wire) continue;
    while (wire->search(packet.address) == 1) {
      packet.index = index > 255 ? 255 : (uint8_t)index;
      packet.gpio = oneWireBuses[bus].gpio;
      packet.temp = readTemperature(wire, packet.address);
      wsSendAll((uint8_t*)&packet, sizeof(packet));
      index++;
    }
  }
  dallasCount = index;
}

static int8_t hexNibble(uint8_t value) {
  if (value >= '0' && value <= '9') return (int8_t)(value - '0');
  if (value >= 'a' && value <= 'f') return (int8_t)(value - 'a' + 10);
  if (value >= 'A' && value <= 'F') return (int8_t)(value - 'A' + 10);
  return -1;
}

static bool parseDallasAddress(const uint8_t* text, uint8_t len, uint8_t out[8]) {
  if (!text || len != 16) return false;
  for (uint8_t i = 0; i < 8; i++) {
    const int8_t hi = hexNibble(text[i * 2]);
    const int8_t lo = hexNibble(text[i * 2 + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = (uint8_t)((hi << 4) | lo);
  }
  return true;
}

static float readDallasByAddress(const uint8_t address[8]) {
  for (uint8_t bus = 0; bus < oneWireCount; bus++) {
    const float value = readTemperature(oneWireBuses[bus].wire, address);
    if (value != -127.0f) return value;
  }
  return -127.0f;
}

static float readDallasByIndex(uint16_t target) {
  uint16_t index = 0;
  for (uint8_t bus = 0; bus < oneWireCount; bus++) {
    OneWire* wire = oneWireBuses[bus].wire;
    if (!wire) continue;
    uint8_t address[8];
    while (wire->search(address) == 1) {
      if (index == target) {
        const float value = readTemperature(wire, address);
        wire->reset_search();
        return value;
      }
      index++;
    }
  }
  return -127.0f;
}

void processDallas(uint32_t now) {
  if (now - lastTimeDallas > 10000) {
    lastTimeDallas = now;
    if (oneWireCount) findDallas();
  }
}

#if VUESP_SCRIPT
bool dsHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  float value = -127.0f;
  if (paramCount >= 1) {
    if (params[0].type == VAL_STRING) {
      uint8_t address[8];
      if (parseDallasAddress((const uint8_t*)params[0].stringVal.data,
                             params[0].stringVal.len, address)) {
        value = readDallasByAddress(address);
      }
    } else if (params[0].type == VAL_UINT) {
      value = readDallasByIndex((uint16_t)params[0].uintVal);
    } else if (params[0].type == VAL_INT && params[0].intVal >= 0) {
      value = readDallasByIndex((uint16_t)params[0].intVal);
    }
  }
  result.type = VAL_FLOAT;
  result.floatVal = value;
  return true;
}

bool dsCountHandler(uint8_t, const Value*, Value& result, void*) {
  result.type = VAL_UINT;
  result.uintVal = dallasCount;
  return true;
}
#endif
