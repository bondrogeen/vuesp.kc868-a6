#include "./RemoteEventsInternal.h"

#include <string.h>

// Remote event wire format: name rules, typed value validation and
// SUBSCRIBE/UNSUBSCRIBE/EVENT frame encode/decode.
namespace {

const size_t kHeaderSize = 5;
static_assert(kHeaderSize == PACKET_HEADER_SIZE,
              "remote event framing must match the common packet header");
static_assert((uint8_t)PacketType::SUBSCRIBE == REMOTE_EVENT_PACKET_SUBSCRIBE,
              "SUBSCRIBE packet type mismatch");
static_assert((uint8_t)PacketType::UNSUBSCRIBE ==
                  REMOTE_EVENT_PACKET_UNSUBSCRIBE,
              "UNSUBSCRIBE packet type mismatch");
static_assert((uint8_t)PacketType::EVENT == REMOTE_EVENT_PACKET_EVENT,
              "EVENT packet type mismatch");
static_assert(REMOTE_EVENT_MAX_FRAME_SIZE <= PACKET_BUFFER_SIZE,
              "EVENT frame must fit the shared packet buffer");

uint16_t readU16LE(const uint8_t* data) {
  return (uint16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));
}

void writeU16LE(uint8_t* data, uint16_t value) {
  data[0] = (uint8_t)(value & 0xff);
  data[1] = (uint8_t)((value >> 8) & 0xff);
}

