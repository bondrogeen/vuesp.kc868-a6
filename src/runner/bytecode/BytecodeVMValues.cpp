#include "./BytecodeVM.h"

#include <stdio.h>
#include <string.h>

namespace vuesp {
namespace bytecode {

// Value stack access.
bool BytecodeVM::pushValue(Context& ctx, const Value& value) {
  if (ctx.sp >= ctx.stackSize) {
    setError(VmError::STACK, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }
  _stack[ctx.stackBase + ctx.sp] = value;
  ctx.sp++;
  return true;
}

bool BytecodeVM::popValue(Context& ctx, Value& value) {
  if (ctx.sp == 0) {
    setError(VmError::STACK, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }
  ctx.sp--;
  value = _stack[ctx.stackBase + ctx.sp];
  return true;
}

// Value construction and conversion.
Value BytecodeVM::makeInt(int32_t value) const {
  Value result;
  result.type = VAL_INT;
  result.intVal = value;
  return result;
}

Value BytecodeVM::makeUint(uint32_t value) const {
  Value result;
  result.type = VAL_UINT;
  result.uintVal = value;
  return result;
}

Value BytecodeVM::makeFloat(float value) const {
  Value result;
  result.type = VAL_FLOAT;
  result.floatVal = value;
  return result;
}

Value BytecodeVM::makeString(const char* data, uint16_t len) const {
  Value result;
  result.type = VAL_STRING;
  result.stringVal.data = data;
  result.stringVal.len = (uint8_t)(len > 255 ? 255 : len);
  return result;
}

Value BytecodeVM::makeArray(const uint8_t* data, uint8_t len) const {
  Value result;
  result.type = VAL_ARRAY;
  result.arrayVal.data = data;
  result.arrayVal.len = len;
  return result;
}

Value BytecodeVM::makeNone() const {
  Value result;
  result.type = VAL_NONE;
  result.intVal = 0;
  return result;
}

bool BytecodeVM::valueToBool(const Value& value) const {
  switch (value.type) {
    case VAL_INT:
      return value.intVal != 0;
    case VAL_UINT:
      return value.uintVal != 0;
    case VAL_FLOAT:
      return value.floatVal != 0.0f;
    case VAL_STRING:
      return value.stringVal.len > 0;
    case VAL_ARRAY:
      return value.arrayVal.len > 0;
    default:
      return false;
  }
}

int32_t BytecodeVM::valueToInt(const Value& value) const {
  switch (value.type) {
    case VAL_INT:
      return value.intVal;
    case VAL_UINT:
      return (int32_t)value.uintVal;
    case VAL_FLOAT:
      return (int32_t)value.floatVal;
    case VAL_STRING:
      return value.stringVal.len ? (int32_t)(uint8_t)value.stringVal.data[0] : 0;
    case VAL_ARRAY:
      return value.arrayVal.len;
    default:
      return 0;
  }
}

uint32_t BytecodeVM::valueToUint(const Value& value) const {
  return (uint32_t)valueToInt(value);
}

float BytecodeVM::valueToFloat(const Value& value) const {
  switch (value.type) {
    case VAL_FLOAT:
      return value.floatVal;
    case VAL_INT:
      return (float)value.intVal;
    case VAL_UINT:
      return (float)value.uintVal;
    default:
      return (float)valueToInt(value);
  }
}

// Scratch memory used for temporary strings and formatted values.
bool BytecodeVM::hasScratchReferences() const {
  const uintptr_t scratchBegin = reinterpret_cast<uintptr_t>(_scratch);
  const uintptr_t scratchEnd = scratchBegin + kScratchBytes;
  for (uint8_t c = 0; c < kMaxContexts; c++) {
    const Context& ctx = _contexts[c];
    if (!ctx.active) continue;
    for (uint16_t i = 0; i < ctx.sp; i++) {
      const Value& value = _stack[ctx.stackBase + i];
      const void* data = nullptr;
      if (value.type == VAL_STRING) {
        data = value.stringVal.data;
      } else if (value.type == VAL_ARRAY) {
        data = value.arrayVal.data;
      } else {
        continue;
      }
      if (!data) continue;
      const uintptr_t address = reinterpret_cast<uintptr_t>(data);
      if (address >= scratchBegin && address < scratchEnd) return true;
    }
  }
  return false;
}

void BytecodeVM::resetScratch() { _scratchUsed = 0; }

char* BytecodeVM::allocScratch(uint16_t len) {
  if ((uint32_t)_scratchUsed + len > kScratchBytes) return nullptr;
  char* result = _scratch + _scratchUsed;
  _scratchUsed = (uint16_t)(_scratchUsed + len);
  return result;
}

bool BytecodeVM::valueToString(const Value& value, const char*& data, uint16_t& len) {
  switch (value.type) {
    case VAL_STRING:
      data = value.stringVal.data;
      len = value.stringVal.len;
      return true;
    case VAL_INT: {
      char* buffer = allocScratch(16);
      if (!buffer) return false;
      const int written = snprintf(buffer, 16, "%d", value.intVal);
      data = buffer;
      len = (uint16_t)(written < 0 ? 0 : written);
      return true;
    }
    case VAL_UINT: {
      char* buffer = allocScratch(16);
      if (!buffer) return false;
      const int written = snprintf(buffer, 16, "%u", value.uintVal);
      data = buffer;
      len = (uint16_t)(written < 0 ? 0 : written);
      return true;
    }
    case VAL_FLOAT: {
      char* buffer = allocScratch(24);
      if (!buffer) return false;
      const int written = snprintf(buffer, 24, "%.2f", value.floatVal);
      data = buffer;
      len = (uint16_t)(written < 0 ? 0 : written);
      return true;
    }
    case VAL_ARRAY: {
      const uint16_t needed = (uint16_t)(value.arrayVal.len * 4 + 3);
      char* buffer = allocScratch(needed);
      if (!buffer) return false;
      uint16_t pos = 0;
      buffer[pos++] = '[';
      for (uint8_t i = 0; i < value.arrayVal.len; i++) {
        if (i > 0) {
          buffer[pos++] = ',';
          buffer[pos++] = ' ';
        }
        const int written = snprintf(buffer + pos, needed - pos, "%u", value.arrayVal.data[i]);
        if (written > 0) pos = (uint16_t)(pos + written);
      }
      buffer[pos++] = ']';
      buffer[pos] = '\0';
      data = buffer;
      len = pos;
      return true;
    }
    default:
      data = "";
      len = 0;
      return true;
  }
}

}  // namespace bytecode
}  // namespace vuesp
