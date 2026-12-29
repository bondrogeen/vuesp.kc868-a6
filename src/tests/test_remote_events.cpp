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

static uint8_t nameLenOf(const char* name) {
  return (uint8_t)strlen(name);
}

static void testNameRules() {
  expect(remoteEventNameValid("btn"), "valid simple name");
  expect(remoteEventNameValid("btn_c", 5), "valid underscore name");
  expect(remoteEventNameValid("a1-b"), "valid digits and dash");
  expect(remoteEventNameValid("_x"), "valid leading underscore");
  expect(remoteEventNameValid("abcdefghijklmnop"), "valid 16-byte name");
  expect(!remoteEventNameValid("abcdefghijklmnopq"), "17-byte name rejected");
  expect(!remoteEventNameValid(""), "empty name rejected");
  expect(!remoteEventNameValid(nullptr, 1), "null name rejected");
  expect(!remoteEventNameValid("Btn"), "uppercase rejected");
  expect(!remoteEventNameValid("1btn"), "leading digit rejected");
  expect(!remoteEventNameValid("btn.c"), "dot rejected");
  expect(!remoteEventNameValid("btn c"), "space rejected");

  char stored[REMOTE_EVENT_NAME_MAX];
  remoteEventNameStore(stored, "btn_c", 5);
  expect(remoteEventNameEquals(stored, "btn_c", 5),
         "stored name equals original");
  expect(!remoteEventNameEquals(stored, "btn", 3),
         "stored name length checked");
}

static void testCodecRoundTripAndFrames() {
  uint8_t buffer[64];
  const uint32_t source = 0x11223344;
  const uint32_t target = 0x55667788;

  const size_t subLen = encodeRemoteSubscribeFrame(
      buffer, sizeof(buffer), source, target, 30, 0x0005, "btn_c", 5);
  expect(subLen == 18, "subscribe frame length");
  expect(buffer[0] == 0x08, "subscribe packet type");
  expect(buffer[1] == 0x11 && buffer[2] == 0x22 && buffer[3] == 0x33 &&
             buffer[4] == 0x44,
         "subscribe source id big-endian");
  expect(buffer[5] == 0x88 && buffer[6] == 0x77 && buffer[7] == 0x66 &&
             buffer[8] == 0x55,
         "subscribe target id little-endian");
  expect(buffer[9] == 30 && buffer[10] == 5 && buffer[11] == 0,
         "subscribe lease and filter");
  expect(buffer[12] == 5 && memcmp(buffer + 13, "btn_c", 5) == 0,
         "subscribe name");
  RemoteSubscribePacket sub;
  expect(decodeRemoteSubscribeFrame(buffer, subLen, sub),
         "subscribe decodes");
  expect(sub.sourceId == source && sub.targetId == target && sub.lease == 30 &&
             sub.filter == 5 && sub.nameLen == 5,
         "subscribe decoded fields");
  expect(remoteEventNameEquals(sub.name, "btn_c", 5),
         "subscribe decoded name");

  const size_t unsubLen = encodeRemoteUnsubscribeFrame(
      buffer, sizeof(buffer), source, target, nullptr, 0);
  expect(unsubLen == 10 && buffer[0] == 0x09 && buffer[9] == 0,
         "unsubscribe all frame");
  RemoteUnsubscribePacket unsub;
  expect(decodeRemoteUnsubscribeFrame(buffer, unsubLen, unsub),
         "unsubscribe all decodes");
  expect(unsub.all && unsub.nameLen == 0, "unsubscribe all flag");

  const uint8_t unsubOneLen = (uint8_t)encodeRemoteUnsubscribeFrame(
      buffer, sizeof(buffer), source, target, "btn", 3);
  expect(unsubOneLen == 13, "unsubscribe name frame length");
  expect(decodeRemoteUnsubscribeFrame(buffer, unsubOneLen, unsub),
         "unsubscribe name decodes");
  expect(!unsub.all && unsub.nameLen == 3 &&
             remoteEventNameEquals(unsub.name, "btn", 3),
         "unsubscribe name decoded");

  const int32_t args[4] = {5, -7, 123456789, -2147483647 - 1};
  const size_t evLen = encodeRemoteEventFrame(
      buffer, sizeof(buffer), source, target, "btn", 3, args, 4);
  expect(evLen == 31, "event frame length with kind and 4 args");
  expect(buffer[0] == 0x0A, "event packet type");
  expect(buffer[13] == REMOTE_EVENT_KIND_ARGS, "event kind zero byte");
  RemoteEventPacket event;
  expect(decodeRemoteEventFrame(buffer, evLen, event), "event decodes");
  expect(event.sourceId == source && event.targetId == target &&
             event.nameLen == 3 && event.kind == REMOTE_EVENT_KIND_ARGS &&
             event.count == 4,
         "event decoded metadata");
  expect(remoteEventNameEquals(event.name, "btn", 3), "event decoded name");
  expect(event.args[0] == 5 && event.args[1] == -7 &&
             event.args[2] == 123456789 && event.args[3] == (-2147483647 - 1),
         "event args preserved");

  // Kind 1 carries one typed value payload: text, int, uint, float, bytes.
  const uint8_t text[] = {'h', 'i', '!', '?'};
  const uint8_t numeric[] = {0x2A, 0x00, 0x00, 0x00};
  const uint8_t bytes[] = {0xDE, 0xAD, 0xBE, 0xEF};
  struct ValueCase {
    uint8_t valueType;
    const uint8_t* payload;
    uint16_t payloadLen;
    const char* label;
    size_t expectedLen;
  };
  const ValueCase cases[] = {
      {REMOTE_VALUE_TEXT, text, sizeof(text), "text 4-byte event frame",
       5 + 4 + 1 + 3 + 1 + 1 + 4},
      {REMOTE_VALUE_INT, numeric, sizeof(numeric), "int event frame",
       5 + 4 + 1 + 3 + 1 + 1 + 4},
      {REMOTE_VALUE_UINT, numeric, sizeof(numeric), "uint event frame",
       5 + 4 + 1 + 3 + 1 + 1 + 4},
      {REMOTE_VALUE_FLOAT, numeric, sizeof(numeric), "float event frame",
       5 + 4 + 1 + 3 + 1 + 1 + 4},
      {REMOTE_VALUE_BYTES, bytes, sizeof(bytes), "bytes event frame",
       5 + 4 + 1 + 3 + 1 + 1 + 4},
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    const ValueCase& c = cases[i];
    const size_t valueLen = encodeRemoteEventValueFrame(
        buffer, sizeof(buffer), source, target, "btn", 3, c.valueType,
        c.payload, c.payloadLen);
    expect(valueLen == c.expectedLen, c.label);
    expect(buffer[0] == 0x0A &&
               buffer[13] == REMOTE_EVENT_KIND_VALUE &&
               buffer[14] == c.valueType,
           "typed event header bytes");
    RemoteEventPacket typed;
    expect(decodeRemoteEventFrame(buffer, valueLen, typed),
           "typed event decodes");
    expect(typed.sourceId == source && typed.targetId == target &&
               typed.nameLen == 3 && typed.kind == REMOTE_EVENT_KIND_VALUE &&
               typed.valueType == c.valueType &&
               typed.payloadLen == c.payloadLen && typed.count == 0,
           "typed event decoded metadata");
    expect(remoteEventNameEquals(typed.name, "btn", 3),
           "typed event decoded name");
    expect(typed.payload != nullptr &&
               memcmp(typed.payload, c.payload, c.payloadLen) == 0,
           "typed event payload preserved");
  }
}

