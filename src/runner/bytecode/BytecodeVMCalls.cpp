#include "./BytecodeVM.h"

#include <stdio.h>
#include <string.h>

namespace vuesp {
namespace bytecode {

// External function and script calls.
bool BytecodeVM::callExternal(Context& ctx, uint8_t functionId, uint8_t argc) {
  if (argc > MAX_FUNCTION_PARAMS) {
    setError(VmError::ARGS, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }
  Value params[MAX_FUNCTION_PARAMS];
  for (int i = argc - 1; i >= 0; i--) {
    if (!popValue(ctx, params[i])) return false;
  }

  ExternalEntry* entry = nullptr;
  for (uint8_t i = 0; i < MAX_EXTERNAL_FUNCTIONS; i++) {
    if (_externals[i].used && _externals[i].id == functionId) {
      entry = &_externals[i];
      break;
    }
  }
  if (!entry) {
    setError(VmError::NO_FUNCTION, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }

  const FunctionSpec* spec = nullptr;
  for (uint8_t i = 0; i < _caps.functionCount; i++) {
    if (_caps.functions[i].id == functionId) {
      spec = &_caps.functions[i];
      break;
    }
  }
  if (!spec) {
    setError(VmError::NO_FUNCTION, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }

  Value result = makeNone();
  if (!entry->func(argc, params, result, entry->userData)) {
    setError(VmError::RUNTIME, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }

  if (spec->ret == VALUE_NONE) {
    // Preserve scratch if another preempted context still references it on its stack.
    if (!hasScratchReferences()) resetScratch();
    return true;
  }
  if (result.type == VAL_NONE) {
    switch (spec->ret) {
      case VALUE_INT:
        result = makeInt(0);
        break;
      case VALUE_UINT:
        result = makeUint(0);
        break;
      case VALUE_FLOAT:
        result = makeFloat(0.0f);
        break;
      case VALUE_STRING:
        result = makeString("", 0);
        break;
      default:
        result = makeInt(0);
        break;
    }
  }
  return pushValue(ctx, result);
}

bool BytecodeVM::callScript(Context& ctx, uint8_t scriptId, uint8_t argc) {
  if (argc > MAX_CALL_PARAMS) {
    setError(VmError::ARGS, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }

  int32_t args[MAX_CALL_PARAMS];
  for (int i = argc - 1; i >= 0; i--) {
    Value value;
    if (!popValue(ctx, value)) return false;
    args[i] = valueToInt(value);
  }
  return launchScript(ctx, scriptId, argc, args);
}

bool BytecodeVM::callScriptByName(Context& ctx, uint16_t nameConst, uint8_t argc) {
  if (argc > MAX_CALL_PARAMS) {
    setError(VmError::ARGS, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }

  int32_t args[MAX_CALL_PARAMS];
  for (int i = argc - 1; i >= 0; i--) {
    Value value;
    if (!popValue(ctx, value)) return false;
    args[i] = valueToInt(value);
  }

  const ContainerView& view = _scripts[ctx.scriptIndex].view;
  ConstantRef ref;
  if (!getConstant(view, nameConst, ref) ||
      (ref.tag != ConstantTag::NAME && ref.tag != ConstantTag::STRING) ||
      ref.len == 0 || ref.len > kMaxScriptNameLen) {
    setError(VmError::CONST, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }

  char name[kMaxScriptNameLen + 1];
  memcpy(name, ref.data, ref.len);
  name[ref.len] = '\0';

  uint8_t id = 0;
  const uint8_t* code = nullptr;
  uint16_t size = 0;
  VmError resolveError = VmError::NO_SCRIPT;
  if (!_scriptResolver || !_scriptResolver(_scriptResolverData, name, id, code, size,
                                           resolveError)) {
    setError(resolveError == VmError::NONE ? VmError::NO_SCRIPT : resolveError,
             _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }
  if (!code || size == 0) {
    setError(VmError::NO_SCRIPT, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }
  if (inCallChain(ctx, id)) {
    setError(VmError::RECURSION, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }
  if (!loadScript(id, code, size)) return false;
  return launchScript(ctx, id, argc, args);
}

bool BytecodeVM::launchScript(Context& ctx, uint8_t scriptId, uint8_t argc,
                              const int32_t* args) {
  const int8_t target = findScriptIndex(scriptId);
  if (target < 0) {
    setError(VmError::NO_SCRIPT, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }

  const uint8_t contextIndex = (uint8_t)(&ctx - &_contexts[0]);
  if (inCallChain(ctx, scriptId)) {
    setError(VmError::RECURSION, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }
  if (callDepth(ctx) >= kMaxCallDepth) {
    setError(VmError::DEPTH, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }

  stopScript(scriptId);
  int8_t newContext = -1;
  if (!startContext(target, _scripts[target].view.header.entryOffset, -1, newContext,
                    (int8_t)contextIndex)) {
    return false;
  }
  for (uint8_t i = 0; i < MAX_CALL_PARAMS; i++) {
    _contexts[newContext].callParams[i] = i < argc ? args[i] : 0;
  }
  return true;
}

bool BytecodeVM::logValues(Context& ctx, uint8_t argc) {
  if (argc > 8) {
    setError(VmError::ARGS, _scripts[ctx.scriptIndex].id, ctx.pc);
    return false;
  }
  Value values[8];
  for (int i = argc - 1; i >= 0; i--) {
    if (!popValue(ctx, values[i])) return false;
  }

  char buffer[192];
  int prefix = snprintf(buffer, sizeof(buffer), "LOG[%u]: ", (unsigned)_scripts[ctx.scriptIndex].id);
  uint16_t pos = prefix > 0 ? (uint16_t)prefix : 0;
  for (uint8_t i = 0; i < argc; i++) {
    if (i > 0 && pos < sizeof(buffer) - 1) buffer[pos++] = ' ';
    const char* data = nullptr;
    uint16_t len = 0;
    if (!valueToString(values[i], data, len)) return false;
    for (uint16_t j = 0; j < len && pos < sizeof(buffer) - 1; j++) {
      buffer[pos++] = data[j];
    }
  }
  buffer[pos] = '\0';
  if (_logProvider) _logProvider(buffer);
  return true;
}

// Logging and cooperative waiting.
bool BytecodeVM::wait(Context& ctx, uint32_t ms, uint32_t now) {
  if (ms < 10) ms = 10;
  ctx.waiting = true;
  ctx.waitUntil = now + ms;
  return true;
}

}  // namespace bytecode
}  // namespace vuesp
