#ifndef VUESP_REMOTE_EVENTS_INTERNAL_H
#define VUESP_REMOTE_EVENTS_INTERNAL_H

// Private helpers shared between the RemoteEvents*.cpp translation units.
// Not part of the public RemoteEvents.h interface.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "./RemoteEvents.h"
#include "./protocol/DeviceProtocol.h"

inline bool remoteEventValidDeviceId(uint32_t id) {
  return id != 0 && id != BROADCAST_ADDRESS;
}

inline bool remoteEventDeadlineReached(uint32_t now, uint32_t deadline) {
  return (int32_t)(now - deadline) >= 0;
}

inline bool remoteEventNameEqualsLiteral(const char* name, size_t length,
                                         const char* literal) {
  const size_t literalLength = strlen(literal);
  return literalLength == length &&
         memcmp(name, literal, literalLength) == 0;
}

inline bool remoteEventValueToPeerId(const Value& value, uint32_t& peerId) {
  if (value.type == VAL_UINT) {
    peerId = value.uintVal;
    return true;
  }
  if (value.type == VAL_INT) {
    if (value.intVal <= 0) return false;
    peerId = (uint32_t)value.intVal;
    return true;
  }
  return false;
}

inline bool remoteEventValueToFilter(const Value& value, uint16_t& filter) {
  if (value.type == VAL_UINT) {
    if (value.uintVal > 0xFFFFu) return false;
    filter = (uint16_t)value.uintVal;
    return true;
  }
  if (value.type == VAL_INT) {
    if (value.intVal < 0 || value.intVal > 0xFFFF) return false;
    filter = (uint16_t)value.intVal;
    return true;
  }
  return false;
}

#endif