static void testCodecRejectsInvalid() {
  uint8_t buffer[64];
  const uint32_t source = 0x11223344;
  const uint32_t target = 0x55667788;

  expect(encodeRemoteSubscribeFrame(buffer, sizeof(buffer), source, target, 30,
                                    0xFFFF, "Btn", 3) == 0,
         "encode rejects invalid name");
  expect(encodeRemoteSubscribeFrame(buffer, sizeof(buffer), source, target, 30,
                                    0xFFFF, "abcdefghijklmnopq", 17) == 0,
         "encode rejects long name");
  expect(encodeRemoteSubscribeFrame(buffer, 10, source, target, 30, 0xFFFF,
                                    "btn", 3) == 0,
         "encode rejects short buffer");
  expect(encodeRemoteSubscribeFrame(buffer, sizeof(buffer), 0, target, 30,
                                    0xFFFF, "btn", 3) == 0,
         "encode rejects zero source");
  expect(encodeRemoteEventFrame(buffer, sizeof(buffer), source, target, "btn", 3,
                                nullptr, 1) == 0,
         "encode rejects missing args");
  expect(encodeRemoteEventFrame(buffer, sizeof(buffer), source, target, "Btn", 3,
                                nullptr, 0) == 0,
         "encode rejects invalid event name");
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer), source, target,
                                     "btn", 3, 5, nullptr, 0) == 0,
         "encode typed rejects bad value type");
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer), source, target,
                                     "btn", 3, REMOTE_VALUE_INT,
                                     (const uint8_t*)"abc", 3) == 0,
         "encode typed rejects short numeric payload");
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer), source, target,
                                     "btn", 3, REMOTE_VALUE_UINT,
                                     (const uint8_t*)"abc", 5) == 0,
         "encode typed rejects long numeric payload");
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer), source, target,
                                     "btn", 3, REMOTE_VALUE_INT, nullptr,
                                     4) == 0,
         "encode typed rejects missing numeric payload");
  const uint8_t text32[32] = {0};
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer), source, target,
                                     "btn", 3, REMOTE_VALUE_TEXT, text32, 32) == 0,
         "encode typed rejects text above limit");
  uint8_t bytes65[65] = {0};
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer), source, target,
                                     "btn", 3, REMOTE_VALUE_BYTES, bytes65, 65) == 0,
         "encode typed rejects bytes above limit");
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer), source, target,
                                     "Btn", 3, REMOTE_VALUE_TEXT, nullptr,
                                     0) == 0,
         "encode typed rejects invalid name");
  expect(encodeRemoteEventValueFrame(buffer, 10, source, target, "btn", 3,
                                     REMOTE_VALUE_TEXT, nullptr, 0) == 0,
         "encode typed rejects short buffer");
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer), 0, target, "btn", 3,
                                     REMOTE_VALUE_TEXT, nullptr, 0) == 0,
         "encode typed rejects zero source");

  // remoteEventValueValid is shared by emit() and UDP payloads.
  expect(remoteEventValueValid(REMOTE_VALUE_TEXT, nullptr, 0),
         "value valid empty text");
  expect(remoteEventValueValid(REMOTE_VALUE_TEXT, text32, 31),
         "value valid max text");
  expect(!remoteEventValueValid(REMOTE_VALUE_TEXT, text32, 32),
         "value invalid oversized text");
  expect(!remoteEventValueValid(REMOTE_VALUE_INT, text32, 3),
         "value invalid short int");
  expect(!remoteEventValueValid(REMOTE_VALUE_INT, text32, 5),
         "value invalid long int");
  expect(remoteEventValueValid(REMOTE_VALUE_INT, text32, 4),
         "value valid int");
  expect(remoteEventValueValid(REMOTE_VALUE_UINT, text32, 4),
         "value valid uint");
  expect(remoteEventValueValid(REMOTE_VALUE_FLOAT, text32, 4),
         "value valid float");
  expect(remoteEventValueValid(REMOTE_VALUE_BYTES, nullptr, 0),
         "value valid empty bytes");
  expect(remoteEventValueValid(REMOTE_VALUE_BYTES, bytes65, 64),
         "value valid max bytes");
  expect(!remoteEventValueValid(REMOTE_VALUE_BYTES, bytes65, 65),
         "value invalid oversized bytes");
  expect(!remoteEventValueValid(5, text32, 0), "value invalid unknown type");
  expect(!remoteEventValueValid(REMOTE_VALUE_INT, nullptr, 4),
         "value invalid null numeric payload");

  const size_t len = encodeRemoteSubscribeFrame(
      buffer, sizeof(buffer), source, target, 30, 0xFFFF, "btn", 3);
  RemoteSubscribePacket sub;
  expect(!decodeRemoteSubscribeFrame(buffer, len - 1, sub),
         "decode rejects truncated subscribe");
  buffer[0] = 0x0A;
  expect(!decodeRemoteSubscribeFrame(buffer, len, sub),
         "decode rejects wrong type");
  buffer[0] = 0x08;
  buffer[5] = 0x00;
  buffer[6] = 0x00;
  buffer[7] = 0x00;
  buffer[8] = 0x00;
  expect(!decodeRemoteSubscribeFrame(buffer, len, sub),
         "decode rejects zero target");
  buffer[5] = 0x88;
  buffer[6] = 0x77;
  buffer[7] = 0x66;
  buffer[8] = 0x55;
  buffer[12] = 17;
  uint8_t longSub[64];
  memcpy(longSub, buffer, len);
  expect(!decodeRemoteSubscribeFrame(longSub, len, sub),
         "decode rejects oversized name length");

  uint8_t eventFrame[128];
  const int32_t args[1] = {1};
  const size_t evLen = encodeRemoteEventFrame(
      eventFrame, sizeof(eventFrame), source, target, "btn", 3, args, 1);
  RemoteEventPacket event;
  expect(!decodeRemoteEventFrame(eventFrame, evLen - 1, event),
         "decode rejects short event args");
  eventFrame[evLen] = 0;
  expect(!decodeRemoteEventFrame(eventFrame, evLen + 1, event),
         "decode rejects trailing event bytes");

  // Kind byte at 9 + 1 + nameLen: reject unknown kinds.
  eventFrame[9 + 1 + 3] = 2;
  expect(!decodeRemoteEventFrame(eventFrame, evLen, event),
         "decode rejects bad event kind");
  eventFrame[9 + 1 + 3] = REMOTE_EVENT_KIND_ARGS;

  // Count byte follows the kind byte.
  eventFrame[9 + 1 + 3 + 1] = 5;
  expect(!decodeRemoteEventFrame(eventFrame, evLen, event),
         "decode rejects too many args");
  eventFrame[9 + 1 + 3 + 1] = 1;

  // Invalid name bytes are rejected even when the length is well formed.
  eventFrame[9 + 1] = 'B';
  expect(!decodeRemoteEventFrame(eventFrame, evLen, event),
         "decode rejects invalid event name");
  eventFrame[9 + 1] = 'b';

  uint8_t typedFrame[128];
  const uint8_t numeric[4] = {1, 2, 3, 4};
  const size_t typedLen = encodeRemoteEventValueFrame(
      typedFrame, sizeof(typedFrame), source, target, "btn", 3,
      REMOTE_VALUE_INT, numeric, sizeof(numeric));
  expect(decodeRemoteEventFrame(typedFrame, typedLen, event),
         "typed frame sanity decodes");
  expect(!decodeRemoteEventFrame(typedFrame, typedLen - 1, event),
         "decode rejects short typed numeric payload");
  typedFrame[typedLen] = 0;
  expect(!decodeRemoteEventFrame(typedFrame, typedLen + 1, event),
         "decode rejects trailing typed numeric byte");
  typedFrame[14] = 5;
  expect(!decodeRemoteEventFrame(typedFrame, typedLen, event),
         "decode rejects bad value type");
  typedFrame[14] = 0xFF;
  expect(!decodeRemoteEventFrame(typedFrame, typedLen, event),
         "decode rejects invalid value type");
  typedFrame[14] = REMOTE_VALUE_INT;

  // Text above MAX_STRING_LEN - 1 and bytes above MAX_ARRAY_SIZE are rejected
  // during decoding as well as encoding.
  uint8_t bigText[128];
  const size_t bigTextLen = encodeRemoteEventValueFrame(
      bigText, sizeof(bigText), source, target, "btn", 3, REMOTE_VALUE_TEXT,
      numeric, sizeof(numeric));
  expect(bigTextLen == typedLen, "typed text frame base length");
  uint8_t prefix[15];
  memcpy(prefix, bigText, 15);
  uint8_t tooMuchText[128];
  memcpy(tooMuchText, prefix, 15);
  memset(tooMuchText + 15, 'x', 32);
  expect(!decodeRemoteEventFrame(tooMuchText, 15 + 32, event),
         "decode rejects oversized text payload");

  uint8_t tooMuchBytes[128];
  memcpy(tooMuchBytes, prefix, 15);
  tooMuchBytes[14] = REMOTE_VALUE_BYTES;
  memset(tooMuchBytes + 15, 0x5A, 65);
  expect(!decodeRemoteEventFrame(tooMuchBytes, 15 + 65, event),
         "decode rejects oversized bytes payload");
  expect(decodeRemoteEventFrame(tooMuchBytes, 15 + 64, event),
         "decode accepts max bytes payload");
  expect(event.valueType == REMOTE_VALUE_BYTES && event.payloadLen == 64 &&
             event.payload != nullptr && event.payload[63] == 0x5A,
         "max bytes payload fields");

  uint8_t unsub[16];
  const size_t unsubLen = encodeRemoteUnsubscribeFrame(unsub, sizeof(unsub),
                                                       source, target, "btn", 3);
  unsub[9] = 17;
  RemoteUnsubscribePacket unsubPacket;
  expect(!decodeRemoteUnsubscribeFrame(unsub, unsubLen, unsubPacket),
         "decode rejects long unsubscribe name");
}

