#include "./RemoteEventsInternal.h"

#include <string.h>

// Publisher side: incoming event subscriptions, lease expiry, per-peer rate
// limiting and delivery to matching subscribers.
RemoteEventPublisher::RemoteEventPublisher() : _count(0) { reset(); }

void RemoteEventPublisher::reset() {
  memset(_entries, 0, sizeof(_entries));
  memset(_rates, 0, sizeof(_rates));
  _count = 0;
}

bool RemoteEventPublisher::subscribe(uint32_t peerId, const char* name,
                                     uint8_t nameLen, uint16_t filter,
                                     uint8_t leaseSec, uint32_t now) {
  if (!remoteEventValidDeviceId(peerId)) return false;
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
  if (!remoteEventValidDeviceId(peerId)) return false;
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
    if (remoteEventDeadlineReached(now, _entries[i].expiresAt)) {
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
  if (remoteEventNameEqualsLiteral(name, nameLen, "udp") ||
      remoteEventNameEqualsLiteral(name, nameLen, "remote")) {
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

size_t RemoteEventPublisher::publishTyped(
    const char* name, size_t nameLen, uint8_t valueType, const uint8_t* payload,
    uint16_t payloadLen, uint32_t now, const TypedDeliveryCallback& deliver) {
  if (!remoteEventNameValid(name, nameLen)) return 0;
  // Transport/internal events must never bounce back over the network.
  if (remoteEventNameEqualsLiteral(name, nameLen, "udp") ||
      remoteEventNameEqualsLiteral(name, nameLen, "remote")) {
    return 0;
  }
  if (!remoteEventValueValid(valueType, payload, payloadLen)) return 0;
  cleanup(now);

  size_t delivered = 0;
  for (uint8_t i = 0; i < _count; i++) {
    const Entry& entry = _entries[i];
    if (!remoteEventNameEquals(entry.name, name, (uint8_t)nameLen)) continue;
    if (!allowPeer(entry.peerId, now)) continue;
    if (deliver) {
      deliver(entry.peerId, name, (uint8_t)nameLen, valueType, payload,
              payloadLen);
    }
    delivered++;
  }
  return delivered;
}
