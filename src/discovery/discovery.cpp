#include "./discovery.h"

#include <string.h>

#include "../const/features.h"
#include "../utils/log.h"
#if VUESP_SCRIPT
#include "../generated/scriptEventsText.h"
#include "../runner/bytecode/BytecodeService.h"
#endif
#if VUESP_DISCOVERY
#include "./PeerRpcHttp.h"
#endif

#define UDP_PACKETS_PER_LOOP 4

DeviceProtocol protocol;
TextRpc textRpc;
RemoteEventPublisher eventPublisher;
RemoteEventSubscriber eventSubscriber;

Discovery discovery = {
    KEY_DISCOVERY,
};
uint8_t total = 0;
uint32_t lastTimeDiscovery = 0;
uint32_t lastTimeProtocol = 0;
WiFiUDP udp;

#if VUESP_SCRIPT
static constexpr uint8_t kUdpRateLimit = 10;
static uint8_t udpEventId = 0;
static uint32_t udpRateWindow = 0;
static uint8_t udpRateCount = 0;

// Shared typed payload of the active UDP packet or remote EVENT value.
static const uint8_t* typedData = nullptr;
static uint16_t typedDataLen = 0;
static uint8_t typedDataType = REMOTE_VALUE_TEXT;
static uint32_t typedDataPeer = 0;
static bool typedDataFromUdp = false;
static char typedDataName[REMOTE_EVENT_NAME_MAX + 1] = {0};
static bool typedDataActive = false;
#endif

// Shared receive buffer instead of a 1500-byte local in udpReceive(): the
// ESP8266 has only ~1.5-2 KB of free stack.
static uint8_t rxBuffer[PACKET_BUFFER_SIZE];

bool udpSendPacket(const uint8_t* data, size_t length, uint32_t targetAddress) {
  IPAddress targetIp(targetAddress);
  udp.beginPacket(targetIp, settings.discoveryPort);
  udp.write(data, length);
  bool ok = udp.endPacket();
  // Serial.printf("[SEND] %d bytes -> %s:%d\n", length, targetIp.toString().c_str(), settings.discoveryPort);
  return ok;
}

void udpReceive() {
  // Bound the work per loop: a discovery flood must not stretch the iteration.
  for (uint8_t i = 0; i < UDP_PACKETS_PER_LOOP; i++) {
    const int packetSize = udp.parsePacket();
    if (packetSize <= 0) return;

    IPAddress senderIp = udp.remoteIP();
    const int len = udp.read(rxBuffer, sizeof(rxBuffer));

    if (packetSize > (int)sizeof(rxBuffer)) {
      while (udp.available() > 0) udp.read();
      continue;
    }

    if (len > 0) protocol.handleIncomingData((uint32_t)senderIp, rxBuffer, (size_t)len);
#if VUESP_SCRIPT
    // Keep rxBuffer intact while an event handler using its payload is active.
    if (typedDataActive) return;
#endif
  }
}

void sendPeer(const PeerInfo& peer) {
  discovery.id = peer.id;
  discovery.ip = peer.address;
  discovery.lastSeen = peer.lastSeen;
  discovery.status = peer.status;
  wsSendAll((uint8_t*)&discovery, sizeof(discovery));
}

#if VUESP_SCRIPT
static uint8_t packetTypeToValueType(PacketType type) {
  switch (type) {
    case PacketType::USER_TEXT:
      return REMOTE_VALUE_TEXT;
    case PacketType::USER_INT:
      return REMOTE_VALUE_INT;
    case PacketType::USER_UINT:
      return REMOTE_VALUE_UINT;
    case PacketType::USER_FLOAT:
      return REMOTE_VALUE_FLOAT;
    case PacketType::USER_BYTES:
      return REMOTE_VALUE_BYTES;
    default:
      return REMOTE_VALUE_TEXT;
  }
}

