#include "./RemoteEventsInternal.h"

#include <string.h>

// Subscriber side: outgoing subscriptions kept in RAM and lease renewal.
RemoteEventSubscriber::RemoteEventSubscriber() : _count(0) { reset(); }

void RemoteEventSubscriber::reset() {
  memset(_entries, 0, sizeof(_entries));
  _count = 0;
}

bool RemoteEventSubscriber::subscribe(uint32_t peerId, const char* name,
                                      uint8_t nameLen, uint16_t filter,
                                      uint32_t now) {
  if (!remoteEventValidDeviceId(peerId)) return false;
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

size_t RemoteEventSubscriber::update(
    uint32_t now, const PeerKnownCallback& isPeerKnown,
    const SendSubscribeCallback& sendSubscribe) {
  if (!sendSubscribe) return 0;
  size_t sent = 0;
  for (uint8_t i = 0; i < _count; i++) {
    Entry& entry = _entries[i];
    if (!remoteEventDeadlineReached(now, entry.nextRenew)) continue;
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
