#ifndef VUESP_REMOTE_EVENTS_H
#define VUESP_REMOTE_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include <functional>

#include "../runner/runnerTypes.h"

// Device-to-device event subscriptions over the discovery UDP socket.
// Framing matches USER_* packets: common header (type + source id BE) followed
// by the 4-byte little-endian target id in the payload.
const uint8_t REMOTE_EVENT_PACKET_SUBSCRIBE = 0x08;
const uint8_t REMOTE_EVENT_PACKET_UNSUBSCRIBE = 0x09;
const uint8_t REMOTE_EVENT_PACKET_EVENT = 0x0A;

const size_t REMOTE_EVENT_NAME_MAX = 16;
const uint8_t REMOTE_EVENT_MAX_ARGS = 4;
const uint16_t REMOTE_EVENT_FILTER_ANY = 0xFFFF;
const uint8_t REMOTE_EVENT_DEFAULT_LEASE_SEC = 30;
const uint32_t REMOTE_EVENT_RENEW_MS = 10000;

// Compile-time table limits, overridable at build time:
//   -D VUESP_MAX_EVENT_SUBS_IN=8
//   -D VUESP_MAX_EVENT_SUBS_OUT=4
#ifndef VUESP_MAX_EVENT_SUBS_IN
#if defined(ESP8266)
#define VUESP_MAX_EVENT_SUBS_IN 4
#else
#define VUESP_MAX_EVENT_SUBS_IN 16
#endif
#endif
#if VUESP_MAX_EVENT_SUBS_IN < 1
#error "VUESP_MAX_EVENT_SUBS_IN must be at least 1"
#elif VUESP_MAX_EVENT_SUBS_IN > 255
#error "VUESP_MAX_EVENT_SUBS_IN must be at most 255"
#endif
constexpr uint8_t REMOTE_EVENT_MAX_SUBS_IN = VUESP_MAX_EVENT_SUBS_IN;

#ifndef VUESP_MAX_EVENT_SUBS_OUT
#if defined(ESP8266)
#define VUESP_MAX_EVENT_SUBS_OUT 4
#else
#define VUESP_MAX_EVENT_SUBS_OUT 8
#endif
#endif
#if VUESP_MAX_EVENT_SUBS_OUT < 1
#error "VUESP_MAX_EVENT_SUBS_OUT must be at least 1"
#elif VUESP_MAX_EVENT_SUBS_OUT > 255
#error "VUESP_MAX_EVENT_SUBS_OUT must be at most 255"
#endif
constexpr uint8_t REMOTE_EVENT_MAX_SUBS_OUT = VUESP_MAX_EVENT_SUBS_OUT;

// Outgoing EVENT rate limit per peer: 10 events per 1 s window, excess is
// dropped. The window table is bounded; the oldest peer entry is reused.
const uint8_t REMOTE_EVENT_RATE_LIMIT = 10;
const uint32_t REMOTE_EVENT_RATE_WINDOW_MS = 1000;
const uint8_t REMOTE_EVENT_RATE_PEERS = 8;

// Event names follow the same rule as bytecode pack names:
// [a-z_][a-z0-9_-]{0,15}, lowercase only, 1..16 bytes.
bool remoteEventNameValid(const char* name, size_t length);
bool remoteEventNameValid(const char* name);
void remoteEventNameStore(char out[REMOTE_EVENT_NAME_MAX], const char* name,
                          uint8_t length);
bool remoteEventNameEquals(const char stored[REMOTE_EVENT_NAME_MAX],
                           const char* name, uint8_t length);

struct RemoteSubscribePacket {
  uint32_t sourceId;
  uint32_t targetId;
  uint8_t lease;
  uint16_t filter;
  char name[REMOTE_EVENT_NAME_MAX];
  uint8_t nameLen;
};

struct RemoteUnsubscribePacket {
  uint32_t sourceId;
  uint32_t targetId;
  bool all;
  char name[REMOTE_EVENT_NAME_MAX];
  uint8_t nameLen;
};

struct RemoteEventPacket {
  uint32_t sourceId;
  uint32_t targetId;
  char name[REMOTE_EVENT_NAME_MAX];
  uint8_t nameLen;
  uint8_t count;
  int32_t args[REMOTE_EVENT_MAX_ARGS];
};

// Max EVENT frame is 5 (header) + 4 (target) + 1 (nameLen) + 16 (name) +
// 1 (count) + 4 * 4 (args) = 43 bytes.
const size_t REMOTE_EVENT_MAX_FRAME_SIZE = 43;

size_t encodeRemoteSubscribeFrame(uint8_t* out, size_t capacity,
                                  uint32_t sourceId, uint32_t targetId,
                                  uint8_t lease, uint16_t filter,
                                  const char* name, uint8_t nameLen);
