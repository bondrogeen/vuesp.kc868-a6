#include <stdio.h>
#include <string.h>

#include "../discovery/RemoteEvents.h"
#include "../discovery/protocol/DeviceProtocol.h"
#include "arduino_stub.h"

static int failures = 0;

static void expect(bool condition, const char* message) {
  if (!condition) {
    printf("FAIL: %s\n", message);
    failures++;
  }
}

static void testEncodeAnnounce() {
  uint8_t buffer[ANNOUNCE_PACKET_SIZE];
  expect(encodeAnnouncePacket(buffer, sizeof(buffer), 0x0A0B0C0D, 1, 0x1234),
         "encode announce succeeds");
  const uint8_t expected[] = {0x07, 0x0A, 0x0B, 0x0C, 0x0D, 0x01, 0x12, 0x34};
  expect(memcmp(buffer, expected, sizeof(expected)) == 0,
         "announce bytes are BE id/kind/port");

  expect(!encodeAnnouncePacket(buffer, ANNOUNCE_PACKET_SIZE - 1, 0x0A0B0C0D, 1, 80),
         "encode rejects short buffer");
  expect(!encodeAnnouncePacket(nullptr, ANNOUNCE_PACKET_SIZE, 0x0A0B0C0D, 1, 80),
         "encode rejects null buffer");
  expect(!encodeAnnouncePacket(buffer, sizeof(buffer), 0, 1, 80),
         "encode rejects zero id");
  expect(!encodeAnnouncePacket(buffer, sizeof(buffer), BROADCAST_ADDRESS, 1, 80),
         "encode rejects broadcast id");
  expect(!encodeAnnouncePacket(buffer, sizeof(buffer), 0x0A0B0C0D, 0, 80),
         "encode rejects kind 0");
  expect(!encodeAnnouncePacket(buffer, sizeof(buffer), 0x0A0B0C0D, 3, 80),
         "encode rejects kind 3");
  expect(!encodeAnnouncePacket(buffer, sizeof(buffer), 0x0A0B0C0D, 1, 0),
         "encode rejects zero http port");
  expect(encodeAnnouncePacket(buffer, sizeof(buffer), 0x0A0B0C0D, 2, 65535),
         "encode accepts Android kind and max port");
  expect(buffer[5] == 2 && buffer[6] == 0xFF && buffer[7] == 0xFF,
         "encode writes Android kind and port");
}

static void testSendAnnounce() {
  DeviceProtocol protocol;
  protocol.setup(0x11223344);

  uint8_t sentData[32] = {};
  size_t sentLength = 0;
  uint32_t sentTarget = 0;
  int sendCalls = 0;

  protocol.onSend([&](const OutgoingPacket& packet) {
    sendCalls++;
    sentLength = packet.length;
    sentTarget = packet.targetAddress;
    if (packet.length <= sizeof(sentData)) {
      memcpy(sentData, packet.data, packet.length);
    }
    return true;
  });

  expect(protocol.sendAnnounce(), "sendAnnounce succeeds");
  expect(sendCalls == 1, "sendAnnounce calls transport once");
  expect(sentLength == ANNOUNCE_PACKET_SIZE, "sendAnnounce sends 8 bytes");
  expect(sentTarget == BROADCAST_ADDRESS, "sendAnnounce broadcasts");

  const uint8_t expected[] = {0x07, 0x11, 0x22, 0x33, 0x44, 0x01, 0x00, 0x50};
  expect(memcmp(sentData, expected, sizeof(expected)) == 0,
         "sendAnnounce uses new 8-byte layout");

  DeviceProtocol invalidId;
  invalidId.setup(0);
  int invalidCalls = 0;
  invalidId.onSend([&](const OutgoingPacket&) {
    invalidCalls++;
    return true;
  });
  expect(!invalidId.sendAnnounce(), "sendAnnounce rejects zero device id");
  expect(invalidCalls == 0, "invalid announce is not sent");
}