static void testPacketMaxSizes() {
  expect(REMOTE_EVENT_MAX_FRAME_SIZE <= PACKET_BUFFER_SIZE,
         "max event frame fits packet buffer");
  const size_t expectedMax = 5 + 4 + 1 + REMOTE_EVENT_NAME_MAX + 1 + 1 +
                             MAX_ARRAY_SIZE;
  expect(expectedMax == REMOTE_EVENT_MAX_FRAME_SIZE,
         "max event frame constant matches typed wire layout");
  expect(REMOTE_EVENT_MAX_FRAME_SIZE == 92,
         "max event frame is 92 bytes");

  uint8_t buffer[REMOTE_EVENT_MAX_FRAME_SIZE];
  const int32_t args[4] = {1, 2, 3, 4};
  const char* name = "abcdefghijklmnop";
  const size_t argsLen = encodeRemoteEventFrame(
      buffer, sizeof(buffer), 0x11111111, 0x22222222, name, 16, args, 4);
  expect(argsLen == 5 + 4 + 1 + 16 + 1 + 1 + 16,
         "max args event frame encodes");
  expect(encodeRemoteEventFrame(buffer, argsLen - 1, 0x11111111, 0x22222222,
                                name, 16, args, 4) == 0,
         "max args event frame rejected by one byte short buffer");
  RemoteEventPacket packet;
  expect(decodeRemoteEventFrame(buffer, argsLen, packet),
         "max args event frame decodes");
  expect(packet.nameLen == 16 && packet.count == 4 &&
             packet.kind == REMOTE_EVENT_KIND_ARGS &&
             remoteEventNameEquals(packet.name, name, 16),
         "max args event frame fields");

  uint8_t payload[MAX_ARRAY_SIZE];
  memset(payload, 0xA5, sizeof(payload));
  const size_t len = encodeRemoteEventValueFrame(
      buffer, sizeof(buffer), 0x11111111, 0x22222222, name, 16,
      REMOTE_VALUE_BYTES, payload, sizeof(payload));
  expect(len == REMOTE_EVENT_MAX_FRAME_SIZE,
         "max typed event frame encodes at boundary");
  expect(encodeRemoteEventValueFrame(buffer, sizeof(buffer) - 1, 0x11111111,
                                     0x22222222, name, 16, REMOTE_VALUE_BYTES,
                                     payload, sizeof(payload)) == 0,
         "max typed event frame rejected by one byte short buffer");
  expect(decodeRemoteEventFrame(buffer, len, packet),
         "max typed event frame decodes");
  expect(packet.nameLen == 16 && packet.kind == REMOTE_EVENT_KIND_VALUE &&
             packet.valueType == REMOTE_VALUE_BYTES &&
             packet.payloadLen == MAX_ARRAY_SIZE && packet.payload != nullptr &&
             packet.payload[0] == 0xA5 &&
             packet.payload[MAX_ARRAY_SIZE - 1] == 0xA5 &&
             remoteEventNameEquals(packet.name, name, 16),
         "max typed event frame fields");

  uint8_t subBuffer[64];
  const size_t subMax = 5 + 4 + 1 + 2 + 1 + REMOTE_EVENT_NAME_MAX;
  expect(encodeRemoteSubscribeFrame(subBuffer, subMax, 0x11111111, 0x22222222,
                                    30, 0xFFFF, name, 16) == subMax,
         "max subscribe frame encodes at boundary");
  const size_t unsubMax = 5 + 4 + 1 + REMOTE_EVENT_NAME_MAX;
  expect(encodeRemoteUnsubscribeFrame(subBuffer, unsubMax, 0x11111111,
                                      0x22222222, name, 16) == unsubMax,
         "max unsubscribe frame encodes at boundary");
}

struct Capture {
  int sendCount;
  uint32_t target;
  PacketType type;
  size_t length;
  uint8_t data[PACKET_BUFFER_SIZE];

  void reset() {
    sendCount = 0;
    target = 0;
    type = PacketType::BINARY;
    length = 0;
    memset(data, 0, sizeof(data));
  }
};

static void attachCapture(DeviceProtocol& protocol, Capture& capture) {
  capture.reset();
  protocol.onSend([&capture](const OutgoingPacket& packet) {
    capture.sendCount++;
    capture.target = packet.targetAddress;
    capture.type = packet.type;
    capture.length = packet.length;
    if (packet.length <= sizeof(capture.data)) {
      memcpy(capture.data, packet.data, packet.length);
    }
    return true;
  });
}