uint32_t readU32LE(const uint8_t* data) {
  return (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
         ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

void writeU32LE(uint8_t* data, uint32_t value) {
  data[0] = (uint8_t)(value & 0xff);
  data[1] = (uint8_t)((value >> 8) & 0xff);
  data[2] = (uint8_t)((value >> 16) & 0xff);
  data[3] = (uint8_t)((value >> 24) & 0xff);
}

uint32_t readU32BE(const uint8_t* data) {
  return ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
         ((uint32_t)data[2] << 8) | data[3];
}

void writeU32BE(uint8_t* data, uint32_t value) {
  data[0] = (uint8_t)((value >> 24) & 0xff);
  data[1] = (uint8_t)((value >> 16) & 0xff);
  data[2] = (uint8_t)((value >> 8) & 0xff);
  data[3] = (uint8_t)(value & 0xff);
}

void writeHeader(uint8_t* out, uint8_t type, uint32_t sourceId) {
  out[0] = type;
  writeU32BE(out + 1, sourceId);
}

bool decodeHeader(const uint8_t* data, size_t length, uint8_t expectedType,
                  uint32_t& sourceId, uint32_t& targetId) {
  if (!data || length < kHeaderSize + 4) return false;
  if (data[0] != expectedType) return false;
  sourceId = readU32BE(data + 1);
  if (!remoteEventValidDeviceId(sourceId)) return false;
  targetId = readU32LE(data + kHeaderSize);
  if (!remoteEventValidDeviceId(targetId)) return false;
  return true;
}

}  // namespace

bool remoteEventNameValid(const char* name, size_t length) {
  if (!name || length == 0 || length > REMOTE_EVENT_NAME_MAX) return false;
  for (size_t i = 0; i < length; i++) {
    const uint8_t c = (uint8_t)name[i];
    if (c >= (uint8_t)'a' && c <= (uint8_t)'z') continue;
    if (c == (uint8_t)'_') continue;
    if (i == 0) return false;
    if (c >= (uint8_t)'0' && c <= (uint8_t)'9') continue;
    if (c == (uint8_t)'-') continue;
    return false;
  }
  return true;
}

bool remoteEventNameValid(const char* name) {
  if (!name) return false;
  size_t length = 0;
  while (name[length] != '\0') {
    if (length >= REMOTE_EVENT_NAME_MAX) return false;
    length++;
  }
  return remoteEventNameValid(name, length);
}

void remoteEventNameStore(char out[REMOTE_EVENT_NAME_MAX], const char* name,
                          uint8_t length) {
  if (!out) return;
  memset(out, 0, REMOTE_EVENT_NAME_MAX);
  if (!name || length == 0) return;
  const size_t copyLength =
      length > REMOTE_EVENT_NAME_MAX ? REMOTE_EVENT_NAME_MAX : (size_t)length;
  memcpy(out, name, copyLength);
}

bool remoteEventNameEquals(const char stored[REMOTE_EVENT_NAME_MAX],
                           const char* name, uint8_t length) {
  if (!stored || !name || length == 0 || length > REMOTE_EVENT_NAME_MAX) {
    return false;
  }
  return memcmp(stored, name, length) == 0 &&
         (length == REMOTE_EVENT_NAME_MAX || stored[length] == 0);
}

bool remoteEventValueValid(uint8_t valueType, const uint8_t* payload,
                           uint16_t payloadLen) {
  if (valueType > REMOTE_VALUE_BYTES) return false;
  if (payloadLen > 0 && !payload) return false;
  switch (valueType) {
    case REMOTE_VALUE_TEXT:
      return payloadLen <= MAX_STRING_LEN - 1;
    case REMOTE_VALUE_INT:
    case REMOTE_VALUE_UINT:
    case REMOTE_VALUE_FLOAT:
      return payload && payloadLen == 4;
    case REMOTE_VALUE_BYTES:
      return payloadLen <= MAX_ARRAY_SIZE;
    default:
      return false;
  }
}

size_t encodeRemoteSubscribeFrame(uint8_t* out, size_t capacity,
                                  uint32_t sourceId, uint32_t targetId,
                                  uint8_t lease, uint16_t filter,
                                  const char* name, uint8_t nameLen) {
  if (!out || !remoteEventValidDeviceId(sourceId) ||
      !remoteEventValidDeviceId(targetId)) {
    return 0;
  }
  if (!remoteEventNameValid(name, nameLen)) return 0;
  const size_t total = kHeaderSize + 4 + 1 + 2 + 1 + (size_t)nameLen;
  if (total > capacity) return 0;

  writeHeader(out, REMOTE_EVENT_PACKET_SUBSCRIBE, sourceId);
  size_t pos = kHeaderSize;
  writeU32LE(out + pos, targetId);
  pos += 4;
  out[pos++] = lease;
  writeU16LE(out + pos, filter);
  pos += 2;
  out[pos++] = nameLen;
  memcpy(out + pos, name, nameLen);
  return total;
}

size_t encodeRemoteUnsubscribeFrame(uint8_t* out, size_t capacity,
                                    uint32_t sourceId, uint32_t targetId,
                                    const char* name, uint8_t nameLen) {
  if (!out || !remoteEventValidDeviceId(sourceId) ||
      !remoteEventValidDeviceId(targetId)) {
    return 0;
  }
  if (nameLen > REMOTE_EVENT_NAME_MAX) return 0;
  if (nameLen > 0 && !remoteEventNameValid(name, nameLen)) return 0;
  if (nameLen > 0 && !name) return 0;
  const size_t total = kHeaderSize + 4 + 1 + (size_t)nameLen;
  if (total > capacity) return 0;

  writeHeader(out, REMOTE_EVENT_PACKET_UNSUBSCRIBE, sourceId);
  size_t pos = kHeaderSize;
  writeU32LE(out + pos, targetId);
  pos += 4;
  out[pos++] = nameLen;
  if (nameLen > 0) {
    memcpy(out + pos, name, nameLen);
    pos += nameLen;
  }
  return total;
}

size_t encodeRemoteEventFrame(uint8_t* out, size_t capacity, uint32_t sourceId,
                              uint32_t targetId, const char* name,
                              uint8_t nameLen, const int32_t* args,
                              uint8_t count) {
  if (!out || !remoteEventValidDeviceId(sourceId) ||
      !remoteEventValidDeviceId(targetId)) {
    return 0;
  }
  if (!remoteEventNameValid(name, nameLen)) return 0;
  if (count > REMOTE_EVENT_MAX_ARGS) return 0;
  if (count > 0 && !args) return 0;
  const size_t total = kHeaderSize + 4 + 1 + (size_t)nameLen + 1 + 1 +
                       (size_t)count * sizeof(int32_t);
  if (total > capacity) return 0;

  writeHeader(out, REMOTE_EVENT_PACKET_EVENT, sourceId);
  size_t pos = kHeaderSize;
  writeU32LE(out + pos, targetId);
  pos += 4;
  out[pos++] = nameLen;
  memcpy(out + pos, name, nameLen);
  pos += nameLen;
  out[pos++] = REMOTE_EVENT_KIND_ARGS;
  out[pos++] = count;
  for (uint8_t i = 0; i < count; i++) {
    writeU32LE(out + pos, (uint32_t)args[i]);
    pos += sizeof(int32_t);
  }
  return total;
}

size_t encodeRemoteEventValueFrame(uint8_t* out, size_t capacity,
                                   uint32_t sourceId, uint32_t targetId,
                                   const char* name, uint8_t nameLen,
                                   uint8_t valueType, const uint8_t* payload,
                                   uint16_t payloadLen) {
  if (!out || !remoteEventValidDeviceId(sourceId) ||
      !remoteEventValidDeviceId(targetId)) {
    return 0;
  }
  if (!remoteEventNameValid(name, nameLen)) return 0;
  if (!remoteEventValueValid(valueType, payload, payloadLen)) return 0;
  const size_t total = kHeaderSize + 4 + 1 + (size_t)nameLen + 1 + 1 +
                       (size_t)payloadLen;
  if (total > capacity) return 0;

  writeHeader(out, REMOTE_EVENT_PACKET_EVENT, sourceId);
  size_t pos = kHeaderSize;
  writeU32LE(out + pos, targetId);
  pos += 4;
  out[pos++] = nameLen;
  memcpy(out + pos, name, nameLen);
  pos += nameLen;
  out[pos++] = REMOTE_EVENT_KIND_VALUE;
  out[pos++] = valueType;
  if (payloadLen > 0) {
    memcpy(out + pos, payload, payloadLen);
    pos += payloadLen;
  }
  return total;
}

bool decodeRemoteSubscribeFrame(const uint8_t* data, size_t length,
                                RemoteSubscribePacket& out) {
  out.sourceId = 0;
  out.targetId = 0;
  out.lease = 0;
  out.filter = 0;
  out.nameLen = 0;
  memset(out.name, 0, sizeof(out.name));
  if (!data || length < kHeaderSize + 4 + 1 + 2 + 1) return false;
  if (data[0] != REMOTE_EVENT_PACKET_SUBSCRIBE) return false;

  uint32_t sourceId = 0;
  uint32_t targetId = 0;
  if (!decodeHeader(data, length, REMOTE_EVENT_PACKET_SUBSCRIBE, sourceId,
                    targetId)) {
    return false;
  }
  size_t pos = kHeaderSize + 4;
  const uint8_t lease = data[pos++];
  const uint16_t filter = readU16LE(data + pos);
  pos += 2;
  const uint8_t nameLen = data[pos++];
  if (!remoteEventNameValid((const char*)(data + pos), nameLen)) return false;
  if (length != pos + (size_t)nameLen) return false;

  out.sourceId = sourceId;
  out.targetId = targetId;
  out.lease = lease;
  out.filter = filter;
  out.nameLen = nameLen;
  remoteEventNameStore(out.name, (const char*)(data + pos), nameLen);
  return true;
}

bool decodeRemoteUnsubscribeFrame(const uint8_t* data, size_t length,
                                  RemoteUnsubscribePacket& out) {
  out.sourceId = 0;
  out.targetId = 0;
  out.all = false;
  out.nameLen = 0;
  memset(out.name, 0, sizeof(out.name));
  if (!data || length < kHeaderSize + 4 + 1) return false;
  if (data[0] != REMOTE_EVENT_PACKET_UNSUBSCRIBE) return false;

  uint32_t sourceId = 0;
  uint32_t targetId = 0;
  if (!decodeHeader(data, length, REMOTE_EVENT_PACKET_UNSUBSCRIBE, sourceId,
                    targetId)) {
    return false;
  }
  size_t pos = kHeaderSize + 4;
  const uint8_t nameLen = data[pos++];
  if (nameLen > REMOTE_EVENT_NAME_MAX) return false;
  if (nameLen > 0 &&
      !remoteEventNameValid((const char*)(data + pos), nameLen)) {
    return false;
  }
  if (length != pos + (size_t)nameLen) return false;

  out.sourceId = sourceId;
  out.targetId = targetId;
  out.all = nameLen == 0;
  out.nameLen = nameLen;
  if (nameLen > 0) {
    remoteEventNameStore(out.name, (const char*)(data + pos), nameLen);
  }
  return true;
}

bool decodeRemoteEventFrame(const uint8_t* data, size_t length,
                            RemoteEventPacket& out) {
  out.sourceId = 0;
  out.targetId = 0;
  out.nameLen = 0;
  out.kind = REMOTE_EVENT_KIND_ARGS;
  out.count = 0;
  out.valueType = 0;
  out.payload = nullptr;
  out.payloadLen = 0;
  memset(out.name, 0, sizeof(out.name));
  memset(out.args, 0, sizeof(out.args));
  if (!data || length < kHeaderSize + 4 + 1 + 1) return false;
  if (data[0] != REMOTE_EVENT_PACKET_EVENT) return false;

  uint32_t sourceId = 0;
  uint32_t targetId = 0;
  if (!decodeHeader(data, length, REMOTE_EVENT_PACKET_EVENT, sourceId,
                    targetId)) {
    return false;
  }
  size_t pos = kHeaderSize + 4;
  const uint8_t nameLen = data[pos++];
  if (length < pos + (size_t)nameLen + 1) return false;
  const char* name = (const char*)(data + pos);
  if (!remoteEventNameValid(name, nameLen)) return false;
  pos += nameLen;
  const uint8_t kind = data[pos++];

  uint8_t count = 0;
  uint8_t valueType = 0;
  const uint8_t* payload = nullptr;
  uint16_t payloadLen = 0;

  if (kind == REMOTE_EVENT_KIND_ARGS) {
    if (length < pos + 1) return false;
    count = data[pos++];
    if (count > REMOTE_EVENT_MAX_ARGS) return false;
    const size_t expected = pos + (size_t)count * sizeof(int32_t);
    if (length != expected) return false;
  } else if (kind == REMOTE_EVENT_KIND_VALUE) {
    if (length < pos + 1) return false;
    valueType = data[pos++];
    const size_t rest = length - pos;
    if (rest > 0xFFFFu) return false;
    payloadLen = (uint16_t)rest;
    payload = data + pos;
    if (!remoteEventValueValid(valueType, payload, payloadLen)) return false;
  } else {
    return false;
  }

  out.sourceId = sourceId;
  out.targetId = targetId;
  out.nameLen = nameLen;
  remoteEventNameStore(out.name, name, nameLen);
  out.kind = kind;
  if (kind == REMOTE_EVENT_KIND_ARGS) {
    out.count = count;
    for (uint8_t i = 0; i < count; i++) {
      out.args[i] = (int32_t)readU32LE(data + pos + (size_t)i * 4);
    }
  } else {
    out.valueType = valueType;
    out.payload = payload;
    out.payloadLen = payloadLen;
  }
  return true;
}