static void testDecodeAnnounce() {
  const uint8_t data[] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x01, 0x00, 0x50};
  AnnouncePacket packet;
  expect(decodeAnnouncePacket(data, sizeof(data), packet),
         "decode valid announce");
  expect(packet.deviceId == 0xA1B2C3D4, "decoded device id");
  expect(packet.kind == 1, "decoded kind");
  expect(packet.httpPort == 80, "decoded http port");

  expect(!decodeAnnouncePacket(nullptr, sizeof(data), packet),
         "decode rejects null data");
  expect(!decodeAnnouncePacket(data, sizeof(data) - 1, packet),
         "decode rejects short packet");
  uint8_t longer[9] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x01, 0x00, 0x50, 0x00};
  expect(!decodeAnnouncePacket(longer, sizeof(longer), packet),
         "decode rejects long packet");
  uint8_t wrongType[8] = {0x01, 0xA1, 0xB2, 0xC3, 0xD4, 0x01, 0x00, 0x50};
  expect(!decodeAnnouncePacket(wrongType, sizeof(wrongType), packet),
         "decode rejects wrong type");
  uint8_t zeroId[8] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x50};
  expect(!decodeAnnouncePacket(zeroId, sizeof(zeroId), packet),
         "decode rejects zero id");
  uint8_t broadcastId[8] = {0x07, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x50};
  expect(!decodeAnnouncePacket(broadcastId, sizeof(broadcastId), packet),
         "decode rejects broadcast id");

  const uint8_t androidData[] = {0x07, 0x11, 0x22, 0x33, 0x44, 0x02, 0x1F, 0x90};
  expect(decodeAnnouncePacket(androidData, sizeof(androidData), packet),
         "decode accepts Android kind");
  expect(packet.deviceId == 0x11223344 && packet.kind == 2 &&
             packet.httpPort == 8080,
         "decoded Android announce fields");

  uint8_t unknownKind0[8] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x00, 0x00, 0x50};
  expect(!decodeAnnouncePacket(unknownKind0, sizeof(unknownKind0), packet),
         "decode rejects kind 0");
  uint8_t unknownKind3[8] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x03, 0x00, 0x50};
  expect(!decodeAnnouncePacket(unknownKind3, sizeof(unknownKind3), packet),
         "decode rejects kind 3");
  uint8_t zeroPort[8] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x01, 0x00, 0x00};
  expect(!decodeAnnouncePacket(zeroPort, sizeof(zeroPort), packet),
         "decode rejects zero http port");
}

struct CallbackCounters {
  int discovered = 0;
  int lost = 0;
  int text = 0;
  int binary = 0;
  int user = 0;
};

static void attachCounters(DeviceProtocol& protocol, CallbackCounters& counters) {
  protocol.onPeerDiscovered([&](const PeerInfo&) { counters.discovered++; });
  protocol.onPeerLost([&](const PeerInfo&) { counters.lost++; });
  protocol.onTextReceived([&](uint32_t, const String&) { counters.text++; });
  protocol.onBinaryReceived(
      [&](uint32_t, const uint8_t*, size_t) { counters.binary++; });
  protocol.onUserPacket(
      [&](uint32_t, PacketType, const uint8_t*, size_t) { counters.user++; });
}

static void testReceiveAnnounce() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  CallbackCounters counters;
  attachCounters(protocol, counters);

  stub_millis = 1000;
  const uint8_t announce[] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x01, 0x00, 0x50};
  protocol.handleIncomingData(0x0A000001, announce, sizeof(announce));

  expect(protocol.getPeerCount() == 1, "announce registers one peer");
  const PeerInfo* peer = protocol.getPeer(0xA1B2C3D4);
  expect(peer != nullptr, "announce peer id is parsed");
  if (peer) {
    expect(peer->address == 0x0A000001, "announce stores sender address");
    expect(peer->status == 1, "announce peer is online");
    expect(peer->lastSeen == 1000, "announce updates lastSeen");
  }
  expect(counters.discovered == 1, "announce reports discovered peer");
  expect(counters.text == 0, "announce does not call text callback");
  expect(counters.binary == 0, "announce does not call binary callback");
  expect(counters.user == 0, "announce does not call user callback");

  stub_millis = 2500;
  protocol.handleIncomingData(0x0A000002, announce, sizeof(announce));
  expect(protocol.getPeerCount() == 1, "repeat announce updates existing peer");
  peer = protocol.getPeer(0xA1B2C3D4);
  expect(peer != nullptr && peer->address == 0x0A000002,
         "repeat announce updates address");
  expect(peer != nullptr && peer->lastSeen == 2500,
         "repeat announce updates lastSeen");
  expect(counters.discovered == 1, "repeat announce does not rediscover peer");

  DeviceProtocol androidProtocol;
  androidProtocol.setup(0x01020304);
  CallbackCounters androidCounters;
  attachCounters(androidProtocol, androidCounters);

  const uint8_t androidAnnounce[] = {0x07, 0x11, 0x22, 0x33, 0x44,
                                     0x02, 0x1F, 0x90};
  androidProtocol.handleIncomingData(0x0A000004, androidAnnounce,
                                     sizeof(androidAnnounce));
  expect(androidProtocol.getPeerCount() == 1,
         "Android announce registers one peer");
  const PeerInfo* androidPeer = androidProtocol.getPeer(0x11223344);
  expect(androidPeer != nullptr, "Android announce peer id is parsed");
  if (androidPeer) {
    expect(androidPeer->address == 0x0A000004,
           "Android announce stores sender address");
    expect(androidPeer->status == 1, "Android announce peer is online");
  }
  expect(androidCounters.discovered == 1,
         "Android announce reports discovered peer");
  expect(androidCounters.text == 0 && androidCounters.binary == 0 &&
             androidCounters.user == 0,
         "Android announce does not call payload callbacks");
}

