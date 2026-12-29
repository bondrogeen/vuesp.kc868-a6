#include "./RemoteEventsInternal.h"

// Script API: subscribe(peer, name[, filter]) and unsubscribe(peer[, name]).
bool remoteEventSubscribeScript(RemoteEventSubscriber& subscriber,
                                uint8_t paramCount, const Value* params,
                                Value& result, uint32_t now) {
  result.type = VAL_INT;
  result.intVal = 0;
  if (!params || paramCount < 2 || paramCount > 3) return true;

  uint32_t peerId = 0;
  if (!remoteEventValueToPeerId(params[0], peerId)) return true;
  if (params[1].type != VAL_STRING || !params[1].stringVal.data) return true;
  const char* name = params[1].stringVal.data;
  const uint8_t nameLen = params[1].stringVal.len;
  if (!remoteEventNameValid(name, nameLen)) return true;

  uint16_t filter = REMOTE_EVENT_FILTER_ANY;
  if (paramCount == 3 && !remoteEventValueToFilter(params[2], filter)) {
    return true;
  }

  if (subscriber.subscribe(peerId, name, nameLen, filter, now)) {
    result.intVal = 1;
  }
  return true;
}

bool remoteEventUnsubscribeScript(RemoteEventSubscriber& subscriber,
                                  uint8_t paramCount, const Value* params,
                                  Value& result) {
  result.type = VAL_INT;
  result.intVal = 0;
  if (!params || paramCount < 1 || paramCount > 2) return true;

  uint32_t peerId = 0;
  if (!remoteEventValueToPeerId(params[0], peerId)) return true;
  const char* name = nullptr;
  uint8_t nameLen = 0;
  if (paramCount == 2) {
    if (params[1].type != VAL_STRING) return true;
    if (params[1].stringVal.len > 0) {
      if (!params[1].stringVal.data ||
          !remoteEventNameValid(params[1].stringVal.data,
                                params[1].stringVal.len)) {
        return true;
      }
      name = params[1].stringVal.data;
      nameLen = params[1].stringVal.len;
    }
  }
  if (subscriber.unsubscribe(peerId, name, nameLen)) {
    result.intVal = 1;
  }
  return true;
}
