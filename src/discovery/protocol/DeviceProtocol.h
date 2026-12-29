#ifndef DEVICE_PROTOCOL_H
#define DEVICE_PROTOCOL_H

#ifdef ARDUINO
#include <Arduino.h>
#else
#include "../../tests/arduino_stub.h"
#endif
#include <stdint.h>

#include <functional>

#include "../RemoteEvents.h"

const uint32_t BROADCAST_ADDRESS = 0xFFFFFFFF;

// UDP discovery announce packet (8 bytes, all multi-byte fields big-endian):
//   [0]     ANNOUNCE_PACKET_TYPE (0x07)
//   [1..4]  device id
//   [5]     device kind (ANNOUNCE_KIND_VUESP_ESP)
//   [6..7]  HTTP port (ANNOUNCE_HTTP_PORT)
// Packet type 0x07 is intentionally outside PacketType: PacketType covers
// payload-carrying protocol frames, while announce has a fixed own layout.
constexpr uint8_t ANNOUNCE_PACKET_TYPE = 0x07;
constexpr uint8_t ANNOUNCE_KIND_VUESP_ESP = 1;
constexpr uint8_t ANNOUNCE_KIND_VUESP_ANDROID = 2;
constexpr uint16_t ANNOUNCE_HTTP_PORT = 80;
constexpr size_t ANNOUNCE_PACKET_SIZE = 8;

struct AnnouncePacket {
  uint32_t deviceId;
  uint8_t kind;
  uint16_t httpPort;

  AnnouncePacket() : deviceId(0), kind(0), httpPort(0) {}
};

bool encodeAnnouncePacket(uint8_t* out, size_t outLength, uint32_t deviceId,
                          uint8_t kind, uint16_t httpPort);
// Validates packet type, exact 8-byte length and device id (not 0 / broadcast).
bool decodeAnnouncePacket(const uint8_t* data, size_t length, AnnouncePacket& out);

const uint32_t DEFAULT_ANNOUNCE_INTERVAL = 5000;
const uint32_t DEFAULT_PEER_TIMEOUT = 15000;
const uint32_t DEFAULT_ANNOUNCE_JITTER = 500;

const size_t PACKET_HEADER_SIZE = 5;

// 576 B — минимальный буфер сборки IPv4. Хватает на announce и текст скрипта
// (строка до 255 байт), при этом не держим 1500 B на стеке ESP8266.
const size_t PACKET_BUFFER_SIZE = 576;

// Размер таблицы пиров discovery. Переопределяется при сборке:
//   -D VUESP_MAX_PEERS=8
#ifndef VUESP_MAX_PEERS
#define VUESP_MAX_PEERS 20
#endif
#if VUESP_MAX_PEERS < 1
#error "VUESP_MAX_PEERS must be at least 1"
#elif VUESP_MAX_PEERS > 255
#error "VUESP_MAX_PEERS must be at most 255"
#endif
constexpr uint8_t MAX_PEERS = VUESP_MAX_PEERS;

enum class PacketType : uint8_t {
  TEXT = 0x00,
  BINARY = 0x01,
  USER_TEXT = 0x02,
  USER_INT = 0x03,
  USER_UINT = 0x04,
  USER_FLOAT = 0x05,
  USER_BYTES = 0x06,
  SUBSCRIBE = 0x08,
  UNSUBSCRIBE = 0x09,
  EVENT = 0x0A
};

inline bool isUserPacket(PacketType type) {
  return type == PacketType::USER_TEXT || type == PacketType::USER_INT ||
         type == PacketType::USER_UINT || type == PacketType::USER_FLOAT ||
         type == PacketType::USER_BYTES;
}

enum class DeviceStatus : uint8_t {
  OFFLINE = 0,
  ONLINE = 1
};

struct PeerInfo {
  uint32_t id;
  uint32_t address;
  uint32_t lastSeen;
  uint8_t status;

  PeerInfo() : id(0), address(0), lastSeen(0), status(0) {}
  PeerInfo(uint32_t i, uint32_t a) : id(i), address(a), lastSeen(millis()), status(1) {}
};

struct OutgoingPacket {
  const uint8_t* data;
  size_t length;
  uint32_t targetAddress;
  PacketType type;
};