static void testIgnoreInvalidAnnounce() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  CallbackCounters counters;
  attachCounters(protocol, counters);

  const uint8_t shortAnnounce[] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x01, 0x00};
  protocol.handleIncomingData(0x0A000001, shortAnnounce, sizeof(shortAnnounce));
  expect(protocol.getPeerCount() == 0, "short 0x07 is ignored");

  const uint8_t longAnnounce[] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4,
                                  0x01, 0x00, 0x50, 0x00};
  protocol.handleIncomingData(0x0A000001, longAnnounce, sizeof(longAnnounce));
  expect(protocol.getPeerCount() == 0, "long 0x07 is ignored");

  const uint8_t zeroId[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x50};
  protocol.handleIncomingData(0x0A000001, zeroId, sizeof(zeroId));
  expect(protocol.getPeerCount() == 0, "0x07 with zero id is ignored");

  const uint8_t broadcastId[] = {0x07, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x50};
  protocol.handleIncomingData(0x0A000001, broadcastId, sizeof(broadcastId));
  expect(protocol.getPeerCount() == 0, "0x07 with broadcast id is ignored");

  const uint8_t kindZero[] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x00, 0x00, 0x50};
  protocol.handleIncomingData(0x0A000001, kindZero, sizeof(kindZero));
  expect(protocol.getPeerCount() == 0, "0x07 with kind 0 is ignored");

  const uint8_t kindThree[] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x03, 0x00, 0x50};
  protocol.handleIncomingData(0x0A000001, kindThree, sizeof(kindThree));
  expect(protocol.getPeerCount() == 0, "0x07 with kind 3 is ignored");

  const uint8_t zeroPort[] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4, 0x01, 0x00, 0x00};
  protocol.handleIncomingData(0x0A000001, zeroPort, sizeof(zeroPort));
  expect(protocol.getPeerCount() == 0, "0x07 with zero port is ignored");

  // Old 5-byte announce (BINARY without payload) is no longer an announce.
  const uint8_t legacyAnnounce[] = {0x01, 0xA1, 0xB2, 0xC3, 0xD4};
  protocol.handleIncomingData(0x0A000001, legacyAnnounce,
                              sizeof(legacyAnnounce));
  expect(protocol.getPeerCount() == 0, "empty BINARY is not an announce");
  expect(counters.binary == 0, "empty BINARY does not call binary callback");

  const uint8_t garbage[] = {0x07};
  protocol.handleIncomingData(0x0A000001, garbage, sizeof(garbage));
  protocol.handleIncomingData(0x0A000001, nullptr, 0);
  protocol.handleIncomingData(0x0A000001, garbage, 0);
  expect(protocol.getPeerCount() == 0, "garbage packets are ignored");
  expect(counters.discovered == 0 && counters.text == 0 &&
             counters.binary == 0 && counters.user == 0,
         "invalid packets do not trigger callbacks");
}

