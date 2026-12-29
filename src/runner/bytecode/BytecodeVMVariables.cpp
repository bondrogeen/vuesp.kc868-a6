#include "./BytecodeVM.h"

#include <string.h>

#include "./BytecodeInstruction.h"

namespace vuesp {
namespace bytecode {

namespace {

DataKind toDataKind(uint8_t kind) {
  switch (kind) {
    case 0:
      return KIND_INT;
    case 1:
      return KIND_UINT;
    case 2:
      return KIND_FLOAT;
    default:
      return KIND_STRING;
  }
}

}  // namespace

// Variable memory layout inside VariablePool.
uint16_t BytecodeVM::varPayloadSize(const ScriptVars& vars) const {
  const uint16_t scalarEnd = (uint16_t)(vars.u * 4u + vars.i * 4u);
  const uint16_t floatStart = (uint16_t)((scalarEnd + 7u) & ~7u);
  const uint16_t stringStart = (uint16_t)(floatStart + vars.f * 8u);
  const uint16_t arrayStart = (uint16_t)(stringStart + vars.s * MAX_STRING_LEN);
  return (uint16_t)(arrayStart + vars.a * MAX_ARRAY_SIZE + vars.a);
}

bool BytecodeVM::allocVars(ScriptVars& vars) {
  const uint16_t payload = varPayloadSize(vars);
  vars.offset = kVarPoolNone;
  vars.size = payload;
  vars.used = false;
  if (payload == 0) return true;

  const uint16_t offset = _varPool.alloc(payload);
  if (offset == kVarPoolNone) return false;
  vars.offset = offset;
  vars.used = true;
  memset(_varPool.data() + offset, 0, payload);
  return true;
}

bool BytecodeVM::scanVars(const ContainerView& view, ScriptVars& vars) const {
  vars = ScriptVars{};
  vars.offset = kVarPoolNone;

  uint16_t offset = 0;
  while (offset < view.header.codeLength) {
    DecodedInstruction inst;
    if (!decodeInstruction(view.code, view.header.codeLength, offset, inst) ||
        inst.size == 0) {
      return false;
    }
    if (inst.op == Opcode::LOAD_VAR || inst.op == Opcode::STORE_VAR) {
      const uint8_t varid = (uint8_t)inst.operands[0];
      const uint8_t type = (uint8_t)((varid >> 4) & 0x0F);
      const uint8_t index = (uint8_t)(varid & 0x0F);
      const uint8_t count = (uint8_t)(index + 1);
      switch (type) {
        case 0:
          if (count > vars.u) vars.u = count;
          break;
        case 1:
          if (count > vars.i) vars.i = count;
          break;
        case 2:
          if (count > vars.f) vars.f = count;
          break;
        case 3:
          if (count > vars.s) vars.s = count;
          break;
        case 4:
          if (count > vars.a) vars.a = count;
          break;
        default:
          break;
      }
    }
    offset = (uint16_t)(offset + inst.size);
  }
  return true;
}

uint32_t* BytecodeVM::uintVars(const ScriptVars& vars) const {
  return reinterpret_cast<uint32_t*>(const_cast<uint8_t*>(_varPool.data() + vars.offset));
}

int32_t* BytecodeVM::intVars(const ScriptVars& vars) const {
  return reinterpret_cast<int32_t*>(
      const_cast<uint8_t*>(_varPool.data() + vars.offset + vars.u * 4u));
}

double* BytecodeVM::floatVars(const ScriptVars& vars) const {
  const uint16_t scalarEnd = (uint16_t)(vars.u * 4u + vars.i * 4u);
  const uint16_t floatStart = (uint16_t)((scalarEnd + 7u) & ~7u);
  return reinterpret_cast<double*>(
      const_cast<uint8_t*>(_varPool.data() + vars.offset + floatStart));
}

char (*BytecodeVM::stringVars(const ScriptVars& vars) const)[MAX_STRING_LEN] {
  const uint16_t scalarEnd = (uint16_t)(vars.u * 4u + vars.i * 4u);
  const uint16_t floatStart = (uint16_t)((scalarEnd + 7u) & ~7u);
  return reinterpret_cast<char (*)[MAX_STRING_LEN]>(
      const_cast<uint8_t*>(_varPool.data() + vars.offset + floatStart + vars.f * 8u));
}

uint8_t (*BytecodeVM::arrayVars(const ScriptVars& vars) const)[MAX_ARRAY_SIZE] {
  const uint16_t scalarEnd = (uint16_t)(vars.u * 4u + vars.i * 4u);
  const uint16_t floatStart = (uint16_t)((scalarEnd + 7u) & ~7u);
  return reinterpret_cast<uint8_t (*)[MAX_ARRAY_SIZE]>(
      const_cast<uint8_t*>(_varPool.data() + vars.offset + floatStart + vars.f * 8u +
                           vars.s * MAX_STRING_LEN));
}

uint8_t* BytecodeVM::arrayLen(const ScriptVars& vars) const {
  const uint16_t scalarEnd = (uint16_t)(vars.u * 4u + vars.i * 4u);
  const uint16_t floatStart = (uint16_t)((scalarEnd + 7u) & ~7u);
  return const_cast<uint8_t*>(_varPool.data() + vars.offset + floatStart + vars.f * 8u +
                              vars.s * MAX_STRING_LEN + vars.a * MAX_ARRAY_SIZE);
}

// Public variable accessors.
uint32_t BytecodeVM::getUintVar(uint8_t index) const {
  if (!_lastVars || index >= _lastVars->u) return 0;
  return uintVars(*_lastVars)[index];
}

int32_t BytecodeVM::getIntVar(uint8_t index) const {
  if (!_lastVars || index >= _lastVars->i) return 0;
  return intVars(*_lastVars)[index];
}

float BytecodeVM::getFloatVar(uint8_t index) const {
  if (!_lastVars || index >= _lastVars->f) return 0.0f;
  return (float)floatVars(*_lastVars)[index];
}

const char* BytecodeVM::getStringVar(uint8_t index) const {
  if (!_lastVars || index >= _lastVars->s) return "";
  return stringVars(*_lastVars)[index];
}

uint8_t BytecodeVM::getArrayLen(uint8_t index) const {
  if (!_lastVars || index >= _lastVars->a) return 0;
  return arrayLen(*_lastVars)[index];
}

const BytecodeVM::ScriptVars* BytecodeVM::findVars(uint8_t scriptId) const {
  const int8_t index = findScriptIndex(scriptId);
  return index >= 0 ? &_scripts[index].vars : nullptr;
}

uint32_t BytecodeVM::getUintVar(uint8_t scriptId, uint8_t index) const {
  const ScriptVars* vars = findVars(scriptId);
  if (!vars || index >= vars->u) return 0;
  return uintVars(*vars)[index];
}

int32_t BytecodeVM::getIntVar(uint8_t scriptId, uint8_t index) const {
  const ScriptVars* vars = findVars(scriptId);
  if (!vars || index >= vars->i) return 0;
  return intVars(*vars)[index];
}

float BytecodeVM::getFloatVar(uint8_t scriptId, uint8_t index) const {
  const ScriptVars* vars = findVars(scriptId);
  if (!vars || index >= vars->f) return 0.0f;
  return (float)floatVars(*vars)[index];
}

const char* BytecodeVM::getStringVar(uint8_t scriptId, uint8_t index) const {
  const ScriptVars* vars = findVars(scriptId);
  if (!vars || index >= vars->s) return "";
  return stringVars(*vars)[index];
}

uint8_t BytecodeVM::getArrayLen(uint8_t scriptId, uint8_t index) const {
  const ScriptVars* vars = findVars(scriptId);
  if (!vars || index >= vars->a) return 0;
  return arrayLen(*vars)[index];
}

// Variable and data-provider access.
bool BytecodeVM::isWritableArray(const ScriptVars& vars, const Value& value) const {
  if (value.type != VAL_ARRAY) return false;
  for (uint8_t i = 0; i < vars.a; i++) {
    if (value.arrayVal.data == arrayVars(vars)[i]) return true;
  }
  return false;
}

bool BytecodeVM::readVar(Context& ctx, uint8_t varid, Value& out) {
  const uint8_t type = (uint8_t)((varid >> 4) & 0x0F);
  const uint8_t index = (uint8_t)(varid & 0x0F);
  const ScriptVars& vars = _scripts[ctx.scriptIndex].vars;
  switch (type) {
    case 0:
      if (index >= vars.u) return false;
      out = makeUint(uintVars(vars)[index]);
      return true;
    case 1:
      if (index >= vars.i) return false;
      out = makeInt(intVars(vars)[index]);
      return true;
    case 2:
      if (index >= vars.f) return false;
      out = makeFloat((float)floatVars(vars)[index]);
      return true;
    case 3:
      if (index >= vars.s) return false;
      out = makeString(stringVars(vars)[index],
                       (uint16_t)strlen(stringVars(vars)[index]));
      return true;
    case 4:
      if (index >= vars.a) return false;
      out = makeArray(arrayVars(vars)[index], arrayLen(vars)[index]);
      return true;
    case 5: {
      uint16_t value = 0;
      if (_portProvider) _portProvider(index, PORT_READ, value);
      out = makeUint(value);
      return true;
    }
    case 6:
      if (index >= MAX_EVENT_PARAMS) return false;
      out = makeInt(ctx.eventParams[index]);
      return true;
    case 7:
      if (index >= MAX_CALL_PARAMS) return false;
      out = makeInt(ctx.callParams[index]);
      return true;
    default:
      setError(VmError::VAR, _scripts[ctx.scriptIndex].id, ctx.pc);
      return false;
  }
}

bool BytecodeVM::writeVar(Context& ctx, uint8_t varid, const Value& value) {
  const uint8_t type = (uint8_t)((varid >> 4) & 0x0F);
  const uint8_t index = (uint8_t)(varid & 0x0F);
  const ScriptVars& vars = _scripts[ctx.scriptIndex].vars;
  switch (type) {
    case 0:
      if (index >= vars.u) return false;
      uintVars(vars)[index] = valueToUint(value);
      return true;
    case 1:
      if (index >= vars.i) return false;
      intVars(vars)[index] = valueToInt(value);
      return true;
    case 2:
      if (index >= vars.f) return false;
      floatVars(vars)[index] = valueToFloat(value);
      return true;
    case 3: {
      if (index >= vars.s) return false;
      char* target = stringVars(vars)[index];
      if (value.type == VAL_STRING) {
        uint16_t len = value.stringVal.len;
        if (len >= MAX_STRING_LEN) len = MAX_STRING_LEN - 1;
        memcpy(target, value.stringVal.data, len);
        target[len] = '\0';
      } else {
        target[0] = (char)valueToInt(value);
        target[1] = '\0';
      }
      return true;
    }
    case 4: {
      if (index >= vars.a) return false;
      if (value.type != VAL_ARRAY) {
        setError(VmError::TYPE, _scripts[ctx.scriptIndex].id, ctx.pc);
        return false;
      }
      uint16_t len = value.arrayVal.len;
      if (len > MAX_ARRAY_SIZE) len = MAX_ARRAY_SIZE;
      memcpy(arrayVars(vars)[index], value.arrayVal.data, len);
      arrayLen(vars)[index] = (uint8_t)len;
      return true;
    }
    case 5: {
      uint16_t portValue = (uint16_t)valueToUint(value);
      if (portValue > MAX_PWM_VALUE) portValue = MAX_PWM_VALUE;
      if (_portProvider) _portProvider(index, PORT_WRITE, portValue);
      if (_stateChangeProvider) _stateChangeProvider(index, portValue);
      return true;
    }
    default:
      setError(VmError::VAR, _scripts[ctx.scriptIndex].id, ctx.pc);
      return false;
  }
}

bool BytecodeVM::readData(const ContainerView& view, uint16_t nameConst, uint8_t kind,
                          Value& out) {
  ConstantRef ref;
  if (!getConstant(view, nameConst, ref) || ref.len >= 64) return false;
  char name[64];
  memcpy(name, ref.data, ref.len);
  name[ref.len] = '\0';
  if (!_dataProvider) return false;

  DataValue dataValue;
  memset(&dataValue, 0, sizeof(dataValue));
  const DataKind dataKind = toDataKind(kind);
  if (!_dataProvider(name, dataKind, dataValue, false, _dataProviderData)) return false;

  switch (dataKind) {
    case KIND_INT:
      out = makeInt(dataValue.intVal);
      return true;
    case KIND_UINT:
      out = makeUint(dataValue.uintVal);
      return true;
    case KIND_FLOAT:
      out = makeFloat(dataValue.floatVal);
      return true;
    case KIND_STRING: {
      const uint16_t len = dataValue.stringVal.len;
      char* buffer = allocScratch((uint16_t)(len + 1));
      if (!buffer) return false;
      if (len > 0 && dataValue.stringVal.data) {
        memcpy(buffer, dataValue.stringVal.data, len);
      }
      buffer[len] = '\0';
      out = makeString(buffer, len);
      return true;
    }
    default:
      return false;
  }
}

bool BytecodeVM::writeData(const ContainerView& view, uint16_t nameConst, const Value& value) {
  ConstantRef ref;
  if (!getConstant(view, nameConst, ref) || ref.len >= 64) return false;
  char name[64];
  memcpy(name, ref.data, ref.len);
  name[ref.len] = '\0';
  if (!_dataProvider) return false;

  DataValue dataValue;
  memset(&dataValue, 0, sizeof(dataValue));
  DataKind kind = KIND_INT;
  switch (value.type) {
    case VAL_INT:
      kind = KIND_INT;
      dataValue.intVal = value.intVal;
      break;
    case VAL_UINT:
      kind = KIND_UINT;
      dataValue.uintVal = value.uintVal;
      break;
    case VAL_FLOAT:
      kind = KIND_FLOAT;
      dataValue.floatVal = value.floatVal;
      break;
    case VAL_STRING:
      kind = KIND_STRING;
      dataValue.stringVal.data = (uint8_t*)value.stringVal.data;
      dataValue.stringVal.len = value.stringVal.len;
      break;
    default:
      return false;
  }
  return _dataProvider(name, kind, dataValue, true, _dataProviderData);
}

}  // namespace bytecode
}  // namespace vuesp