static void deliverAnnounce(DeviceProtocol& protocol, uint32_t peerId,
                            uint32_t address) {
  uint8_t announce[ANNOUNCE_PACKET_SIZE];
  encodeAnnouncePacket(announce, sizeof(announce), peerId, 1, 80);
  protocol.handleIncomingData(address, announce, sizeof(announce));
}

static void testProtocolRoutingAndSend() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  Capture capture;
  attachCapture(protocol, capture);

  int subCalls = 0;
  int unsubCalls = 0;
  int eventCalls = 0;
  int userCalls = 0;
  RemoteSubscribePacket lastSub = {};
  RemoteUnsubscribePacket lastUnsub = {};
  RemoteEventPacket lastEvent = {};

  protocol.onRemoteSubscribe([&](uint32_t senderId,
                                const RemoteSubscribePacket& packet) {
    subCalls++;
    lastSub = packet;
    (void)senderId;
  });
  protocol.onRemoteUnsubscribe([&](uint32_t senderId,
                                  const RemoteUnsubscribePacket& packet) {
    unsubCalls++;
    lastUnsub = packet;
    (void)senderId;
  });
  protocol.onRemoteEvent([&](uint32_t senderId,
                            const RemoteEventPacket& packet) {
    eventCalls++;
    lastEvent = packet;
    (void)senderId;
  });
  protocol.onUserPacket([&](uint32_t, PacketType, const uint8_t*, size_t) {
    userCalls++;
  });

  const uint32_t peerId = 0xA1B2C3D4;
  const uint32_t peerAddress = 0x0A000001;
  deliverAnnounce(protocol, peerId, peerAddress);

  uint8_t frame[64];
  size_t length = encodeRemoteSubscribeFrame(
      frame, sizeof(frame), peerId, 0x01020304, 30, 0x0005, "btn_c", 5);
  protocol.handleIncomingData(peerAddress, frame, length);
  expect(subCalls == 1, "valid subscribe routed to callback");
  expect(lastSub.lease == 30 && lastSub.filter == 5 && lastSub.nameLen == 5 &&
             remoteEventNameEquals(lastSub.name, "btn_c", 5),
         "routed subscribe fields");

  // Wrong target is dropped before touching the callback.
  length = encodeRemoteSubscribeFrame(frame, sizeof(frame), peerId, 0x01020305,
                                      30, 0xFFFF, "btn", 3);
  protocol.handleIncomingData(peerAddress, frame, length);
  expect(subCalls == 1, "wrong target subscribe dropped");

  length = encodeRemoteUnsubscribeFrame(frame, sizeof(frame), peerId,
                                        0x01020304, "btn_c", 5);
  protocol.handleIncomingData(peerAddress, frame, length);
  expect(unsubCalls == 1 && !lastUnsub.all && lastUnsub.nameLen == 5,
         "valid unsubscribe routed");

  length = encodeRemoteUnsubscribeFrame(frame, sizeof(frame), peerId,
                                        0x01020305, nullptr, 0);
  protocol.handleIncomingData(peerAddress, frame, length);
  expect(unsubCalls == 1, "wrong target unsubscribe dropped");

  const int32_t args[2] = {7, -1};
  length = encodeRemoteEventFrame(frame, sizeof(frame), peerId, 0x01020304,
                                  "btn_c", 5, args, 2);
  protocol.handleIncomingData(peerAddress, frame, length);
  expect(eventCalls == 1 && lastEvent.count == 2 &&
             lastEvent.args[0] == 7 && lastEvent.args[1] == -1,
         "valid event routed");
  expect(remoteEventNameEquals(lastEvent.name, "btn_c", 5),
         "routed event name");

  length = encodeRemoteEventFrame(frame, sizeof(frame), peerId, 0x01020305,
                                  "btn_c", 5, args, 2);
  protocol.handleIncomingData(peerAddress, frame, length);
  expect(eventCalls == 1, "wrong target event dropped");

  const uint8_t valueBytes[4] = {0x2A, 0x00, 0x00, 0x00};
  length = encodeRemoteEventValueFrame(
      frame, sizeof(frame), peerId, 0x01020304, "sensor", 6,
      REMOTE_VALUE_UINT, valueBytes, sizeof(valueBytes));
  protocol.handleIncomingData(peerAddress, frame, length);
  expect(eventCalls == 2 && lastEvent.kind == REMOTE_EVENT_KIND_VALUE &&
             lastEvent.valueType == REMOTE_VALUE_UINT &&
             lastEvent.payloadLen == 4 && lastEvent.payload != nullptr &&
             memcmp(lastEvent.payload, valueBytes, sizeof(valueBytes)) == 0,
         "valid typed event routed with kind and payload");
  expect(remoteEventNameEquals(lastEvent.name, "sensor", 6),
         "routed typed event name");

  length = encodeRemoteEventValueFrame(
      frame, sizeof(frame), peerId, 0x01020305, "sensor", 6,
      REMOTE_VALUE_UINT, valueBytes, sizeof(valueBytes));
  protocol.handleIncomingData(peerAddress, frame, length);
  expect(eventCalls == 2, "wrong target typed event dropped");

  // Malformed packet and old unknown packet type are ignored.
  length = encodeRemoteSubscribeFrame(frame, sizeof(frame), peerId, 0x01020304,
                                      30, 0xFFFF, "btn", 3);
  protocol.handleIncomingData(peerAddress, frame, length - 1);
  expect(subCalls == 1, "truncated subscribe ignored");

  const uint8_t unknownType[] = {0x7F, 0x11, 0x22, 0x33, 0x44, 1, 2, 3};
  protocol.handleIncomingData(peerAddress, unknownType, sizeof(unknownType));
  expect(subCalls == 1 && unsubCalls == 1 && eventCalls == 2 &&
             userCalls == 0,
         "unknown packet type ignored");

  // Outgoing subscription packets are unicast to the known peer.
  capture.reset();
  expect(protocol.sendSubscribe(peerId, 30, REMOTE_EVENT_FILTER_ANY, "btn_c",
                                5),
         "sendSubscribe succeeds");
  expect(capture.sendCount == 1 && capture.type == PacketType::SUBSCRIBE &&
             capture.target == peerAddress && capture.length == 18,
         "sendSubscribe unicast frame");
  RemoteSubscribePacket sentSub;
  expect(decodeRemoteSubscribeFrame(capture.data, capture.length, sentSub) &&
             sentSub.sourceId == 0x01020304 && sentSub.targetId == peerId &&
             sentSub.lease == 30 && sentSub.filter == REMOTE_EVENT_FILTER_ANY &&
             remoteEventNameEquals(sentSub.name, "btn_c", 5),
         "sendSubscribe encoded fields");

  capture.reset();
  expect(protocol.sendUnsubscribe(peerId, nullptr, 0),
         "sendUnsubscribe all succeeds");
  RemoteUnsubscribePacket sentUnsub;
  expect(capture.type == PacketType::UNSUBSCRIBE && capture.target == peerAddress &&
             decodeRemoteUnsubscribeFrame(capture.data, capture.length,
                                          sentUnsub) &&
             sentUnsub.all && sentUnsub.targetId == peerId,
         "sendUnsubscribe all encoded");

  capture.reset();
  expect(protocol.sendEvent(peerId, "btn_c", 5, args, 2),
         "sendEvent succeeds");
  RemoteEventPacket sentEvent;
  expect(capture.type == PacketType::EVENT && capture.target == peerAddress &&
             decodeRemoteEventFrame(capture.data, capture.length, sentEvent) &&
             sentEvent.kind == REMOTE_EVENT_KIND_ARGS &&
             sentEvent.count == 2 && sentEvent.args[0] == 7 &&
             sentEvent.args[1] == -1 && sentEvent.targetId == peerId,
         "sendEvent encoded");

  capture.reset();
  expect(protocol.sendEventValue(peerId, "btn_c", 5, REMOTE_VALUE_UINT,
                                 valueBytes, sizeof(valueBytes)),
         "sendEventValue succeeds");
  expect(capture.sendCount == 1 && capture.type == PacketType::EVENT &&
             capture.target == peerAddress,
         "sendEventValue unicast frame");
  expect(decodeRemoteEventFrame(capture.data, capture.length, sentEvent) &&
             sentEvent.kind == REMOTE_EVENT_KIND_VALUE &&
             sentEvent.valueType == REMOTE_VALUE_UINT &&
             sentEvent.payloadLen == sizeof(valueBytes) &&
             sentEvent.payload != nullptr &&
             memcmp(sentEvent.payload, valueBytes, sizeof(valueBytes)) == 0 &&
             sentEvent.targetId == peerId,
         "sendEventValue encoded");

  capture.reset();
  expect(!protocol.sendEventValue(peerId, "btn", 3, 5, valueBytes,
                                  sizeof(valueBytes)),
         "sendEventValue rejects invalid value type");
  expect(capture.sendCount == 0, "invalid sendEventValue sends nothing");

  capture.reset();
  expect(!protocol.sendSubscribe(0x77777777, 30, 0xFFFF, "btn", 3),
         "sendSubscribe rejects unknown peer");
  expect(!protocol.sendEvent(0x77777777, "btn", 3, args, 1),
         "sendEvent rejects unknown peer");
  expect(!protocol.sendEventValue(0x77777777, "btn", 3, REMOTE_VALUE_UINT,
                                  valueBytes, sizeof(valueBytes)),
         "sendEventValue rejects unknown peer");
  expect(capture.sendCount == 0, "unknown peer sends nothing");
}