static void testBinaryPayloadStillWorks() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  CallbackCounters counters;
  attachCounters(protocol, counters);

  uint8_t received[8] = {};
  size_t receivedLength = 0;
  protocol.onBinaryReceived([&](uint32_t, const uint8_t* data, size_t length) {
    counters.binary++;
    receivedLength = length;
    if (length <= sizeof(received)) memcpy(received, data, length);
  });

  const uint8_t binary[] = {0x01, 0xA1, 0xB2, 0xC3, 0xD4, 0xDE, 0xAD};
  protocol.handleIncomingData(0x0A000003, binary, sizeof(binary));

  expect(protocol.getPeerCount() == 1, "BINARY payload registers peer");
  expect(counters.binary == 1, "BINARY payload calls binary callback");
  expect(receivedLength == 2, "BINARY payload length preserved");
  expect(receivedLength == 2 && received[0] == 0xDE && received[1] == 0xAD,
         "BINARY payload bytes preserved");
  expect(counters.text == 0 && counters.user == 0,
         "BINARY payload does not call other callbacks");
}

static void testIncomingTypedEventRouting() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);

  int calls = 0;
  RemoteEventPacket last = {};
  protocol.onRemoteEvent([&](uint32_t senderId, const RemoteEventPacket& packet) {
    calls++;
    last = packet;
    (void)senderId;
  });

  uint8_t frame[128];
  const uint8_t payload[4] = {0x10, 0x20, 0x30, 0x40};
  const uint32_t peerId = 0xA1B2C3D4;
  size_t length = encodeRemoteEventValueFrame(
      frame, sizeof(frame), peerId, 0x01020304, "sensor", 6,
      REMOTE_VALUE_FLOAT, payload, sizeof(payload));
  protocol.handleIncomingData(0x0A000020, frame, length);
  expect(calls == 1 && last.kind == REMOTE_EVENT_KIND_VALUE &&
             last.valueType == REMOTE_VALUE_FLOAT && last.payloadLen == 4 &&
             last.payload != nullptr &&
             memcmp(last.payload, payload, sizeof(payload)) == 0,
         "typed EVENT routed with kind and payload");
  expect(protocol.getPeer(peerId) != nullptr,
         "typed EVENT registers sender peer");

  length = encodeRemoteEventValueFrame(
      frame, sizeof(frame), peerId, 0x01020305, "sensor", 6,
      REMOTE_VALUE_FLOAT, payload, sizeof(payload));
  protocol.handleIncomingData(0x0A000020, frame, length);
  expect(calls == 1, "typed EVENT for another target is dropped");

  frame[14] = 0xFF;
  protocol.handleIncomingData(0x0A000020, frame, length);
  expect(calls == 1, "malformed typed EVENT is ignored");
}

struct RawWriterState {
  const char* text;
};

static size_t testRawWriter(uint8_t* out, size_t capacity, void* context) {
  RawWriterState* state = (RawWriterState*)context;
  const size_t length = strlen(state->text);
  if (length > capacity) return 0;
  memcpy(out, state->text, length);
  return length;
}

static void makeTextFrame(uint8_t* frame, uint32_t senderId,
                          const uint8_t* payload, size_t payloadLength) {
  frame[0] = static_cast<uint8_t>(PacketType::TEXT);
  frame[1] = (senderId >> 24) & 0xFF;
  frame[2] = (senderId >> 16) & 0xFF;
  frame[3] = (senderId >> 8) & 0xFF;
  frame[4] = senderId & 0xFF;
  if (payloadLength > 0) {
    memcpy(frame + PACKET_HEADER_SIZE, payload, payloadLength);
  }
}

static void testRawTextCallback() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);

  int rawCalls = 0;
  uint32_t rawSender = 0;
  uint8_t rawBytes[16] = {};
  size_t rawLength = 0;
  protocol.onRawText([&](uint32_t senderId, const uint8_t* data, size_t length) {
    rawCalls++;
    rawSender = senderId;
    rawLength = length;
    if (length <= sizeof(rawBytes)) memcpy(rawBytes, data, length);
  });

  const uint8_t payload[] = "hello";
  uint8_t frame[PACKET_HEADER_SIZE + sizeof(payload) - 1];
  makeTextFrame(frame, 0x0A0B0C0D, payload, sizeof(payload) - 1);

  stub_string_constructions = 0;
  protocol.handleIncomingData(0x0A000010, frame, sizeof(frame));
  expect(rawCalls == 1, "raw TEXT callback is called");
  expect(rawSender == 0x0A0B0C0D, "raw TEXT passes sender id");
  expect(rawLength == 5 && memcmp(rawBytes, "hello", 5) == 0,
         "raw TEXT passes payload bytes");
  expect(stub_string_constructions == 0,
         "raw TEXT callback does not construct String");

  int textCalls = 0;
  char textValue[16] = {};
  protocol.onTextReceived([&](uint32_t, const String& text) {
    textCalls++;
    if (text.length() < sizeof(textValue)) {
      strcpy(textValue, text.c_str());
    }
  });
  protocol.handleIncomingData(0x0A000010, frame, sizeof(frame));
  expect(rawCalls == 2, "raw callback still fires with text callback");
  expect(textCalls == 1 && strcmp(textValue, "hello") == 0,
         "onTextReceived remains compatible");
}

