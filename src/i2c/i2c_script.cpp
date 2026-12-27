#include "./i2c_script.h"

#include "../const/features.h"

#if VUESP_SCRIPT

#include <math.h>

#include "../runner/bytecode/BytecodeService.h"
#include "../runner/runnerTypes.h"
#include "./i2c_bus.h"
#include "./i2c_parse.h"

namespace {

uint8_t scanBuffer[64];
uint8_t readBuffer[kI2cMaxTransfer];

bool valueToInt(const Value& value, int32_t& out) {
  switch (value.type) {
    case VAL_INT:
      out = value.intVal;
      return true;
    case VAL_UINT:
      if (value.uintVal > 0x7FFFFFFFu) return false;
      out = (int32_t)value.uintVal;
      return true;
    case VAL_FLOAT: {
      const float number = value.floatVal;
      if (isnan(number) || isinf(number)) return false;
      if ((double)number < -2147483648.0 || (double)number > 2147483647.0) {
        return false;
      }
      out = (int32_t)number;
      return true;
    }
    default:
      return false;
  }
}

bool parseAddressArg(const Value& value, uint8_t& address) {
  int32_t number = 0;
  if (!valueToInt(value, number) || number < 0 || number > 255) return false;
  if (!i2cAddressValid((uint8_t)number)) return false;
  address = (uint8_t)number;
  return true;
}

bool i2cScanHandler(uint8_t paramCount, const Value* params, Value& result,
                    void*) {
  (void)params;
  result.type = VAL_ARRAY;
  result.arrayVal.data = scanBuffer;
  result.arrayVal.len = 0;
  if (paramCount != 0) return true;

  uint8_t count = 0;
  uint32_t elapsedMs = 0;
  if (!i2cScanBus(scanBuffer, sizeof(scanBuffer), count, elapsedMs)) {
    return true;
  }
  result.arrayVal.len = count;
  return true;
}

bool i2cReadHandler(uint8_t paramCount, const Value* params, Value& result,
                    void*) {
  result.type = VAL_ARRAY;
  result.arrayVal.data = readBuffer;
  result.arrayVal.len = 0;
  if (paramCount < 2 || paramCount > 3) return true;

  uint8_t address = 0;
  if (!parseAddressArg(params[0], address)) return true;

  int32_t registerNumber = 0;
  if (!valueToInt(params[1], registerNumber) || registerNumber < -1 ||
      registerNumber > 255) {
    return true;
  }

  uint32_t count = 1;
  if (paramCount == 3) {
    int32_t requested = 0;
    if (!valueToInt(params[2], requested) || requested < 1 ||
        requested > kI2cMaxTransfer) {
      return true;
    }
    count = (uint32_t)requested;
  }

  const TI2cStatus status =
      registerNumber < 0
          ? i2cReadBytes(address, readBuffer, (uint8_t)count)
          : i2cReadRegister(address, (uint8_t)registerNumber, readBuffer,
                            (uint8_t)count);
  if (status == TI2cStatus::Ok) result.arrayVal.len = (uint8_t)count;
  return true;
}

bool i2cWriteHandler(uint8_t paramCount, const Value* params, Value& result,
                     void*) {
  result.type = VAL_INT;
  result.intVal = 0;
  if (paramCount < 2 || paramCount > 3) return true;

  uint8_t address = 0;
  if (!parseAddressArg(params[0], address)) return true;

  int32_t registerNumber = -1;
  uint8_t valueIndex = 1;
  if (paramCount == 3) {
    if (!valueToInt(params[1], registerNumber) || registerNumber < -1 ||
        registerNumber > 255) {
      return true;
    }
    valueIndex = 2;
  }

  const Value& payload = params[valueIndex];
  uint8_t single = 0;
  const uint8_t* data = nullptr;
  uint8_t len = 0;
  if (payload.type == VAL_ARRAY) {
    if (!payload.arrayVal.data || payload.arrayVal.len < 1 ||
        payload.arrayVal.len > kI2cMaxTransfer) {
      return true;
    }
    data = payload.arrayVal.data;
    len = payload.arrayVal.len;
  } else {
    int32_t number = 0;
    if (!valueToInt(payload, number) || number < 0 || number > 255) {
      return true;
    }
    single = (uint8_t)number;
    data = &single;
    len = 1;
  }

  const TI2cStatus status =
      registerNumber < 0
          ? i2cWriteBytes(address, data, len)
          : i2cWriteRegister(address, (uint8_t)registerNumber, data, len);
  result.intVal = status == TI2cStatus::Ok ? 1 : 0;
  return true;
}

}  // namespace

void setupI2cScript() {
  bytecodeService.vm().registerFunction(23, i2cScanHandler);
  bytecodeService.vm().registerFunction(24, i2cReadHandler);
  bytecodeService.vm().registerFunction(25, i2cWriteHandler);
}

#endif
