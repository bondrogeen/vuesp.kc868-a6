#include "./BytecodeVM.h"

#include <stdarg.h>
#include <string.h>

namespace vuesp {
namespace bytecode {

namespace {

const uint8_t kRemoteEventNameMax = 16;

}  // namespace

// Local event dispatch.
bool BytecodeVM::emitToHandler(int8_t scriptIndex, uint8_t handlerIndex, uint8_t paramCount,
                               const int32_t* params) {
  if (scriptIndex < 0 || scriptIndex >= kMaxScripts || !_scripts[scriptIndex].used) return false;
  HandlerRef handler;
  if (!getHandler(_scripts[scriptIndex].view, handlerIndex, handler)) return false;
  int8_t contextIndex = -1;
  if (!startContext(scriptIndex, handler.entry, (int8_t)handlerIndex, contextIndex)) {
    return false;
  }
  Context& ctx = _contexts[contextIndex];
  for (uint8_t i = 0; i < MAX_EVENT_PARAMS; i++) {
    ctx.eventParams[i] = (i < paramCount && params) ? params[i] : 0;
  }
  ctx.eventParamCount = paramCount > MAX_EVENT_PARAMS ? MAX_EVENT_PARAMS : paramCount;
  return true;
}

bool BytecodeVM::hasActiveEventHandler(uint8_t eventId) const {
  for (uint8_t i = 0; i < kMaxContexts; i++) {
    const Context& ctx = _contexts[i];
    if (!ctx.active || !ctx.handler) continue;
    if (ctx.scriptIndex >= kMaxScripts || !_scripts[ctx.scriptIndex].used) continue;
    HandlerRef handlerRef;
    if (!getHandler(_scripts[ctx.scriptIndex].view, ctx.handlerIndex, handlerRef)) {
      continue;
    }
    if (handlerRef.eventId == eventId) return true;
  }
  return false;
}

bool BytecodeVM::hasActiveRemoteEventHandler(uint32_t peerId,
                                             const char* name) const {
  if (peerId == 0 || peerId == 0xFFFFFFFFu || !name) return false;
  const size_t nameLen = strlen(name);
  if (nameLen == 0 || nameLen > kRemoteEventNameMax) return false;
  uint8_t remoteId = 0;
  if (!findRemoteEventId(remoteId)) return false;

  for (uint8_t i = 0; i < kMaxContexts; i++) {
    const Context& ctx = _contexts[i];
    if (!ctx.active || !ctx.handler) continue;
    if (ctx.scriptIndex >= kMaxScripts || !_scripts[ctx.scriptIndex].used) {
      continue;
    }
    const ContainerView& view = _scripts[ctx.scriptIndex].view;
    HandlerRef handler;
    if (!getHandler(view, ctx.handlerIndex, handler)) continue;
    if (handler.eventId != remoteId || handler.peerId != peerId) continue;
    ConstantRef ref;
    if (!getConstant(view, handler.nameConst, ref)) continue;
    if (ref.tag != ConstantTag::STRING && ref.tag != ConstantTag::NAME) {
      continue;
    }
    if ((size_t)ref.len != nameLen || memcmp(ref.data, name, nameLen) != 0) {
      continue;
    }
    return true;
  }
  return false;
}

bool BytecodeVM::hasEventHandler(uint8_t eventId) const {
  for (uint8_t s = 0; s < kMaxScripts; s++) {
    if (!_scripts[s].used) continue;
    const ContainerView& view = _scripts[s].view;
    for (uint16_t h = 0; h < view.header.handlerCount; h++) {
      HandlerRef handler;
      if (!getHandler(view, h, handler)) continue;
      if (handler.eventId == eventId) return true;
    }
  }
  return false;
}

bool BytecodeVM::findRemoteEventId(uint8_t& id) const {
  for (uint8_t i = 0; i < _caps.eventCount; i++) {
    const EventSpec& event = _caps.events[i];
    if (event.dynamicArgs && event.name && strcmp(event.name, "remote") == 0) {
      id = event.id;
      return true;
    }
  }
  return false;
}

// Event publication (local and remote).
bool BytecodeVM::emitEvent(uint8_t eventId, uint8_t paramCount, const int32_t* params) {
  uint8_t remoteId = 0;
  const bool hasRemote = findRemoteEventId(remoteId);
  bool started = false;
  for (uint8_t s = 0; s < kMaxScripts; s++) {
    if (!_scripts[s].used) continue;
    const ContainerView& view = _scripts[s].view;
    for (uint16_t h = 0; h < view.header.handlerCount; h++) {
      HandlerRef handler;
      if (!getHandler(view, h, handler)) continue;
      if (handler.eventId != eventId) continue;
      if (hasRemote && handler.eventId == remoteId) continue;
      if (emitToHandler((int8_t)s, (uint8_t)h, paramCount, params)) {
        started = true;
      } else {
        logError("event dropped: no free context");
      }
    }
  }
  return started;
}

bool BytecodeVM::emitEvent(const char* eventName, uint8_t paramCount, ...) {
  if (!eventName) return false;

  int32_t params[MAX_EVENT_PARAMS];
  memset(params, 0, sizeof(params));
  va_list args;
  va_start(args, paramCount);
  for (uint8_t i = 0; i < paramCount && i < MAX_EVENT_PARAMS; i++) {
    params[i] = va_arg(args, int);
  }
  va_end(args);
  return emitEventByName(eventName, paramCount, params);
}

bool BytecodeVM::emitEventByName(const char* eventName, uint8_t paramCount,
                                 const int32_t* params) {
  if (!eventName) return false;
  uint8_t eventId = 0;
  bool found = false;
  for (uint8_t i = 0; i < _caps.eventCount; i++) {
    if (_caps.events[i].name && strcmp(_caps.events[i].name, eventName) == 0) {
      eventId = _caps.events[i].id;
      found = true;
      break;
    }
  }
  if (!found) return false;

  const uint8_t clamped =
      paramCount > MAX_EVENT_PARAMS ? MAX_EVENT_PARAMS : paramCount;
  int32_t zeroParams[MAX_EVENT_PARAMS] = {0};
  const int32_t* safeParams = params ? params : zeroParams;
  // The publisher observer sees named events before local handlers run and
  // even when no local script handles the event.
  if (_eventObserver) _eventObserver(eventName, clamped, safeParams);
  return emitEvent(eventId, clamped, safeParams);
}

bool BytecodeVM::emitRemoteEvent(uint32_t peerId, const char* name,
                                 uint8_t paramCount, const int32_t* params) {
  if (peerId == 0 || peerId == 0xFFFFFFFFu) return false;
  if (!name) return false;
  const size_t nameLen = strlen(name);
  if (nameLen == 0 || nameLen > kRemoteEventNameMax) return false;
  uint8_t remoteId = 0;
  if (!findRemoteEventId(remoteId)) return false;

  const uint8_t clamped =
      paramCount > MAX_EVENT_PARAMS ? MAX_EVENT_PARAMS : paramCount;
  int32_t safeParams[MAX_EVENT_PARAMS] = {0};
  for (uint8_t i = 0; i < clamped; i++) {
    safeParams[i] = params ? params[i] : 0;
  }

  bool started = false;
  for (uint8_t s = 0; s < kMaxScripts; s++) {
    if (!_scripts[s].used) continue;
    const ContainerView& view = _scripts[s].view;
    for (uint16_t h = 0; h < view.header.handlerCount; h++) {
      HandlerRef handler;
      if (!getHandler(view, h, handler)) continue;
      if (handler.eventId != remoteId || handler.peerId != peerId) continue;
      ConstantRef ref;
      if (!getConstant(view, handler.nameConst, ref)) continue;
      if (ref.tag != ConstantTag::STRING && ref.tag != ConstantTag::NAME) {
        continue;
      }
      if ((size_t)ref.len != nameLen || memcmp(ref.data, name, nameLen) != 0) {
        continue;
      }
      if (emitToHandler((int8_t)s, (uint8_t)h, clamped, safeParams)) {
        started = true;
      } else {
        logError("event dropped: no free context");
      }
    }
  }
  return started;
}

}  // namespace bytecode
}  // namespace vuesp