static void testRawTextUnicast() {
  DeviceProtocol protocol;
  protocol.setup(0x11223344);

  int sendCalls = 0;
  uint32_t sentTarget = 0;
  size_t sentLength = 0;
  uint8_t sentData[PACKET_BUFFER_SIZE] = {};
  PacketType sentType = PacketType::BINARY;
  protocol.onSend([&](const OutgoingPacket& packet) {
    sendCalls++;
    sentTarget = packet.targetAddress;
    sentLength = packet.length;
    sentType = packet.type;
    if (packet.length <= sizeof(sentData)) {
      memcpy(sentData, packet.data, packet.length);
    }
    return true;
  });

  const uint8_t announce[] = {0x07, 0xA1, 0xB2, 0xC3, 0xD4,
                              0x01, 0x00, 0x50};
  protocol.handleIncomingData(0x0A000005, announce, sizeof(announce));
  const uint32_t peerId = 0xA1B2C3D4;

  const uint8_t payload[] = {'h', 'i'};
  expect(protocol.sendRawText(peerId, payload, sizeof(payload)),
         "raw text send succeeds");
  expect(sendCalls == 1, "raw text calls transport once");
  expect(sentTarget == 0x0A000005, "raw text targets known peer address");
  expect(sentType == PacketType::TEXT, "raw text uses TEXT type");
  expect(sentLength == PACKET_HEADER_SIZE + 2, "raw text length includes header");
  expect(sentData[0] == static_cast<uint8_t>(PacketType::TEXT) &&
             sentData[1] == 0x11 && sentData[2] == 0x22 &&
             sentData[3] == 0x33 && sentData[4] == 0x44 &&
             sentData[5] == 'h' && sentData[6] == 'i',
         "raw text packet bytes");

  RawWriterState writerState = {"ok"};
  expect(protocol.sendRawText(peerId, testRawWriter, &writerState),
         "raw text writer send succeeds");
  expect(sendCalls == 2 && sentLength == PACKET_HEADER_SIZE + 2 &&
             sentData[5] == 'o' && sentData[6] == 'k',
         "raw text writer builds payload in TX buffer");

  const int before = sendCalls;
  expect(!protocol.sendRawText(0xDEADBEEF, payload, sizeof(payload)),
         "raw text rejects unknown peer");
  expect(!protocol.sendRawText(0, payload, sizeof(payload)),
         "raw text rejects zero peer");
  expect(sendCalls == before, "unknown raw text is never sent/broadcast");

  String text("hi");
  expect(!protocol.sendText(0xDEADBEEF, text),
         "sendText rejects unknown peer");
  expect(sendCalls == before, "sendText does not broadcast to unknown peer");
  expect(!protocol.sendText(0, text), "sendText rejects zero peer");
  expect(sendCalls == before, "sendText does not broadcast to zero peer");
  expect(protocol.sendText(peerId, text), "sendText to known peer succeeds");
  expect(sendCalls == before + 1 && sentTarget == 0x0A000005,
         "sendText targets known peer address");

  expect(!protocol.sendBinary(0xDEADBEEF, payload, sizeof(payload)),
         "sendBinary rejects unknown peer");
  expect(sendCalls == before + 1,
         "sendBinary does not broadcast to unknown peer");
}

int main() {
  testEncodeAnnounce();
  testSendAnnounce();
  testDecodeAnnounce();
  testReceiveAnnounce();
  testIgnoreInvalidAnnounce();
  testBinaryPayloadStillWorks();
  testIncomingTypedEventRouting();
  testRawTextCallback();
  testRawTextUnicast();

  if (failures == 0) {
    printf("All discovery tests passed\n");
    return 0;
  }
  printf("%d discovery test(s) failed\n", failures);
  return 1;
}