static void testPublisherTableAndLimits() {
  RemoteEventPublisher publisher;
  expect(publisher.count() == 0, "new publisher table is empty");

  expect(!publisher.subscribe(0, "btn", 3, 0xFFFF, 30, 1000),
         "zero peer rejected");
  expect(!publisher.subscribe(0x11111111, "Btn", 3, 0xFFFF, 30, 1000),
         "invalid name rejected");

  for (uint8_t i = 0; i < REMOTE_EVENT_MAX_SUBS_IN; i++) {
    const uint32_t peer = 0x1000 + i;
    expect(publisher.subscribe(peer, "ev", 2, 0xFFFF, 30, 1000),
           "subscribe within limit");
  }
  expect(publisher.count() == REMOTE_EVENT_MAX_SUBS_IN, "table fills to limit");
  expect(!publisher.subscribe(0x9000, "ev", 2, 0xFFFF, 30, 1000),
         "table rejects overflow");

  RemoteEventPublisher upsert;
  expect(upsert.subscribe(0x11111111, "btn", 3, 0xFFFF, 30, 1000),
         "upsert first subscribe");
  expect(upsert.subscribe(0x11111111, "btn", 3, 5, 10, 1000),
         "upsert second subscribe");
  expect(upsert.count() == 1, "upsert reuses entry");
  const RemoteEventPublisher::Entry* entry = upsert.entryAt(0);
  expect(entry && entry->filter == 5 && entry->expiresAt == 11000,
         "upsert updates filter and expiry");

  expect(upsert.unsubscribe(0x11111111, "btn", 3), "unsubscribe existing");
  expect(upsert.count() == 0, "unsubscribe removes entry");
  expect(!upsert.unsubscribe(0x11111111, "btn", 3),
         "unsubscribe missing returns false");

  RemoteEventPublisher defaultLease;
  expect(defaultLease.subscribe(0x11111111, "btn", 3, 0xFFFF, 0, 1000),
         "zero lease accepted");
  entry = defaultLease.entryAt(0);
  expect(entry && entry->expiresAt == 1000 + 30000,
         "zero lease uses default 30 s");

  expect(defaultLease.subscribe(0x11111111, "btn_c", 5, 0xFFFF, 30, 1000),
         "second entry for peer");
  expect(defaultLease.subscribe(0x22222222, "btn", 3, 0xFFFF, 30, 1000),
         "entry for another peer");
  defaultLease.removePeer(0x11111111);
  expect(defaultLease.count() == 1 && defaultLease.entryAt(0)->peerId == 0x22222222,
         "peer lost removes only that peer");

  RemoteEventPublisher expiry;
  expect(expiry.subscribe(0x11111111, "btn", 3, 0xFFFF, 30, 1000),
         "expiry subscribe");
  expiry.cleanup(30999);
  expect(expiry.count() == 1, "entry alive before expiry");
  expiry.cleanup(31000);
  expect(expiry.count() == 0, "entry removed at expiry");

  expect(expiry.subscribe(0x11111111, "btn", 3, 0xFFFF, 30, 1000),
         "unsubscribe-all subscribe");
  expect(expiry.subscribe(0x11111111, "btn_c", 5, 0xFFFF, 30, 1000),
         "unsubscribe-all second subscribe");
  expect(expiry.unsubscribe(0x11111111, nullptr, 0),
         "unsubscribe all with empty name");
  expect(expiry.count() == 0, "unsubscribe all removes peer entries");
}

struct DeliveryLog {
  int count;
  uint32_t lastPeer;
  char name[REMOTE_EVENT_NAME_MAX + 1];
  uint8_t nameLen;
  uint8_t argCount;
  int32_t args[REMOTE_EVENT_MAX_ARGS];
};

static void resetLog(DeliveryLog& log) { memset(&log, 0, sizeof(log)); }

static RemoteEventPublisher::DeliveryCallback logDelivery(DeliveryLog& log) {
  return [&log](uint32_t peerId, const char* name, uint8_t nameLen,
                uint8_t count, const int32_t* args) {
    log.count++;
    log.lastPeer = peerId;
    log.nameLen = nameLen;
    memset(log.name, 0, sizeof(log.name));
    memcpy(log.name, name, nameLen);
    log.argCount = count;
    for (uint8_t i = 0; i < count && i < REMOTE_EVENT_MAX_ARGS; i++) {
      log.args[i] = args[i];
    }
  };
}