size_t encodeRemoteUnsubscribeFrame(uint8_t* out, size_t capacity,
                                    uint32_t sourceId, uint32_t targetId,
                                    const char* name, uint8_t nameLen);
size_t encodeRemoteEventFrame(uint8_t* out, size_t capacity, uint32_t sourceId,
                              uint32_t targetId, const char* name,
                              uint8_t nameLen, const int32_t* args,
                              uint8_t count);

bool decodeRemoteSubscribeFrame(const uint8_t* data, size_t length,
                                RemoteSubscribePacket& out);
bool decodeRemoteUnsubscribeFrame(const uint8_t* data, size_t length,
                                  RemoteUnsubscribePacket& out);
bool decodeRemoteEventFrame(const uint8_t* data, size_t length,
                            RemoteEventPacket& out);

// Publisher side: incoming subscriptions stored per peer/event name.
// Entries are cleaned up on lease expiry and when discovery reports peer loss.
class RemoteEventPublisher {
 public:
  struct Entry {
    uint32_t peerId;
    char name[REMOTE_EVENT_NAME_MAX];
    uint16_t filter;
    uint32_t expiresAt;
  };

  using DeliveryCallback = std::function<void(uint32_t peerId, const char* name,
                                              uint8_t nameLen, uint8_t count,
                                              const int32_t* args)>;

  RemoteEventPublisher();

  void reset();
  bool subscribe(uint32_t peerId, const char* name, uint8_t nameLen,
                 uint16_t filter, uint8_t leaseSec, uint32_t now);
  // Empty name (nameLen == 0) removes all subscriptions of that peer.
  bool unsubscribe(uint32_t peerId, const char* name, uint8_t nameLen);
  void removePeer(uint32_t peerId);
  void cleanup(uint32_t now);

  // Publishes a VM-emitted event to matching subscribers. `udp` and `remote`
  // are never forwarded to prevent loops. Returns the number of deliveries
  // passed to `deliver`.
  size_t publish(const char* name, size_t nameLen, uint8_t count,
                 const int32_t* args, uint32_t now,
                 const DeliveryCallback& deliver);

  size_t count() const { return _count; }
  const Entry* entryAt(size_t index) const;

 private:
  struct RateEntry {
    bool active;
    uint32_t peerId;
    uint32_t windowStart;
    uint8_t count;
  };

  bool allowPeer(uint32_t peerId, uint32_t now);
  bool matches(const Entry& entry, const char* name, uint8_t nameLen,
               uint8_t count, const int32_t* args) const;
  void removeAt(size_t index);

  Entry _entries[REMOTE_EVENT_MAX_SUBS_IN];
  uint8_t _count;
  RateEntry _rates[REMOTE_EVENT_RATE_PEERS];
};

// Subscriber side: outgoing subscriptions. `nextRenew` is 0/expired until the
// peer appears in discovery; entries are kept in RAM only (never flash).
class RemoteEventSubscriber {
 public:
  struct Entry {
    uint32_t peerId;
    char name[REMOTE_EVENT_NAME_MAX];
    uint16_t filter;
    uint32_t nextRenew;
  };

  using PeerKnownCallback = std::function<bool(uint32_t peerId)>;
  using SendSubscribeCallback = std::function<bool(
      uint32_t peerId, const char* name, uint8_t nameLen, uint16_t filter,
      uint8_t leaseSec)>;

  RemoteEventSubscriber();

  void reset();
  bool subscribe(uint32_t peerId, const char* name, uint8_t nameLen,
                 uint16_t filter, uint32_t now);
  // Empty name (nameLen == 0) removes all subscriptions of that peer.
  bool unsubscribe(uint32_t peerId, const char* name, uint8_t nameLen);

  // Sends SUBSCRIBE for entries whose renewal window elapsed and whose peer is
  // known. Missing peers stay pending until they appear in discovery.
  size_t update(uint32_t now, const PeerKnownCallback& isPeerKnown,
                const SendSubscribeCallback& sendSubscribe);

  size_t count() const { return _count; }
  const Entry* entryAt(size_t index) const;

 private:
  void removeAt(size_t index);

  Entry _entries[REMOTE_EVENT_MAX_SUBS_OUT];
  uint8_t _count;
};

// Script-facing subscribe(peer, name[, filter]) and unsubscribe(peer[, name])
// helpers. Both fill `result` with 1 on success and 0 on invalid arguments or
// a missing entry, and return true so the script call itself does not fail.
bool remoteEventSubscribeScript(RemoteEventSubscriber& subscriber,
                                uint8_t paramCount, const Value* params,
                                Value& result, uint32_t now);
bool remoteEventUnsubscribeScript(RemoteEventSubscriber& subscriber,
                                  uint8_t paramCount, const Value* params,
                                  Value& result);

#endif