class DeviceProtocol {
 public:
  using SendCallback = std::function<bool(const OutgoingPacket& packet)>;
  using PeerDiscoveredCallback = std::function<void(const PeerInfo& peer)>;
  using PeerLostCallback = std::function<void(const PeerInfo& peer)>;
  using TextReceivedCallback = std::function<void(uint32_t senderId, const String& text)>;
  using RawTextReceivedCallback = std::function<void(uint32_t senderId, const uint8_t* data,
                                                     size_t length)>;
  using RawTextWriter = size_t (*)(uint8_t* out, size_t capacity, void* context);
  using BinaryReceivedCallback = std::function<void(uint32_t senderId, const uint8_t* data, size_t length)>;
  using UserPacketCallback = std::function<void(uint32_t senderId, PacketType type,
                                                const uint8_t* data, size_t length)>;
  using RemoteSubscribeCallback =
      std::function<void(uint32_t senderId, const RemoteSubscribePacket& packet)>;
  using RemoteUnsubscribeCallback =
      std::function<void(uint32_t senderId, const RemoteUnsubscribePacket& packet)>;
  using RemoteEventCallback =
      std::function<void(uint32_t senderId, const RemoteEventPacket& packet)>;

  DeviceProtocol();

  void setup(uint32_t myId);

  void onSend(SendCallback callback);
  void onPeerDiscovered(PeerDiscoveredCallback callback);
  void onPeerLost(PeerLostCallback callback);
  void onTextReceived(TextReceivedCallback callback);
  void onRawText(RawTextReceivedCallback callback);
  void onBinaryReceived(BinaryReceivedCallback callback);
  void onUserPacket(UserPacketCallback callback);
  void onRemoteSubscribe(RemoteSubscribeCallback callback);
  void onRemoteUnsubscribe(RemoteUnsubscribeCallback callback);
  void onRemoteEvent(RemoteEventCallback callback);

  bool sendText(uint32_t peerId, const String& text);
  // Raw TEXT send: unicast only to a known peer, never broadcast.
  bool sendRawText(uint32_t peerId, const uint8_t* data, size_t length);
  // Builds the TEXT payload directly in the shared TX buffer and sends it
  // unicast to a known peer. The writer returns the payload length (0 fails).
  bool sendRawText(uint32_t peerId, RawTextWriter writer, void* context);
  bool sendBinary(uint32_t peerId, const uint8_t* data, size_t length);
  bool sendUser(uint32_t peerId, PacketType type, const uint8_t* data,
                size_t length);
  // Remote event subscription packets, unicast only to a known peer.
  bool sendSubscribe(uint32_t peerId, uint8_t lease, uint16_t filter,
                     const char* name, uint8_t nameLen);
  bool sendUnsubscribe(uint32_t peerId, const char* name, uint8_t nameLen);
  bool sendEvent(uint32_t peerId, const char* name, uint8_t nameLen,
                 const int32_t* args, uint8_t count);
  bool sendEventValue(uint32_t peerId, const char* name, uint8_t nameLen,
                      uint8_t valueType, const uint8_t* payload,
                      uint16_t payloadLen);
  bool sendAnnounce();

  void handleIncomingData(uint32_t senderAddress, const uint8_t* data, size_t length);

  const PeerInfo* getPeer(uint32_t id) const;
  const PeerInfo* getPeerByIndex(size_t index) const;
  size_t getPeerCount() const;
  void forEachPeer(std::function<void(const PeerInfo& peer)> callback) const;

  void update();

  void setAnnounceInterval(uint32_t ms);
  void setPeerTimeout(uint32_t ms);
  void setAnnounceJitter(uint32_t maxMs);

 private:
  uint32_t _myId;
  bool _initialized;

  SendCallback _sendCallback;
  PeerDiscoveredCallback _peerDiscoveredCallback;
  PeerLostCallback _peerLostCallback;
  TextReceivedCallback _textReceivedCallback;
  RawTextReceivedCallback _rawTextReceivedCallback;
  BinaryReceivedCallback _binaryReceivedCallback;
  UserPacketCallback _userPacketCallback;
  RemoteSubscribeCallback _remoteSubscribeCallback;
  RemoteUnsubscribeCallback _remoteUnsubscribeCallback;
  RemoteEventCallback _remoteEventCallback;

  PeerInfo _peers[MAX_PEERS];
  uint8_t _peerCount;

  PeerInfo* findPeer(uint32_t id);
  const PeerInfo* findPeer(uint32_t id) const;
  PeerInfo* touchPeer(uint32_t senderId, uint32_t senderAddress);

  uint32_t _announceInterval = DEFAULT_ANNOUNCE_INTERVAL;
  uint32_t _peerTimeout = DEFAULT_PEER_TIMEOUT;
  uint32_t _announceJitter = DEFAULT_ANNOUNCE_JITTER;

  DeviceStatus _deviceStatus;
  uint32_t _lastAnnounceTime;

  OutgoingPacket preparePacket(uint32_t targetId, PacketType type,
                               const uint8_t* payload, size_t payloadLength);
  bool sendRawTextBuffer(uint32_t peerId, size_t payloadLength);

  uint8_t _txBuffer[PACKET_BUFFER_SIZE];
};

#endif