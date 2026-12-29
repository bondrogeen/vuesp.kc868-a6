#include "./BytecodeVM.h"

#ifdef ARDUINO
#include <Arduino.h>
#else
#include "../../tests/arduino_stub.h"
#endif

#include <stdio.h>
#include <string.h>

#include "./BytecodeInstruction.h"
#include "./Opcode.h"

namespace vuesp {
namespace bytecode {

static_assert(kStackSize <= 64, "stack allocator uses a 64-bit mask");

namespace {

const char* vmErrorNameInternal(VmError error) {
  switch (error) {
    case VmError::NONE:
      return "none";
    case VmError::PARSE:
      return "parse error";
    case VmError::VERIFY:
      return "verify error";
    case VmError::OPCODE:
      return "invalid opcode";
    case VmError::BOUNDS:
      return "out of bounds";
    case VmError::STACK:
      return "stack error";
    case VmError::TYPE:
      return "type error";
    case VmError::VAR:
      return "variable error";
    case VmError::CONST:
      return "constant error";
    case VmError::DATA:
      return "data error";
    case VmError::RUNTIME:
      return "runtime error";
    case VmError::NO_CONTEXT:
      return "no free context";
    case VmError::NO_SCRIPT:
      return "script not found";
    case VmError::NO_FUNCTION:
      return "function not found";
    case VmError::ARGS:
      return "argument error";
    case VmError::NOT_READY:
      return "not ready";
    case VmError::CODE_CRC:
      return "code crc mismatch";
    case VmError::NO_CACHE:
      return "no free code cache slot";
    case VmError::RECURSION:
      return "recursive script call";
    case VmError::DEPTH:
      return "call depth exceeded";
    case VmError::NO_VARS:
      return "no variable memory";
    default:
      return "unknown";
  }
}

float rawToFloat(uint32_t raw) {
  union {
    uint32_t u;
    float f;
  } value;
  value.u = raw;
  return value.f;
}

bool resetsScratch(Opcode op) {
  switch (op) {
    case Opcode::STORE_VAR:
    case Opcode::STORE_DATA:
    case Opcode::ARRAY_SET:
    case Opcode::SET:
    case Opcode::LOG:
    case Opcode::WAIT:
    case Opcode::CALL_SCRIPT:
    case Opcode::CALL_SCRIPT_NAME:
    case Opcode::RETURN:
    case Opcode::HALT:
      return true;
    default:
      return false;
  }
}

}  // namespace

const char* vmErrorName(VmError error) { return vmErrorNameInternal(error); }

static_assert(kMaxCallDepth >= 1 && kMaxCallDepth <= kMaxContexts,
              "VBC_MAX_CALL_DEPTH must fit the context table");

BytecodeVM::BytecodeVM()
    : _stackUsed(0),
      _scratchUsed(0),
      _nextContext(0),
      _dataProvider(nullptr),
      _dataProviderData(nullptr),
      _logProvider(nullptr),
      _portProvider(nullptr),
      _stateChangeProvider(nullptr),
      _completeCallback(nullptr),
      _scriptResolver(nullptr),
      _scriptResolverData(nullptr),
      _lastError(VmError::NONE),
      _lastErrorScript(0),
      _lastErrorPc(0) {
  memset(&_caps, 0, sizeof(_caps));
  reset();
}

void BytecodeVM::clearError() {
  _lastError = VmError::NONE;
  _lastErrorScript = 0;
  _lastErrorPc = 0;
}

void BytecodeVM::reset() {
  memset(_scripts, 0, sizeof(_scripts));
  memset(_externals, 0, sizeof(_externals));
  memset(_contexts, 0, sizeof(_contexts));
  _varPool.reset();
  memset(_stack, 0, sizeof(_stack));
  memset(_scratch, 0, sizeof(_scratch));
  _stackUsed = 0;
  _scratchUsed = 0;
  _nextContext = 0;
  _lastVars = nullptr;
  _lastError = VmError::NONE;
  _lastErrorScript = 0;
  _lastErrorPc = 0;
}

// Provider registration and error reporting.
void BytecodeVM::setCapabilities(const Capabilities& caps) { _caps = caps; }

void BytecodeVM::setDataProvider(DataProvider provider, void* userData) {
  _dataProvider = provider;
  _dataProviderData = userData;
}
void BytecodeVM::setLogProvider(LogProvider provider) { _logProvider = provider; }
void BytecodeVM::setPortProvider(PortProvider provider) { _portProvider = provider; }
void BytecodeVM::setStateChangeProvider(StateChangeProvider provider) {
  _stateChangeProvider = provider;
}
void BytecodeVM::setCompleteCallback(ScriptCompleteCallback callback) {
  _completeCallback = callback;
}

void BytecodeVM::setScriptResolver(ScriptResolver resolver, void* userData) {
  _scriptResolver = resolver;
  _scriptResolverData = userData;
}

void BytecodeVM::setEventObserver(EventObserver observer) {
  _eventObserver = observer;
}

void BytecodeVM::setError(VmError error, uint8_t scriptId, uint16_t pc) {
  _lastError = error;
  _lastErrorScript = scriptId;
  _lastErrorPc = pc;
  char buffer[64];
  snprintf(buffer, sizeof(buffer), "ERR[%u:%u] %s", (unsigned)scriptId, (unsigned)pc,
           vmErrorNameInternal(error));
  logError(buffer);
}

void BytecodeVM::logError(const char* message) {
  if (_logProvider && message) _logProvider(message);
}

int8_t BytecodeVM::findScriptIndex(uint8_t id) const {
  for (uint8_t i = 0; i < kMaxScripts; i++) {
    if (_scripts[i].used && _scripts[i].id == id) return (int8_t)i;
  }
  return -1;
}

int8_t BytecodeVM::findFreeContext() const {
  for (uint8_t i = 0; i < kMaxContexts; i++) {
    if (!_contexts[i].active) return (int8_t)i;
  }
  return -1;
}

int8_t BytecodeVM::allocateStack(uint16_t size) {
  if (size == 0) return 0;
  if (size > kStackSize) return -1;
  if (size == kStackSize) {
    if (_stackUsed != 0) return -1;
    _stackUsed = ~0ull;
    return 0;
  }
  const uint64_t mask = (1ull << size) - 1ull;
  for (uint16_t base = 0; base + size <= kStackSize; base++) {
    const uint64_t shifted = mask << base;
    if ((_stackUsed & shifted) == 0) {
      _stackUsed |= shifted;
      return (int8_t)base;
    }
  }
  return -1;
}

void BytecodeVM::releaseStack(uint16_t base, uint16_t size) {
  if (size == 0) return;
  if (size >= kStackSize) {
    _stackUsed = 0;
    return;
  }
  const uint64_t mask = ((1ull << size) - 1ull) << base;
  _stackUsed &= ~mask;
}

void BytecodeVM::releaseContext(Context& ctx) {
  if (!ctx.active) return;
  const uint8_t scriptId = ctx.scriptIndex < kMaxScripts && _scripts[ctx.scriptIndex].used
                               ? _scripts[ctx.scriptIndex].id
                               : 0;
  const bool wasHandler = ctx.handler;
  const uint8_t contextIndex = (uint8_t)(&ctx - &_contexts[0]);
  releaseStack(ctx.stackBase, ctx.stackSize);
  ctx.active = false;
  ctx.waiting = false;
  ctx.handler = false;
  ctx.sp = 0;
  ctx.ancestorCount = 0;
  memset(ctx.ancestors, 0, sizeof(ctx.ancestors));
  memset(ctx.callParams, 0, sizeof(ctx.callParams));
  memset(ctx.eventParams, 0, sizeof(ctx.eventParams));
  ctx.eventParamCount = 0;
  if (!wasHandler && _completeCallback) {
    _completeCallback(contextIndex, scriptId);
  }
}

bool BytecodeVM::startContext(int8_t scriptIndex, uint16_t entry, int8_t handlerIndex,
                              int8_t& contextIndex, int8_t parentContext) {
  if (scriptIndex < 0 || scriptIndex >= kMaxScripts || !_scripts[scriptIndex].used) {
    setError(VmError::NO_SCRIPT, 0, entry);
    return false;
  }
  const int8_t freeContext = findFreeContext();
  if (freeContext < 0) {
    setError(VmError::NO_CONTEXT, _scripts[scriptIndex].id, entry);
    return false;
  }
  const uint16_t stackSize = _scripts[scriptIndex].view.header.stackMax;
  const int8_t stackBase = allocateStack(stackSize);
  if (stackBase < 0) {
    setError(VmError::NO_CONTEXT, _scripts[scriptIndex].id, entry);
    return false;
  }
  _lastVars = &_scripts[scriptIndex].vars;
  Context& ctx = _contexts[freeContext];
  ctx.active = true;
  ctx.waiting = false;
  ctx.handler = handlerIndex >= 0;
  ctx.scriptIndex = (uint8_t)scriptIndex;
  ctx.handlerIndex = handlerIndex >= 0 ? (uint8_t)handlerIndex : 0;
  ctx.pc = entry;
  ctx.stackBase = (uint16_t)stackBase;
  ctx.stackSize = stackSize;
  ctx.sp = 0;
  ctx.waitUntil = 0;
  ctx.ancestorCount = 0;
  memset(ctx.ancestors, 0, sizeof(ctx.ancestors));
  if (parentContext >= 0 && parentContext < kMaxContexts &&
      _contexts[parentContext].active) {
    const Context& parent = _contexts[parentContext];
    ctx.ancestorCount = parent.ancestorCount;
    memcpy(ctx.ancestors, parent.ancestors, parent.ancestorCount);
    if (ctx.ancestorCount < kMaxCallDepth) {
      const uint8_t parentScriptId =
          parent.scriptIndex < kMaxScripts && _scripts[parent.scriptIndex].used
              ? _scripts[parent.scriptIndex].id
              : 0;
      ctx.ancestors[ctx.ancestorCount++] = parentScriptId;
    }
  }
  memset(ctx.callParams, 0, sizeof(ctx.callParams));
  memset(ctx.eventParams, 0, sizeof(ctx.eventParams));
  ctx.eventParamCount = 0;
  contextIndex = freeContext;
  return true;
}

uint8_t BytecodeVM::callDepth(const Context& ctx) const {
  return (uint8_t)(ctx.ancestorCount + 1);
}

bool BytecodeVM::inCallChain(const Context& ctx, uint8_t scriptId) const {
  if (ctx.scriptIndex < kMaxScripts && _scripts[ctx.scriptIndex].used &&
      _scripts[ctx.scriptIndex].id == scriptId) {
    return true;
  }
  for (uint8_t i = 0; i < ctx.ancestorCount; i++) {
    if (ctx.ancestors[i] == scriptId) return true;
  }
  return false;
}

bool BytecodeVM::registerFunction(uint8_t id, ExternalFunction func, void* userData) {
  if (!func) return false;
  for (uint8_t i = 0; i < MAX_EXTERNAL_FUNCTIONS; i++) {
    if (_externals[i].used && _externals[i].id == id) {
      _externals[i].func = func;
      _externals[i].userData = userData;
      return true;
    }
  }
  for (uint8_t i = 0; i < MAX_EXTERNAL_FUNCTIONS; i++) {
    if (!_externals[i].used) {
      _externals[i].used = true;
      _externals[i].id = id;
      _externals[i].func = func;
      _externals[i].userData = userData;
      return true;
    }
  }
  return false;
}

// Script registration and lifecycle.
bool BytecodeVM::loadScript(uint8_t id, const uint8_t* data, uint16_t size,
                             bool persistent, bool resetVars) {
  if (!data || id > 254) return false;
  ContainerView view;
  ParseError parseError;
  if (!parseContainer(data, size, view, parseError)) {
    setError(VmError::PARSE, id, 0);
    return false;
  }
  VerifyResult verify;
  if (!verifyContainer(view, _caps, verify)) {
    setError(VmError::VERIFY, id, verify.offset);
    return false;
  }

  ScriptVars newVars;
  if (!scanVars(view, newVars)) {
    setError(VmError::VERIFY, id, 0);
    return false;
  }

  stopScript(id);
  int8_t index = findScriptIndex(id);
  const bool isNew = index < 0;
  if (isNew) {
    for (uint8_t i = 0; i < kMaxScripts; i++) {
      if (!_scripts[i].used) {
        index = (int8_t)i;
        break;
      }
    }
  }
  if (index < 0) {
    setError(VmError::NO_CONTEXT, id, 0);
    return false;
  }

  ScriptEntry& entry = _scripts[index];
  if (isNew) {
    entry = ScriptEntry{};
    entry.vars.offset = kVarPoolNone;
    entry.used = true;
  } else if (resetVars) {
    _varPool.free(entry.vars.offset);
    entry.vars = ScriptVars{};
    entry.vars.offset = kVarPoolNone;
  }

  if (isNew || resetVars || !entry.vars.used) {
    ScriptVars allocated = newVars;
    if (!allocVars(allocated)) {
      entry.used = false;
      setError(VmError::NO_VARS, id, 0);
      return false;
    }
    entry.vars = allocated;
  }

  entry.used = true;
  entry.persistent = persistent;
  entry.id = id;
  entry.data = data;
  entry.size = size;
  entry.view = view;
  return true;
}

bool BytecodeVM::removeScript(uint8_t id) {
  const int8_t index = findScriptIndex(id);
  if (index < 0) return false;
  stopScript(id);
  ScriptEntry& entry = _scripts[index];
  _varPool.free(entry.vars.offset);
  entry.vars = ScriptVars{};
  entry.vars.offset = kVarPoolNone;
  entry.used = false;
  return true;
}

int8_t BytecodeVM::runScript(uint8_t id) {
  clearError();
  const int8_t index = findScriptIndex(id);
  if (index < 0) {
    setError(VmError::NO_SCRIPT, id, 0);
    return -1;
  }
  stopScript(id);
  int8_t contextIndex = -1;
  if (!startContext(index, _scripts[index].view.header.entryOffset, -1, contextIndex)) {
    return -1;
  }
  return contextIndex;
}

bool BytecodeVM::stopScript(uint8_t id) {
  bool stopped = false;
  for (uint8_t i = 0; i < kMaxContexts; i++) {
    Context& ctx = _contexts[i];
    if (!ctx.active) continue;
    if (ctx.scriptIndex < kMaxScripts && _scripts[ctx.scriptIndex].used &&
        _scripts[ctx.scriptIndex].id == id) {
      releaseContext(ctx);
      stopped = true;
    }
  }
  return stopped;
}

void BytecodeVM::stopAll() {
  for (uint8_t i = 0; i < kMaxContexts; i++) {
    if (_contexts[i].active) releaseContext(_contexts[i]);
  }
}

bool BytecodeVM::isBusy() const {
  for (uint8_t i = 0; i < kMaxContexts; i++) {
    if (_contexts[i].active) return true;
  }
  return false;
}

uint8_t BytecodeVM::activeContexts() const {
  uint8_t count = 0;
  for (uint8_t i = 0; i < kMaxContexts; i++) {
    if (_contexts[i].active) count++;
  }
  return count;
}

uint8_t BytecodeVM::scriptCount() const {
  uint8_t count = 0;
  for (uint8_t i = 0; i < kMaxScripts; i++) {
    if (_scripts[i].used) count++;
  }
  return count;
}

bool BytecodeVM::isScriptActive(uint8_t id) const {
  for (uint8_t i = 0; i < kMaxContexts; i++) {
    const Context& ctx = _contexts[i];
    if (!ctx.active || ctx.scriptIndex >= kMaxScripts) continue;
    const ScriptEntry& script = _scripts[ctx.scriptIndex];
    if (script.used && script.id == id) return true;
  }
  return false;
}

// Scheduler and instruction interpreter.
void BytecodeVM::update(uint32_t now) {
  if (_caps.vmVersion == 0) return;
  const uint32_t updateStart = micros();
  const uint16_t updateBudget = _caps.updateBudgetUs ? _caps.updateBudgetUs : 3000;
  const uint16_t perContextBudget = _caps.instrPerTick ? _caps.instrPerTick : 32;
  const uint16_t perContextUs = _caps.usPerTick ? _caps.usPerTick : 300;

  for (uint8_t step = 0; step < kMaxContexts; step++) {
    const uint8_t index = (uint8_t)((_nextContext + step) % kMaxContexts);
    Context& ctx = _contexts[index];
    if (!ctx.active) continue;
    if (ctx.waiting) {
      if ((int32_t)(now - ctx.waitUntil) < 0) continue;
      ctx.waiting = false;
    }

    // A preempted context may still hold scratch-backed values on its stack.
    if (!hasScratchReferences()) resetScratch();
    const uint32_t contextStart = micros();
    uint16_t budget = perContextBudget;
    while (budget-- > 0 && ctx.active && !ctx.waiting) {
      if (perContextUs && (uint32_t)(micros() - contextStart) >= perContextUs) break;
      if (!execute(ctx, now)) break;
    }
    if (updateBudget && (uint32_t)(micros() - updateStart) >= updateBudget) break;
  }
  _nextContext = (uint8_t)((_nextContext + 1) % kMaxContexts);
}

bool BytecodeVM::execute(Context& ctx, uint32_t now) {
  if (ctx.scriptIndex >= kMaxScripts || !_scripts[ctx.scriptIndex].used) {
    setError(VmError::NO_SCRIPT, 0, ctx.pc);
    releaseContext(ctx);
    return false;
  }
  ScriptEntry& script = _scripts[ctx.scriptIndex];
  const ContainerView& view = script.view;
  DecodedInstruction inst;
  if (!decodeInstruction(view.code, view.header.codeLength, ctx.pc, inst)) {
    setError(VmError::OPCODE, script.id, ctx.pc);
    releaseContext(ctx);
    return false;
  }
  ctx.pc = (uint16_t)(ctx.pc + inst.size);
  const uint8_t scriptId = script.id;

  auto abort = [&]() -> bool {
    releaseContext(ctx);
    return false;
  };

  switch (inst.op) {
    case Opcode::PUSH_I8:
      if (!pushValue(ctx, makeInt((int8_t)inst.operands[0]))) return abort();
      break;
    case Opcode::PUSH_I16:
      if (!pushValue(ctx, makeInt((int16_t)inst.operands[0]))) return abort();
      break;
    case Opcode::PUSH_I32:
      if (!pushValue(ctx, makeInt((int32_t)inst.operands[0]))) return abort();
      break;
    case Opcode::PUSH_U8:
    case Opcode::PUSH_U16:
    case Opcode::PUSH_U32:
      if (!pushValue(ctx, makeUint(inst.operands[0]))) return abort();
      break;
    case Opcode::PUSH_F32:
      if (!pushValue(ctx, makeFloat(rawToFloat(inst.operands[0])))) return abort();
      break;
    case Opcode::PUSH_STR: {
      ConstantRef ref;
      if (!getConstant(view, (uint16_t)inst.operands[0], ref)) {
        setError(VmError::CONST, scriptId, ctx.pc);
        return abort();
      }
      if (!pushValue(ctx, makeString((const char*)ref.data, ref.len))) return abort();
      break;
    }
    case Opcode::PUSH_ARRAY: {
      ConstantRef ref;
      if (!getConstant(view, (uint16_t)inst.operands[0], ref)) {
        setError(VmError::CONST, scriptId, ctx.pc);
        return abort();
      }
      if (!pushValue(ctx, makeArray(ref.data, (uint8_t)ref.len))) return abort();
      break;
    }
    case Opcode::LOAD_VAR: {
      Value value;
      if (!readVar(ctx, (uint8_t)inst.operands[0], value)) return abort();
      if (!pushValue(ctx, value)) return abort();
      break;
    }
    case Opcode::STORE_VAR: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      if (!writeVar(ctx, (uint8_t)inst.operands[0], value)) return abort();
      break;
    }
    case Opcode::LOAD_DATA: {
      Value value;
      if (!readData(view, (uint16_t)inst.operands[0], (uint8_t)inst.operands[1], value)) {
        setError(VmError::DATA, scriptId, ctx.pc);
        return abort();
      }
      if (!pushValue(ctx, value)) return abort();
      break;
    }
    case Opcode::LOAD_PORT: {
      uint16_t value = 0;
      if (_portProvider) _portProvider((uint8_t)inst.operands[0], PORT_READ, value);
      if (!pushValue(ctx, makeUint(value))) return abort();
      break;
    }
    case Opcode::STORE_PORT: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      uint16_t portValue = (uint16_t)valueToUint(value);
      if (portValue > MAX_PWM_VALUE) portValue = MAX_PWM_VALUE;
      const uint8_t gpio = (uint8_t)inst.operands[0];
      if (_portProvider) _portProvider(gpio, PORT_WRITE, portValue);
      if (_stateChangeProvider) _stateChangeProvider(gpio, portValue);
      break;
    }
    case Opcode::STORE_DATA: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      if (!writeData(view, (uint16_t)inst.operands[0], value)) {
        setError(VmError::DATA, scriptId, ctx.pc);
        return abort();
      }
      break;
    }
    case Opcode::DUP: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      if (!pushValue(ctx, value)) return abort();
      if (!pushValue(ctx, value)) return abort();
      break;
    }
    case Opcode::POP: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      break;
    }
    case Opcode::SWAP: {
      Value a;
      Value b;
      if (!popValue(ctx, b) || !popValue(ctx, a)) return abort();
      if (!pushValue(ctx, b)) return abort();
      if (!pushValue(ctx, a)) return abort();
      break;
    }
    case Opcode::ADD:
    case Opcode::SUB:
    case Opcode::MUL:
    case Opcode::DIV:
    case Opcode::MOD:
    case Opcode::BIT_AND:
    case Opcode::BIT_OR:
    case Opcode::BIT_XOR:
    case Opcode::SHL:
    case Opcode::SHR:
    case Opcode::EQ:
    case Opcode::NE:
    case Opcode::LT:
    case Opcode::LE:
    case Opcode::GT:
    case Opcode::GE:
    case Opcode::AND:
    case Opcode::OR:
      if (!binaryOp(ctx, inst.op)) return abort();
      break;
    case Opcode::NEG:
    case Opcode::NOT:
    case Opcode::BIT_NOT:
      if (!unaryOp(ctx, inst.op)) return abort();
      break;
    case Opcode::JUMP:
      ctx.pc = (uint16_t)inst.operands[0];
      break;
    case Opcode::JUMP_IF_FALSE: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      if (!valueToBool(value)) ctx.pc = (uint16_t)inst.operands[0];
      break;
    }
    case Opcode::JUMP_IF_TRUE: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      if (valueToBool(value)) ctx.pc = (uint16_t)inst.operands[0];
      break;
    }
    case Opcode::WAIT:
      wait(ctx, inst.operands[0], now);
      return false;
    case Opcode::LOG:
      if (!logValues(ctx, (uint8_t)inst.operands[0])) return abort();
      break;
    case Opcode::CALL_SCRIPT:
      if (!callScript(ctx, (uint8_t)inst.operands[0], (uint8_t)inst.operands[1])) {
        return abort();
      }
      break;
    case Opcode::CALL_SCRIPT_NAME:
      if (!callScriptByName(ctx, (uint16_t)inst.operands[0],
                            (uint8_t)inst.operands[1])) {
        return abort();
      }
      break;
    case Opcode::CALL_EXT:
      if (!callExternal(ctx, (uint8_t)inst.operands[0], (uint8_t)inst.operands[1])) {
        return abort();
      }
      break;
    case Opcode::SET:
    case Opcode::ARRAY_SET: {
      Value value;
      Value index;
      Value array;
      if (!popValue(ctx, value) || !popValue(ctx, index) || !popValue(ctx, array)) {
        return abort();
      }
      if (array.type != VAL_ARRAY ||
          !isWritableArray(_scripts[ctx.scriptIndex].vars, array)) {
        setError(VmError::TYPE, scriptId, ctx.pc);
        return abort();
      }
      const int32_t idx = valueToInt(index);
      if (idx < 0 || idx >= array.arrayVal.len) {
        setError(VmError::BOUNDS, scriptId, ctx.pc);
        return abort();
      }
      const_cast<uint8_t*>(array.arrayVal.data)[idx] = (uint8_t)valueToInt(value);
      break;
    }
    case Opcode::GET:
    case Opcode::ARRAY_GET: {
      Value index;
      Value array;
      if (!popValue(ctx, index) || !popValue(ctx, array)) return abort();
      if (array.type != VAL_ARRAY) {
        setError(VmError::TYPE, scriptId, ctx.pc);
        return abort();
      }
      const int32_t idx = valueToInt(index);
      if (idx < 0 || idx >= array.arrayVal.len) {
        setError(VmError::BOUNDS, scriptId, ctx.pc);
        return abort();
      }
      if (!pushValue(ctx, makeInt(array.arrayVal.data[idx]))) return abort();
      break;
    }
    case Opcode::LEN:
    case Opcode::ARRAY_LEN: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      uint32_t len = 0;
      if (value.type == VAL_STRING) len = value.stringVal.len;
      else if (value.type == VAL_ARRAY) len = value.arrayVal.len;
      if (!pushValue(ctx, makeUint(len))) return abort();
      break;
    }
    case Opcode::CHR: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      char* buffer = allocScratch(2);
      if (!buffer) {
        setError(VmError::RUNTIME, scriptId, ctx.pc);
        return abort();
      }
      buffer[0] = (char)valueToInt(value);
      buffer[1] = '\0';
      if (!pushValue(ctx, makeString(buffer, 1))) return abort();
      break;
    }
    case Opcode::ORD: {
      Value value;
      if (!popValue(ctx, value)) return abort();
      int32_t result = 0;
      if (value.type == VAL_STRING && value.stringVal.len > 0) {
        result = (uint8_t)value.stringVal.data[0];
      } else if (value.type == VAL_ARRAY && value.arrayVal.len > 0) {
        result = value.arrayVal.data[0];
      } else {
        result = valueToInt(value) & 0xff;
      }
      if (!pushValue(ctx, makeInt(result))) return abort();
      break;
    }
    case Opcode::HALT:
    case Opcode::RETURN:
      releaseContext(ctx);
      return false;
    default:
      setError(VmError::OPCODE, scriptId, ctx.pc);
      return abort();
  }

  // Do not drop scratch memory still referenced by an active preempted context.
  if (resetsScratch(inst.op) && !hasScratchReferences()) resetScratch();
  return ctx.active && !ctx.waiting;
}

}  // namespace bytecode
}  // namespace vuesp
