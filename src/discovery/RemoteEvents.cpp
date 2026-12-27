#include "./RemoteEvents.h"

#include <string.h>

#include "./protocol/DeviceProtocol.h"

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

bool isValidDeviceId(uint32_t id) {
  return id != 0 && id != BROADCAST_ADDRESS;
}

bool valueToPeerId(const Value& value, uint32_t& peerId) {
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

bool valueToFilter(const Value& value, uint16_t& filter) {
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

bool deadlineReached(uint32_t now, uint32_t deadline) {
  return (int32_t)(now - deadline) >= 0;
}

bool nameEqualsLiteral(const char* name, size_t length, const char* literal) {
  const size_t literalLength = strlen(literal);
  return literalLength == length &&
         memcmp(name, literal, literalLength) == 0;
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
  if (!isValidDeviceId(sourceId)) return false;
  targetId = readU32LE(data + kHeaderSize);
  if (!isValidDeviceId(targetId)) return false;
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

size_t encodeRemoteSubscribeFrame(uint8_t* out, size_t capacity,
                                  uint32_t sourceId, uint32_t targetId,
                                  uint8_t lease, uint16_t filter,
                                  const char* name, uint8_t nameLen) {
  if (!out || !isValidDeviceId(sourceId) || !isValidDeviceId(targetId)) {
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
  if (!out || !isValidDeviceId(sourceId) || !isValidDeviceId(targetId)) {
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
  if (!out || !isValidDeviceId(sourceId) || !isValidDeviceId(targetId)) {
    return 0;
  }
  if (!remoteEventNameValid(name, nameLen)) return 0;
  if (count > REMOTE_EVENT_MAX_ARGS) return 0;
  if (count > 0 && !args) return 0;
  const size_t total = kHeaderSize + 4 + 1 + (size_t)nameLen + 1 +
                       (size_t)count * sizeof(int32_t);
  if (total > capacity) return 0;

  writeHeader(out, REMOTE_EVENT_PACKET_EVENT, sourceId);
  size_t pos = kHeaderSize;
  writeU32LE(out + pos, targetId);
  pos += 4;
  out[pos++] = nameLen;
  memcpy(out + pos, name, nameLen);
  pos += nameLen;
  out[pos++] = count;
  for (uint8_t i = 0; i < count; i++) {
    writeU32LE(out + pos, (uint32_t)args[i]);
    pos += sizeof(int32_t);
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
  out.count = 0;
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
  if (!remoteEventNameValid((const char*)(data + pos), nameLen)) return false;
  if (length < pos + (size_t)nameLen + 1) return false;
  const char* name = (const char*)(data + pos);
  pos += nameLen;
  const uint8_t count = data[pos++];
  if (count > REMOTE_EVENT_MAX_ARGS) return false;
  const size_t expected = pos + (size_t)count * sizeof(int32_t);
  if (length != expected) return false;

  out.sourceId = sourceId;
  out.targetId = targetId;
  out.nameLen = nameLen;
  remoteEventNameStore(out.name, name, nameLen);
  out.count = count;
  for (uint8_t i = 0; i < count; i++) {
    out.args[i] = (int32_t)readU32LE(data + pos + (size_t)i * 4);
  }
  return true;
}

RemoteEventPublisher::RemoteEventPublisher() : _count(0) { reset(); }

void RemoteEventPublisher::reset() {
  memset(_entries, 0, sizeof(_entries));
  memset(_rates, 0, sizeof(_rates));
  _count = 0;
}

bool RemoteEventPublisher::subscribe(uint32_t peerId, const char* name,
                                     uint8_t nameLen, uint16_t filter,
                                     uint8_t leaseSec, uint32_t now) {
  if (!isValidDeviceId(peerId)) return false;
  if (!remoteEventNameValid(name, nameLen)) return false;
  cleanup(now);

  if (leaseSec == 0) leaseSec = REMOTE_EVENT_DEFAULT_LEASE_SEC;
  const uint32_t expiresAt = now + (uint32_t)leaseSec * 1000UL;

  for (uint8_t i = 0; i < _count; i++) {
    Entry& entry = _entries[i];
    if (entry.peerId == peerId &&
        remoteEventNameEquals(entry.name, name, nameLen)) {
      entry.filter = filter;
      entry.expiresAt = expiresAt;
      return true;
    }
  }
  if (_count >= REMOTE_EVENT_MAX_SUBS_IN) return false;

  Entry& entry = _entries[_count++];
  entry.peerId = peerId;
  remoteEventNameStore(entry.name, name, nameLen);
  entry.filter = filter;
  entry.expiresAt = expiresAt;
  return true;
}

bool RemoteEventPublisher::unsubscribe(uint32_t peerId, const char* name,
                                       uint8_t nameLen) {
  if (!isValidDeviceId(peerId)) return false;
  if (nameLen > 0 && !remoteEventNameValid(name, nameLen)) return false;

  bool removed = false;
  for (size_t i = 0; i < _count;) {
    const Entry& entry = _entries[i];
    bool match = entry.peerId == peerId;
    if (match && nameLen > 0) {
      match = remoteEventNameEquals(entry.name, name, nameLen);
    }
    if (match) {
      removeAt(i);
      removed = true;
    } else {
      i++;
    }
  }
  return removed;
}

void RemoteEventPublisher::removePeer(uint32_t peerId) {
  for (size_t i = 0; i < _count;) {
    if (_entries[i].peerId == peerId) {
      removeAt(i);
    } else {
      i++;
    }
  }
}

void RemoteEventPublisher::cleanup(uint32_t now) {
  for (size_t i = 0; i < _count;) {
    if (deadlineReached(now, _entries[i].expiresAt)) {
      removeAt(i);
    } else {
      i++;
    }
  }
}

const RemoteEventPublisher::Entry* RemoteEventPublisher::entryAt(
    size_t index) const {
  if (index >= _count) return nullptr;
  return &_entries[index];
}

void RemoteEventPublisher::removeAt(size_t index) {
  if (index >= _count) return;
  for (size_t i = index; i + 1 < _count; i++) {
    _entries[i] = _entries[i + 1];
  }
  _count--;
}

bool RemoteEventPublisher::matches(const Entry& entry, const char* name,
                                   uint8_t nameLen, uint8_t count,
                                   const int32_t* args) const {
  if (!remoteEventNameEquals(entry.name, name, nameLen)) return false;
  if (entry.filter == REMOTE_EVENT_FILTER_ANY) return true;
  if (count == 0 || !args) return false;
  return args[0] == (int32_t)entry.filter;
}

bool RemoteEventPublisher::allowPeer(uint32_t peerId, uint32_t now) {
  RateEntry* entry = nullptr;
  for (uint8_t i = 0; i < REMOTE_EVENT_RATE_PEERS; i++) {
    if (_rates[i].active && _rates[i].peerId == peerId) {
      entry = &_rates[i];
      break;
    }
  }
  if (!entry) {
    for (uint8_t i = 0; i < REMOTE_EVENT_RATE_PEERS; i++) {
      if (!_rates[i].active) {
        entry = &_rates[i];
        break;
      }
    }
    if (!entry) {
      entry = &_rates[0];
      uint32_t oldestElapsed = now - _rates[0].windowStart;
      for (uint8_t i = 1; i < REMOTE_EVENT_RATE_PEERS; i++) {
        const uint32_t elapsed = now - _rates[i].windowStart;
        if (elapsed > oldestElapsed) {
          oldestElapsed = elapsed;
          entry = &_rates[i];
        }
      }
    }
    entry->active = true;
    entry->peerId = peerId;
    entry->windowStart = now;
    entry->count = 0;
  }

  if (now - entry->windowStart >= REMOTE_EVENT_RATE_WINDOW_MS) {
    entry->windowStart = now;
    entry->count = 0;
  }
  if (entry->count >= REMOTE_EVENT_RATE_LIMIT) return false;
  entry->count++;
  return true;
}

size_t RemoteEventPublisher::publish(const char* name, size_t nameLen,
                                     uint8_t count, const int32_t* args,
                                     uint32_t now,
                                     const DeliveryCallback& deliver) {
  if (!remoteEventNameValid(name, nameLen)) return 0;
  // Transport/internal events must never bounce back over the network.
  if (nameEqualsLiteral(name, nameLen, "udp") ||
      nameEqualsLiteral(name, nameLen, "remote")) {
    return 0;
  }
  cleanup(now);

  const uint8_t clamped =
      count > REMOTE_EVENT_MAX_ARGS ? REMOTE_EVENT_MAX_ARGS : count;
  const int32_t* safeArgs = clamped > 0 ? args : nullptr;
  if (clamped > 0 && !safeArgs) return 0;

  size_t delivered = 0;
  for (uint8_t i = 0; i < _count; i++) {
    const Entry& entry = _entries[i];
    if (!matches(entry, name, (uint8_t)nameLen, clamped, safeArgs)) continue;
    if (!allowPeer(entry.peerId, now)) continue;
    if (deliver) {
      deliver(entry.peerId, name, (uint8_t)nameLen, clamped, safeArgs);
    }
    delivered++;
  }
  return delivered;
}

RemoteEventSubscriber::RemoteEventSubscriber() : _count(0) { reset(); }

void RemoteEventSubscriber::reset() {
  memset(_entries, 0, sizeof(_entries));
  _count = 0;
}

bool RemoteEventSubscriber::subscribe(uint32_t peerId, const char* name,
                                      uint8_t nameLen, uint16_t filter,
                                      uint32_t now) {
  if (!isValidDeviceId(peerId)) return false;
  if (!remoteEventNameValid(name, nameLen)) return false;

  for (uint8_t i = 0; i < _count; i++) {
    Entry& entry = _entries[i];
    if (entry.peerId == peerId &&
        remoteEventNameEquals(entry.name, name, nameLen)) {
      entry.filter = filter;
      entry.nextRenew = now;
      return true;
    }
  }
  if (_count >= REMOTE_EVENT_MAX_SUBS_OUT) return false;

  Entry& entry = _entries[_count++];
  entry.peerId = peerId;
  remoteEventNameStore(entry.name, name, nameLen);
  entry.filter = filter;
  entry.nextRenew = now;
  return true;
}

bool RemoteEventSubscriber::unsubscribe(uint32_t peerId, const char* name,
                                        uint8_t nameLen) {
  if (!isValidDeviceId(peerId)) return false;
  if (nameLen > 0 && !remoteEventNameValid(name, nameLen)) return false;

  bool removed = false;
  for (size_t i = 0; i < _count;) {
    const Entry& entry = _entries[i];
    bool match = entry.peerId == peerId;
    if (match && nameLen > 0) {
      match = remoteEventNameEquals(entry.name, name, nameLen);
    }
    if (match) {
      removeAt(i);
      removed = true;
    } else {
      i++;
    }
  }
  return removed;
}

size_t RemoteEventSubscriber::update(
    uint32_t now, const PeerKnownCallback& isPeerKnown,
    const SendSubscribeCallback& sendSubscribe) {
  if (!sendSubscribe) return 0;
  size_t sent = 0;
  for (uint8_t i = 0; i < _count; i++) {
    Entry& entry = _entries[i];
    if (!deadlineReached(now, entry.nextRenew)) continue;
    if (isPeerKnown && !isPeerKnown(entry.peerId)) continue;
    char name[REMOTE_EVENT_NAME_MAX + 1];
    memcpy(name, entry.name, REMOTE_EVENT_NAME_MAX);
    name[REMOTE_EVENT_NAME_MAX] = '\0';
    uint8_t nameLen = 0;
    while (nameLen < REMOTE_EVENT_NAME_MAX && entry.name[nameLen] != 0) {
      nameLen++;
    }
    if (!sendSubscribe(entry.peerId, name, nameLen, entry.filter,
                       REMOTE_EVENT_DEFAULT_LEASE_SEC)) {
      continue;
    }
    entry.nextRenew = now + REMOTE_EVENT_RENEW_MS;
    sent++;
  }
  return sent;
}

const RemoteEventSubscriber::Entry* RemoteEventSubscriber::entryAt(
    size_t index) const {
  if (index >= _count) return nullptr;
  return &_entries[index];
}

void RemoteEventSubscriber::removeAt(size_t index) {
  if (index >= _count) return;
  for (size_t i = index; i + 1 < _count; i++) {
    _entries[i] = _entries[i + 1];
  }
  _count--;
}

bool remoteEventSubscribeScript(RemoteEventSubscriber& subscriber,
                                uint8_t paramCount, const Value* params,
                                Value& result, uint32_t now) {
  result.type = VAL_INT;
  result.intVal = 0;
  if (!params || paramCount < 2 || paramCount > 3) return true;

  uint32_t peerId = 0;
  if (!valueToPeerId(params[0], peerId)) return true;
  if (params[1].type != VAL_STRING || !params[1].stringVal.data) return true;
  const char* name = params[1].stringVal.data;
  const uint8_t nameLen = params[1].stringVal.len;
  if (!remoteEventNameValid(name, nameLen)) return true;

  uint16_t filter = REMOTE_EVENT_FILTER_ANY;
  if (paramCount == 3 && !valueToFilter(params[2], filter)) return true;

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
  if (!valueToPeerId(params[0], peerId)) return true;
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