static void testPublisherFilterAndExclusion() {
  RemoteEventPublisher publisher;
  expect(publisher.subscribe(0x11111111, "btn", 3, 5, 30, 1000),
         "filtered subscribe");
  DeliveryLog log;
  resetLog(log);

  const int32_t match[1] = {5};
  expect(publisher.publish("btn", 3, 1, match, 1000, logDelivery(log)) == 1,
         "filter matches first arg");
  expect(log.count == 1 && log.lastPeer == 0x11111111 && log.argCount == 1 &&
             log.args[0] == 5 && strcmp(log.name, "btn") == 0,
         "delivery fields");

  resetLog(log);
  const int32_t mismatch[1] = {6};
  expect(publisher.publish("btn", 3, 1, mismatch, 2001, logDelivery(log)) == 0,
         "filter mismatch suppresses delivery");
  expect(publisher.publish("btn", 3, 0, nullptr, 2001, logDelivery(log)) == 0,
         "no args does not match specific filter");
  expect(log.count == 0, "mismatch callback not called");

  expect(publisher.subscribe(0x22222222, "btn", 3, REMOTE_EVENT_FILTER_ANY,
                             30, 1000),
         "any filter subscribe");
  expect(publisher.publish("btn", 3, 0, nullptr, 2002, logDelivery(log)) == 1,
         "any filter matches event without args");
  expect(log.count == 1 && log.lastPeer == 0x22222222,
         "any filter delivery");
  expect(publisher.publish("btn", 3, 1, mismatch, 2003, logDelivery(log)) == 1,
         "any filter plus mismatch delivers to any subscriber");

  RemoteEventPublisher excluded;
  expect(excluded.subscribe(0x11111111, "btn", 3, 0xFFFF, 30, 1000),
         "excluded test subscribe btn");
  expect(excluded.subscribe(0x11111111, "udp", 3, 0xFFFF, 30, 1000),
         "excluded test subscribe udp");
  expect(excluded.subscribe(0x11111111, "remote", 6, 0xFFFF, 30, 1000),
         "excluded test subscribe remote");
  resetLog(log);
  expect(excluded.publish("udp", 3, 1, match, 1000, logDelivery(log)) == 0,
         "udp is not published");
  expect(excluded.publish("remote", 6, 0, nullptr, 1001,
                          logDelivery(log)) == 0,
         "remote is not published");
  expect(log.count == 0, "excluded events are not delivered");
  expect(excluded.publish("btn", 3, 1, match, 1002, logDelivery(log)) == 1,
         "normal event still published");
}

static void testPublisherRateLimit() {
  RemoteEventPublisher publisher;
  expect(publisher.subscribe(0x11111111, "btn", 3, 0xFFFF, 30, 1000),
         "rate limit subscribe");
  expect(publisher.subscribe(0x22222222, "btn", 3, 0xFFFF, 30, 1000),
         "rate limit second peer subscribe");
  DeliveryLog log;
  resetLog(log);
  const int32_t args[1] = {1};

  for (uint8_t i = 0; i < REMOTE_EVENT_RATE_LIMIT; i++) {
    expect(publisher.publish("btn", 3, 1, args, 1000, logDelivery(log)) == 2,
           "publish within rate limit");
  }
  expect(publisher.publish("btn", 3, 1, args, 1000, logDelivery(log)) == 0,
         "publish over rate limit dropped");
  expect(log.count == REMOTE_EVENT_RATE_LIMIT * 2,
         "rate-limited deliveries count");
  expect(publisher.publish("btn", 3, 1, args,
                           1000 + REMOTE_EVENT_RATE_WINDOW_MS,
                           logDelivery(log)) == 2,
         "rate window resets after 1 s");
}

struct TypedDeliveryLog {
  int count;
  uint32_t lastPeer;
  char name[REMOTE_EVENT_NAME_MAX + 1];
  uint8_t nameLen;
  uint8_t valueType;
  uint8_t payload[REMOTE_EVENT_MAX_ARGS * sizeof(int32_t)];
  uint16_t payloadLen;
};

static void resetTypedLog(TypedDeliveryLog& log) { memset(&log, 0, sizeof(log)); }

static RemoteEventPublisher::TypedDeliveryCallback logTypedDelivery(
    TypedDeliveryLog& log) {
  return [&log](uint32_t peerId, const char* name, uint8_t nameLen,
                uint8_t valueType, const uint8_t* payload,
                uint16_t payloadLen) {
    log.count++;
    log.lastPeer = peerId;
    log.nameLen = nameLen;
    memset(log.name, 0, sizeof(log.name));
    memcpy(log.name, name, nameLen);
    log.valueType = valueType;
    log.payloadLen = payloadLen;
    log.payloadLen = payloadLen <= sizeof(log.payload)
                         ? payloadLen
                         : (uint16_t)sizeof(log.payload);
    if (payload && log.payloadLen > 0) {
      memcpy(log.payload, payload, log.payloadLen);
    }
  };
}

static void testPublisherTyped() {
  RemoteEventPublisher publisher;
  expect(publisher.subscribe(0x11111111, "temp", 4, 5, 30, 1000),
         "typed subscribe with filter");
  expect(publisher.subscribe(0x22222222, "temp", 4, REMOTE_EVENT_FILTER_ANY,
                             30, 1000),
         "typed second subscriber");
  expect(publisher.subscribe(0x33333333, "other", 5, REMOTE_EVENT_FILTER_ANY,
                             30, 1000),
         "typed unrelated subscriber");
  expect(publisher.subscribe(0x11111111, "udp", 3, REMOTE_EVENT_FILTER_ANY,
                             30, 1000),
         "typed subscribe udp");
  expect(publisher.subscribe(0x11111111, "remote", 6,
                             REMOTE_EVENT_FILTER_ANY, 30, 1000),
         "typed subscribe remote");

  const uint8_t numeric[4] = {7, 0, 0, 0};
  TypedDeliveryLog log;
  resetTypedLog(log);
  expect(publisher.publishTyped("temp", 4, REMOTE_VALUE_UINT, numeric,
                                sizeof(numeric), 1000,
                                logTypedDelivery(log)) == 2,
         "publishTyped matches by name only and ignores filter");
  expect(log.count == 2 && log.valueType == REMOTE_VALUE_UINT &&
             log.payloadLen == sizeof(numeric) &&
             memcmp(log.payload, numeric, sizeof(numeric)) == 0,
         "publishTyped delivery fields");

  resetTypedLog(log);
  expect(publisher.publishTyped("temp", 4, REMOTE_VALUE_TEXT, nullptr, 0,
                                1001, logTypedDelivery(log)) == 2,
         "publishTyped accepts empty text payload");
  expect(log.count == 2 && log.valueType == REMOTE_VALUE_TEXT &&
             log.payloadLen == 0,
         "publishTyped empty payload fields");

  resetTypedLog(log);
  expect(publisher.publishTyped("missing", 7, REMOTE_VALUE_UINT, numeric,
                                sizeof(numeric), 1002,
                                logTypedDelivery(log)) == 0,
         "publishTyped unknown name delivers nothing");
  expect(publisher.publishTyped("Bad", 3, REMOTE_VALUE_UINT, numeric,
                                sizeof(numeric), 1002,
                                logTypedDelivery(log)) == 0,
         "publishTyped invalid name rejected");
  expect(publisher.publishTyped("temp", 4, REMOTE_VALUE_INT, numeric, 3,
                                1002, logTypedDelivery(log)) == 0,
         "publishTyped invalid value rejected");
  expect(publisher.publishTyped("temp", 4, REMOTE_VALUE_INT, nullptr, 4,
                                1002, logTypedDelivery(log)) == 0,
         "publishTyped missing numeric payload rejected");
  expect(publisher.publishTyped("udp", 3, REMOTE_VALUE_UINT, numeric,
                                sizeof(numeric), 1002,
                                logTypedDelivery(log)) == 0,
         "publishTyped udp is excluded");
  expect(publisher.publishTyped("remote", 6, REMOTE_VALUE_UINT, numeric,
                                sizeof(numeric), 1002,
                                logTypedDelivery(log)) == 0,
         "publishTyped remote is excluded");
  expect(log.count == 0, "rejected publishTyped never calls callback");
}