static uint32_t readLe32(const uint8_t* data) {
  return (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
         ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

static void writeLe32(uint8_t* data, uint32_t value) {
  data[0] = (uint8_t)(value & 0xff);
  data[1] = (uint8_t)((value >> 8) & 0xff);
  data[2] = (uint8_t)((value >> 16) & 0xff);
  data[3] = (uint8_t)((value >> 24) & 0xff);
}

struct TypedValueBuffer {
  uint8_t valueType;
  const uint8_t* payload;
  uint16_t payloadLen;
  uint8_t storage[4];
};

static bool encodeTypedValue(const Value& value, TypedValueBuffer& out) {
  out.valueType = REMOTE_VALUE_TEXT;
  out.payload = nullptr;
  out.payloadLen = 0;
  switch (value.type) {
    case VAL_STRING:
      if (!value.stringVal.data) return false;
      if (value.stringVal.len > MAX_STRING_LEN - 1) return false;
      out.valueType = REMOTE_VALUE_TEXT;
      out.payload = (const uint8_t*)value.stringVal.data;
      out.payloadLen = value.stringVal.len;
      break;
    case VAL_INT:
      out.valueType = REMOTE_VALUE_INT;
      writeLe32(out.storage, (uint32_t)value.intVal);
      out.payload = out.storage;
      out.payloadLen = 4;
      break;
    case VAL_UINT:
      out.valueType = REMOTE_VALUE_UINT;
      writeLe32(out.storage, value.uintVal);
      out.payload = out.storage;
      out.payloadLen = 4;
      break;
    case VAL_FLOAT: {
      uint32_t raw = 0;
      memcpy(&raw, &value.floatVal, sizeof(raw));
      out.valueType = REMOTE_VALUE_FLOAT;
      writeLe32(out.storage, raw);
      out.payload = out.storage;
      out.payloadLen = 4;
      break;
    }
    case VAL_ARRAY:
      if (!value.arrayVal.data) return false;
      if (value.arrayVal.len > MAX_ARRAY_SIZE) return false;
      out.valueType = REMOTE_VALUE_BYTES;
      out.payload = value.arrayVal.data;
      out.payloadLen = value.arrayVal.len;
      break;
    default:
      return false;
  }
  return remoteEventValueValid(out.valueType, out.payload, out.payloadLen);
}

static PacketType valueTypeToPacketType(uint8_t valueType) {
  switch (valueType) {
    case REMOTE_VALUE_TEXT:
      return PacketType::USER_TEXT;
    case REMOTE_VALUE_INT:
      return PacketType::USER_INT;
    case REMOTE_VALUE_UINT:
      return PacketType::USER_UINT;
    case REMOTE_VALUE_FLOAT:
      return PacketType::USER_FLOAT;
    case REMOTE_VALUE_BYTES:
      return PacketType::USER_BYTES;
    default:
      return PacketType::TEXT;
  }
}

static void readTypedValue(uint32_t type, Value& result) {
  switch (type) {
    case REMOTE_VALUE_TEXT: {
      const uint16_t max = MAX_STRING_LEN - 1;
      uint8_t len = 0;
      if (typedDataType == REMOTE_VALUE_TEXT && typedData) {
        len = (uint8_t)(typedDataLen > max ? max : typedDataLen);
      }
      result.type = VAL_STRING;
      result.stringVal.data =
          (typedDataType == REMOTE_VALUE_TEXT && typedData)
              ? (const char*)typedData
              : "";
      result.stringVal.len = len;
      return;
    }
    case REMOTE_VALUE_INT: {
      int32_t value = 0;
      if (typedDataType == REMOTE_VALUE_INT && typedData &&
          typedDataLen >= sizeof(value)) {
        const uint32_t raw = readLe32(typedData);
        memcpy(&value, &raw, sizeof(value));
      }
      result.type = VAL_INT;
      result.intVal = value;
      return;
    }
    case REMOTE_VALUE_UINT: {
      uint32_t value = 0;
      if (typedDataType == REMOTE_VALUE_UINT && typedData &&
          typedDataLen >= sizeof(value)) {
        value = readLe32(typedData);
      }
      result.type = VAL_UINT;
      result.uintVal = value;
      return;
    }
    case REMOTE_VALUE_FLOAT: {
      float value = 0;
      if (typedDataType == REMOTE_VALUE_FLOAT && typedData &&
          typedDataLen >= sizeof(value)) {
        const uint32_t raw = readLe32(typedData);
        memcpy(&value, &raw, sizeof(value));
      }
      result.type = VAL_FLOAT;
      result.floatVal = value;
      return;
    }
    case REMOTE_VALUE_BYTES: {
      const uint16_t max = MAX_ARRAY_SIZE;
      uint8_t len = 0;
      if (typedDataType == REMOTE_VALUE_BYTES && typedData) {
        len = (uint8_t)(typedDataLen > max ? max : typedDataLen);
      }
      result.type = VAL_ARRAY;
      result.arrayVal.data =
          (typedDataType == REMOTE_VALUE_BYTES && typedData) ? typedData
                                                             : nullptr;
      result.arrayVal.len = len;
      return;
    }
    default:
      result.type = VAL_UINT;
      result.uintVal = 0;
      return;
  }
}

bool udpHandler(uint8_t paramCount, const Value* params, Value& result, void* userData) {
  if (paramCount < 2) return false;

  TypedValueBuffer encoded;
  if (!encodeTypedValue(params[1], encoded)) return false;
  const PacketType type = valueTypeToPacketType(encoded.valueType);
  if (!isUserPacket(type)) return false;

  result.type = VAL_INT;
  result.intVal =
      protocol.sendUser(params[0].uintVal, type, encoded.payload,
                        encoded.payloadLen)
          ? 1
          : 0;
  return true;
}

static bool subscribeHandler(uint8_t paramCount, const Value* params,
                             Value& result, void*) {
  return remoteEventSubscribeScript(eventSubscriber, paramCount, params, result,
                                    millis());
}

static bool unsubscribeHandler(uint8_t paramCount, const Value* params,
                               Value& result, void*) {
  return remoteEventUnsubscribeScript(eventSubscriber, paramCount, params,
                                      result);
}

static uint8_t scriptFunctionId(const char* name) {
  if (!name) return 0;
  for (uint8_t i = 0; i < kScriptFunctionCount; i++) {
    if (kScriptFunctions[i].name && strcmp(kScriptFunctions[i].name, name) == 0) {
      return kScriptFunctions[i].id;
    }
  }
  return 0;
}

static bool getDataHandler(uint8_t paramCount, const Value* params,
                           Value& result, void*) {
  if (paramCount < 1) return false;

  uint32_t type = 0;
  if (params[0].type == VAL_UINT) {
    type = params[0].uintVal;
  } else if (params[0].type == VAL_INT) {
    type = (uint32_t)params[0].intVal;
  } else {
    return false;
  }

  readTypedValue(type, result);
  return true;
}

static bool emitHandler(uint8_t paramCount, const Value* params, Value& result,
                        void*) {
  result.type = VAL_INT;
  result.intVal = 0;
  if (!params || paramCount != 2) return true;
  if (params[0].type != VAL_STRING || !params[0].stringVal.data) return true;
  const char* name = params[0].stringVal.data;
  const uint8_t nameLen = params[0].stringVal.len;
  if (!remoteEventNameValid(name, nameLen)) return true;

  TypedValueBuffer encoded;
  if (!encodeTypedValue(params[1], encoded)) return true;
  const size_t delivered = eventPublisher.publishTyped(
      name, nameLen, encoded.valueType, encoded.payload, encoded.payloadLen,
      millis(),
      [](uint32_t peerId, const char* eventName, uint8_t eventNameLen,
         uint8_t valueType, const uint8_t* payload, uint16_t payloadLen) {
        protocol.sendEventValue(peerId, eventName, eventNameLen, valueType,
                                payload, payloadLen);
      });
  result.intVal = (int32_t)delivered;
  return true;
}
#endif

void setupDiscovery() {
#if VUESP_SCRIPT
  if (kScriptEventsPageCount > 0) {
    textRpc.registerEventsList(kScriptEventsPages, kScriptEventsPageCount);
  }
#endif
  if (!settings.discovery) return;
  udp.begin(settings.discoveryPort);
#if VUESP_SCRIPT
  udpEventId = 0;
  for (uint8_t i = 0; i < kScriptEventCount; i++) {
    if (strcmp(kScriptEvents[i].name, "udp") == 0) {
      udpEventId = kScriptEvents[i].id;
      break;
    }
  }
#endif

  protocol.setup(infoFS.id);
  eventPublisher.reset();
  eventSubscriber.reset();

  protocol.onSend([](const OutgoingPacket& p) {
    return udpSendPacket(p.data, p.length, p.targetAddress);
  });

  protocol.onPeerDiscovered([](const PeerInfo& peer) {
    sendPeer(peer);
  });

  protocol.onPeerLost([](const PeerInfo& peer) {
    eventPublisher.removePeer(peer.id);
    sendPeer(peer);
  });

  protocol.onRemoteSubscribe(
      [](uint32_t senderId, const RemoteSubscribePacket& packet) {
        eventPublisher.subscribe(senderId, packet.name, packet.nameLen,
                                 packet.filter, packet.lease, millis());
      });
  protocol.onRemoteUnsubscribe(
      [](uint32_t senderId, const RemoteUnsubscribePacket& packet) {
        eventPublisher.unsubscribe(senderId, packet.name, packet.nameLen);
      });
  protocol.onRemoteEvent(
      [](uint32_t senderId, const RemoteEventPacket& packet) {
#if VUESP_SCRIPT
        char name[REMOTE_EVENT_NAME_MAX + 1];
        memcpy(name, packet.name, packet.nameLen);
        name[packet.nameLen] = '\0';
        if (packet.kind == REMOTE_EVENT_KIND_VALUE) {
          typedData = packet.payload;
          typedDataLen = packet.payloadLen;
          typedDataType = packet.valueType;
          typedDataPeer = senderId;
          typedDataFromUdp = false;
          memset(typedDataName, 0, sizeof(typedDataName));
          memcpy(typedDataName, packet.name, packet.nameLen);
          typedDataName[packet.nameLen] = '\0';
          const int32_t params[2] = {(int32_t)packet.valueType,
                                     (int32_t)packet.payloadLen};
          typedDataActive =
              bytecodeService.vm().emitRemoteEvent(senderId, name, 2, params);
        } else {
          int32_t params[MAX_EVENT_PARAMS] = {0};
          uint8_t count = 0;
          for (uint8_t i = 0;
               i < packet.count && i < REMOTE_EVENT_MAX_ARGS &&
               count < MAX_EVENT_PARAMS;
               i++) {
            params[count++] = packet.args[i];
          }
          bytecodeService.vm().emitRemoteEvent(senderId, name, count, params);
        }
#else
        (void)senderId;
        (void)packet;
#endif
      });

  protocol.onRawText([](uint32_t senderId, const uint8_t* data, size_t len) {
    if (textRpc.handle(protocol, senderId, data, len)) return;
#if VUESP_DISCOVERY
    if (handlePeerRpcText(senderId, data, len)) return;
#endif
#if VUESP_LOG_LEVEL >= 2
    VUESP_LOG(2, "TEXT from 0x%08X: %.*s\n", senderId, (int)len,
              (const char*)data);
#else
    (void)senderId;
    (void)data;
    (void)len;
#endif
  });

  protocol.onBinaryReceived([](uint32_t senderId, const uint8_t* data, size_t len) {
    // Serial.printf("BINARY from 0x%08X, %d bytes: ", senderId, len);
    // for (size_t i = 0; i < len; i++) Serial.printf("%02X ", data[i]);
    // Serial.println();
  });

  protocol.onUserPacket([](uint32_t senderId, PacketType type, const uint8_t* data,
                           size_t len) {
#if VUESP_SCRIPT
    const uint32_t now = millis();
    if (now - udpRateWindow >= 1000) {
      udpRateWindow = now;
      udpRateCount = 0;
    }
    if (udpRateCount >= kUdpRateLimit) return;
    udpRateCount++;

    if (!udpEventId || !bytecodeService.vm().hasEventHandler(udpEventId)) return;

    typedData = data;
    typedDataLen = (uint16_t)(len > 0xffff ? 0xffff : len);
    typedDataType = packetTypeToValueType(type);
    typedDataPeer = senderId;
    typedDataFromUdp = true;
    typedDataName[0] = '\0';

    const int32_t params[3] = {(int32_t)senderId, (int32_t)typedDataType,
                               (int32_t)typedDataLen};
    typedDataActive = bytecodeService.vm().emitEvent(udpEventId, 3, params);
#else
    (void)senderId;
    (void)type;
    (void)data;
    (void)len;
#endif
  });
#if VUESP_SCRIPT
  const uint8_t udpFunctionId = scriptFunctionId("udp");
  if (udpFunctionId) {
    bytecodeService.vm().registerFunction(udpFunctionId, udpHandler);
  }
  const uint8_t getDataId = scriptFunctionId("getData");
  if (getDataId) {
    bytecodeService.vm().registerFunction(getDataId, getDataHandler);
  }
  const uint8_t emitId = scriptFunctionId("emit");
  if (emitId) {
    bytecodeService.vm().registerFunction(emitId, emitHandler);
  }
  const uint8_t subscribeId = scriptFunctionId("subscribe");
  if (subscribeId) {
    bytecodeService.vm().registerFunction(subscribeId, subscribeHandler);
  }
  const uint8_t unsubscribeId = scriptFunctionId("unsubscribe");
  if (unsubscribeId) {
    bytecodeService.vm().registerFunction(unsubscribeId, unsubscribeHandler);
  }
  bytecodeService.vm().setEventObserver(
      [](const char* name, uint8_t paramCount, const int32_t* params) {
        if (!name) return;
        eventPublisher.publish(
            name, strlen(name), paramCount, params, millis(),
            [](uint32_t peerId, const char* eventName, uint8_t nameLen,
               uint8_t count, const int32_t* args) {
              protocol.sendEvent(peerId, eventName, nameLen, args, count);
            });
      });
#endif
}

void commDiscovery() {
  if (discovery.command == CMD_GET) {
    total = protocol.getPeerCount();
  }
}

void loopDiscovery(uint32_t now) {
#if VUESP_DISCOVERY
  loopPeerRpcHttp(now);
#endif
  if (!settings.discovery) return;
  if (!isConnected) return;
#if VUESP_SCRIPT
  if (typedDataActive) {
    const bool active =
        typedDataFromUdp
            ? (udpEventId &&
               bytecodeService.vm().hasActiveEventHandler(udpEventId))
            : bytecodeService.vm().hasActiveRemoteEventHandler(typedDataPeer,
                                                               typedDataName);
    if (!active) typedDataActive = false;
  }
  if (!typedDataActive) udpReceive();
#else
  udpReceive();
#endif
  protocol.update();
  eventPublisher.cleanup(now);
  eventSubscriber.update(
      now,
      [](uint32_t peerId) { return protocol.getPeer(peerId) != nullptr; },
      [](uint32_t peerId, const char* name, uint8_t nameLen, uint16_t filter,
         uint8_t lease) {
        return protocol.sendSubscribe(peerId, lease, filter, name, nameLen);
      });

  if (now - lastTimeDiscovery > settings.discoveryInterval * 1000) {
    lastTimeDiscovery = now;
    // 8-byte broadcast announce:
    // [0x07][device id BE][kind=1][httpPort=80 BE].
    protocol.sendAnnounce();
  }

  if (total && now - lastTimeProtocol > 100) {
    lastTimeProtocol = now;
    const PeerInfo* peer = protocol.getPeerByIndex(total - 1);
    if (peer) {
      sendPeer(*peer);
      total--;
    }
  }
}