static void testPublisherTypedSharesRateLimit() {
  RemoteEventPublisher publisher;
  expect(publisher.subscribe(0x11111111, "btn", 3, REMOTE_EVENT_FILTER_ANY,
                             30, 1000),
         "shared limit subscribe first");
  expect(publisher.subscribe(0x22222222, "btn", 3, REMOTE_EVENT_FILTER_ANY,
                             30, 1000),
         "shared limit subscribe second");
  DeliveryLog argsLog;
  resetLog(argsLog);
  const int32_t args[1] = {1};
  for (uint8_t i = 0; i < REMOTE_EVENT_RATE_LIMIT; i++) {
    expect(publisher.publish("btn", 3, 1, args, 1000, logDelivery(argsLog)) == 2,
           "binary publish within shared rate limit");
  }
  TypedDeliveryLog typedLog;
  resetTypedLog(typedLog);
  const uint8_t text[] = {'x'};
  expect(publisher.publishTyped("btn", 3, REMOTE_VALUE_TEXT, text, 1, 1000,
                                logTypedDelivery(typedLog)) == 0,
         "publishTyped shares rate limit with publish");
  expect(typedLog.count == 0, "rate-limited typed publish drops delivery");
  const uint32_t resetAt = 1000 + REMOTE_EVENT_RATE_WINDOW_MS;
  for (uint8_t i = 0; i < REMOTE_EVENT_RATE_LIMIT; i++) {
    expect(publisher.publishTyped("btn", 3, REMOTE_VALUE_TEXT, text, 1, resetAt,
                                  logTypedDelivery(typedLog)) == 2,
           "typed publish resumes after rate window");
  }
  expect(typedLog.count == REMOTE_EVENT_RATE_LIMIT * 2,
         "typed publish delivered after window reset");
  expect(publisher.publishTyped("btn", 3, REMOTE_VALUE_TEXT, text, 1, resetAt,
                                logTypedDelivery(typedLog)) == 0,
         "typed publish also consumes rate tokens");
}

static void testSubscriberLifecycle() {
  RemoteEventSubscriber subscriber;
  expect(subscriber.count() == 0, "new subscriber table is empty");
  expect(!subscriber.subscribe(0, "btn", 3, 0xFFFF, 1000),
         "subscriber rejects zero peer");
  expect(!subscriber.subscribe(0x11111111, "Bad", 3, 0xFFFF, 1000),
         "subscriber rejects invalid name");

  const uint32_t peerId = 0x11111111;
  expect(subscriber.subscribe(peerId, "btn", 3, 5, 1000),
         "subscriber subscribe");
  const RemoteEventSubscriber::Entry* entry = subscriber.entryAt(0);
  expect(entry && entry->peerId == peerId && entry->filter == 5 &&
             entry->nextRenew == 1000,
         "subscriber entry stored");

  struct Sent {
    int count;
    uint32_t peerId;
    char name[REMOTE_EVENT_NAME_MAX + 1];
    uint8_t nameLen;
    uint16_t filter;
    uint8_t lease;
  } sent = {};

  RemoteEventSubscriber::PeerKnownCallback noPeer =
      [](uint32_t) { return false; };
  RemoteEventSubscriber::PeerKnownCallback known =
      [](uint32_t) { return true; };
  RemoteEventSubscriber::SendSubscribeCallback sendOk =
      [&sent](uint32_t peer, const char* name, uint8_t nameLen, uint16_t filter,
              uint8_t lease) {
        sent.count++;
        sent.peerId = peer;
        sent.nameLen = nameLen;
        memset(sent.name, 0, sizeof(sent.name));
        memcpy(sent.name, name, nameLen);
        sent.filter = filter;
        sent.lease = lease;
        return true;
      };

  expect(subscriber.update(1000, noPeer, sendOk) == 0,
         "missing peer sends nothing yet");
  expect(sent.count == 0 && subscriber.entryAt(0)->nextRenew == 1000,
         "missing peer entry stays pending");

  expect(subscriber.update(1000, known, sendOk) == 1,
         "peer appearance sends immediately");
  expect(sent.count == 1 && sent.peerId == peerId && sent.nameLen == 3 &&
             strcmp(sent.name, "btn") == 0 && sent.filter == 5 &&
             sent.lease == REMOTE_EVENT_DEFAULT_LEASE_SEC,
         "subscribe packet fields");
  expect(subscriber.entryAt(0)->nextRenew == 1000 + REMOTE_EVENT_RENEW_MS,
         "nextRenew scheduled");

  expect(subscriber.update(10999, known, sendOk) == 0,
         "no renewal before interval");
  expect(subscriber.update(11000, known, sendOk) == 1 &&
             subscriber.entryAt(0)->nextRenew == 21000,
         "renewal at interval");

  RemoteEventSubscriber::SendSubscribeCallback sendFails =
      [&sent](uint32_t, const char*, uint8_t, uint16_t, uint8_t) {
        sent.count++;
        return false;
      };
  expect(subscriber.update(21000, known, sendFails) == 0,
         "failed send does not schedule renewal");
  expect(subscriber.entryAt(0)->nextRenew == 21000,
         "failed send retried later");
  expect(subscriber.update(21000, known, sendOk) == 1,
         "retry succeeds");

  expect(subscriber.subscribe(peerId, "btn_c", 5, 0xFFFF, 30000),
         "second subscription same peer");
  expect(subscriber.count() == 2, "two entries stored");
  expect(subscriber.unsubscribe(peerId, "btn", 3),
         "unsubscribe one event");
  expect(subscriber.count() == 1 &&
             remoteEventNameEquals(subscriber.entryAt(0)->name, "btn_c", 5),
         "only matching subscription removed");
  expect(!subscriber.unsubscribe(peerId, "btn", 3),
         "unsubscribe missing returns false");
  expect(subscriber.unsubscribe(peerId, nullptr, 0),
         "unsubscribe all for peer");
  expect(subscriber.count() == 0, "all peer subscriptions removed");

  // Outgoing table is RAM-only: a fresh instance starts empty (nothing was
  // persisted to flash).
  RemoteEventSubscriber afterReboot;
  expect(afterReboot.count() == 0,
         "subscriptions are not persisted across restart");
}

static void testSubscriberLimit() {
  RemoteEventSubscriber subscriber;
  for (uint8_t i = 0; i < REMOTE_EVENT_MAX_SUBS_OUT; i++) {
    const uint32_t peer = 0x2000 + i;
    expect(subscriber.subscribe(peer, "ev", 2, 0xFFFF, 1000),
           "subscriber subscribe within limit");
  }
  expect(subscriber.count() == REMOTE_EVENT_MAX_SUBS_OUT,
         "subscriber table fills to limit");
  expect(!subscriber.subscribe(0x9000, "ev", 2, 0xFFFF, 1000),
         "subscriber rejects overflow");
}

static Value makeUintValue(uint32_t value) {
  Value result = {};
  result.type = VAL_UINT;
  result.uintVal = value;
  return result;
}

static Value makeIntValue(int32_t value) {
  Value result = {};
  result.type = VAL_INT;
  result.intVal = value;
  return result;
}

static Value makeStringValue(const char* value) {
  Value result = {};
  result.type = VAL_STRING;
  result.stringVal.data = value;
  result.stringVal.len = (uint8_t)strlen(value);
  return result;
}

static void testScriptSubscribeUnsubscribe() {
  RemoteEventSubscriber subscriber;
  Value result = {};
  Value params[3] = {};

  params[0] = makeUintValue(0x11111111);
  params[1] = makeStringValue("btn_c");
  expect(remoteEventSubscribeScript(subscriber, 2, params, result, 1000),
         "subscribe helper returns true");
  expect(result.type == VAL_INT && result.intVal == 1,
         "subscribe success returns 1");
  expect(subscriber.count() == 1, "subscribe adds an entry");
  const RemoteEventSubscriber::Entry* entry = subscriber.entryAt(0);
  expect(entry && entry->peerId == 0x11111111 && entry->filter == 0xFFFF &&
             entry->nextRenew == 1000 &&
             remoteEventNameEquals(entry->name, "btn_c", 5),
         "subscribe stores peer, name, default filter and renewal");

  params[0] = makeUintValue(0x11111111);
  params[1] = makeStringValue("btn_c");
  params[2] = makeUintValue(5);
  expect(remoteEventSubscribeScript(subscriber, 3, params, result, 2000),
         "subscribe with filter returns true");
  expect(result.intVal == 1, "subscribe with filter returns 1");
  entry = subscriber.entryAt(0);
  expect(entry && entry->filter == 5 && entry->nextRenew == 2000,
         "subscribe updates filter and renewal");
  expect(remoteEventSubscribeScript(subscriber, 3, params, result, 2500),
         "subscribe upsert returns true");
  expect(result.intVal == 1 && subscriber.count() == 1 &&
             subscriber.entryAt(0)->filter == 5 &&
             subscriber.entryAt(0)->nextRenew == 2500,
         "subscribe upserts existing peer/name entry");

  params[1] = makeStringValue("Bad");
  expect(remoteEventSubscribeScript(subscriber, 3, params, result, 3000) &&
             result.intVal == 0 && subscriber.count() == 1,
         "invalid name returns 0 without creating an entry");

  params[0] = makeUintValue(0);
  params[1] = makeStringValue("btn");
  expect(remoteEventSubscribeScript(subscriber, 2, params, result, 3000) &&
             result.intVal == 0,
         "zero peer returns 0");

  params[0] = makeUintValue(0x11111111);
  params[1] = makeStringValue("btn");
  params[2] = makeIntValue(-1);
  expect(remoteEventSubscribeScript(subscriber, 3, params, result, 3000) &&
             result.intVal == 0,
         "negative filter returns 0");
  params[2] = makeIntValue(0x10000);
  expect(remoteEventSubscribeScript(subscriber, 3, params, result, 3000) &&
             result.intVal == 0,
         "filter above u16 returns 0");
  params[2] = makeStringValue("5");
  expect(remoteEventSubscribeScript(subscriber, 3, params, result, 3000) &&
             result.intVal == 0,
         "non-integer filter returns 0");
  expect(remoteEventSubscribeScript(subscriber, 1, params, result, 3000) &&
             result.intVal == 0,
         "missing name returns 0");

  // Add a second entry, remove one by name, then remove all for the peer.
  params[0] = makeUintValue(0x11111111);
  params[1] = makeStringValue("btn");
  expect(remoteEventSubscribeScript(subscriber, 2, params, result, 4000) &&
             result.intVal == 1 && subscriber.count() == 2,
         "second subscription stored");

  params[1] = makeStringValue("btn_c");
  expect(remoteEventUnsubscribeScript(subscriber, 2, params, result) &&
             result.intVal == 1 && subscriber.count() == 1,
         "unsubscribe one removes matching entry");
  expect(remoteEventNameEquals(subscriber.entryAt(0)->name, "btn", 3),
         "unsubscribe one keeps other entry");
  expect(remoteEventUnsubscribeScript(subscriber, 2, params, result) &&
             result.intVal == 0,
         "unsubscribe missing returns 0");

  params[1] = makeStringValue("btn_c");
  expect(remoteEventSubscribeScript(subscriber, 2, params, result, 5000) &&
             result.intVal == 1 && subscriber.count() == 2,
         "re-add second entry for unsubscribe-all test");
  params[1] = makeStringValue("");
  expect(remoteEventUnsubscribeScript(subscriber, 2, params, result) &&
             result.intVal == 1 && subscriber.count() == 0,
         "unsubscribe with empty name removes all peer entries");
  expect(remoteEventUnsubscribeScript(subscriber, 2, params, result) &&
             result.intVal == 0,
         "unsubscribe-all with no entries returns 0");

  params[0] = makeUintValue(0x11111111);
  params[1] = makeStringValue("btn");
  expect(remoteEventSubscribeScript(subscriber, 2, params, result, 6000) &&
             subscriber.count() == 1,
         "subscribe before unsubscribe(peer)");
  expect(remoteEventUnsubscribeScript(subscriber, 1, params, result) &&
             result.intVal == 1 && subscriber.count() == 0,
         "unsubscribe(peer) removes all peer entries");

  params[0] = makeUintValue(0x11111111);
  params[1] = makeStringValue("Bad");
  expect(remoteEventUnsubscribeScript(subscriber, 2, params, result) &&
             result.intVal == 0,
         "invalid unsubscribe name returns 0");
  params[0] = makeUintValue(0);
  params[1] = makeStringValue("btn");
  expect(remoteEventUnsubscribeScript(subscriber, 2, params, result) &&
             result.intVal == 0,
         "zero peer unsubscribe returns 0");

  RemoteEventSubscriber limitSubscriber;
  for (uint8_t i = 0; i < REMOTE_EVENT_MAX_SUBS_OUT; i++) {
    params[0] = makeUintValue(0x2000 + i);
    params[1] = makeStringValue("ev");
    expect(remoteEventSubscribeScript(limitSubscriber, 2, params, result,
                                      1000) &&
               result.intVal == 1,
           "subscribe within subscriber limit returns 1");
  }
  params[0] = makeUintValue(0x9000);
  params[1] = makeStringValue("ev");
  expect(remoteEventSubscribeScript(limitSubscriber, 2, params, result,
                                    1000) &&
             result.intVal == 0,
         "subscribe over limit returns 0");
}

int main() {
  testNameRules();
  testCodecRoundTripAndFrames();
  testCodecRejectsInvalid();
  testPacketMaxSizes();
  testProtocolRoutingAndSend();
  testPublisherTableAndLimits();
  testPublisherFilterAndExclusion();
  testPublisherRateLimit();
  testPublisherTyped();
  testPublisherTypedSharesRateLimit();
  testSubscriberLifecycle();
  testSubscriberLimit();
  testScriptSubscribeUnsubscribe();

  if (failures == 0) {
    printf("All remote events tests passed\n");
    return 0;
  }
  printf("%d remote events test(s) failed\n", failures);
  return 1;
}
