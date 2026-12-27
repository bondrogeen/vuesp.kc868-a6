#include <stdio.h>
#include <string.h>

#include "../discovery/PeerRpcProxy.h"
#include "../discovery/TextRpc.h"
#include "../discovery/protocol/DeviceProtocol.h"
#include "../generated/scriptEventsText.h"
#include "arduino_stub.h"

static int failures = 0;

static void expect(bool condition, const char* message) {
  if (!condition) {
    printf("FAIL: %s\n", message);
    failures++;
  }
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
  protocol.onSend([&](const OutgoingPacket& packet) {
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

static void attachRpc(DeviceProtocol& protocol, TextRpc& rpc) {
  protocol.onRawText([&protocol, &rpc](uint32_t senderId,
                                       const uint8_t* data, size_t length) {
    rpc.handle(protocol, senderId, data, length);
  });
}

static size_t payloadLength(const Capture& capture) {
  return capture.length >= PACKET_HEADER_SIZE
             ? capture.length - PACKET_HEADER_SIZE
             : 0;
}

static const char* payloadData(const Capture& capture) {
  return (const char*)(capture.data + PACKET_HEADER_SIZE);
}

static bool payloadStartsWith(const Capture& capture, const char* prefix) {
  const size_t length = payloadLength(capture);
  const size_t prefixLength = strlen(prefix);
  return length >= prefixLength &&
         memcmp(payloadData(capture), prefix, prefixLength) == 0;
}

static void copyPayload(const Capture& capture, char* out, size_t outSize) {
  if (outSize == 0) return;
  size_t length = payloadLength(capture);
  if (length >= outSize) length = outSize - 1;
  memcpy(out, payloadData(capture), length);
  out[length] = '\0';
}

static void deliverText(DeviceProtocol& protocol, uint32_t senderId,
                        uint32_t senderAddress, const char* text) {
  uint8_t frame[PACKET_BUFFER_SIZE];
  const size_t textLength = strlen(text);
  if (PACKET_HEADER_SIZE + textLength > sizeof(frame)) return;
  frame[0] = static_cast<uint8_t>(PacketType::TEXT);
  frame[1] = (senderId >> 24) & 0xFF;
  frame[2] = (senderId >> 16) & 0xFF;
  frame[3] = (senderId >> 8) & 0xFF;
  frame[4] = senderId & 0xFF;
  memcpy(frame + PACKET_HEADER_SIZE, text, textLength);
  protocol.handleIncomingData(senderAddress, frame,
                              PACKET_HEADER_SIZE + textLength);
}

static void deliverNextWindow(DeviceProtocol& protocol, Capture& capture,
                              uint32_t senderId, uint32_t senderAddress,
                              const char* text) {
  stub_millis += 1000;
  capture.reset();
  deliverText(protocol, senderId, senderAddress, text);
}

static bool mutatingCalled = false;
static bool readOnlyCalled = false;
static int pingCalls = 0;

static bool mutatingHandler(TextRpc&, const TextRpcRequest&,
                            TextRpcReply& reply) {
  mutatingCalled = true;
  return reply.okEnd();
}

static bool readOnlyHandler(TextRpc&, const TextRpcRequest&,
                            TextRpcReply& reply) {
  readOnlyCalled = true;
  return reply.okEnd() && reply.writeText("ok");
}

static bool pingHandler(TextRpc&, const TextRpcRequest&, TextRpcReply& reply) {
  pingCalls++;
  return reply.okEnd() && reply.writeText("p");
}

static void testEnvelopeHelp() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  Capture capture;
  attachCapture(protocol, capture);

  TextRpc rpc;
  attachRpc(protocol, rpc);
  const char* pages[] = {"+a\n"};
  expect(rpc.registerEventsList(pages, 1), "register events.list");

  stub_millis = 1000;
  stub_string_constructions = 0;
  deliverText(protocol, 0x1001, 0x0A000001, "@7 help");

  expect(capture.sendCount == 1, "help sends one reply");
  expect(capture.target == 0x0A000001, "help reply unicast to sender");
  expect(capture.type == PacketType::TEXT, "help reply uses TEXT");
  expect(payloadStartsWith(capture, "!7 ok end "), "help envelope ok end");

  char payload[PACKET_BUFFER_SIZE];
  copyPayload(capture, payload, sizeof(payload));
  expect(strstr(payload, "events.list") != nullptr,
         "help lists events.list");
  expect(stub_string_constructions == 0,
         "RPC path does not construct String");
}

static void testUnknownAndMalformed() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  Capture capture;
  attachCapture(protocol, capture);

  TextRpc rpc;
  attachRpc(protocol, rpc);
  const char* pages[] = {"+a\n"};
  rpc.registerEventsList(pages, 1);
  stub_millis = 1000;

  deliverNextWindow(protocol, capture, 0x1002, 0x0A000002, "@8 nope");
  expect(payloadStartsWith(capture, "!8 err unknown "),
         "unknown command returns err unknown");
  expect(capture.target == 0x0A000002, "unknown reply is unicast");

  deliverNextWindow(protocol, capture, 0x1002, 0x0A000002, "@10");
  expect(payloadStartsWith(capture, "!10 err badreq "),
         "missing command returns err badreq");

  deliverNextWindow(protocol, capture, 0x1002, 0x0A000002, "@ bad");
  expect(capture.sendCount == 0, "invalid reqId request is ignored");

  deliverNextWindow(protocol, capture, 0x1002, 0x0A000002,
                    "@11 Events.List");
  expect(payloadStartsWith(capture, "!11 err badreq "),
         "invalid command token returns err badreq");

  deliverNextWindow(protocol, capture, 0x1002, 0x0A000002,
                    "@12 events.list 99999999999999999999");
  expect(payloadStartsWith(capture, "!12 err badreq "),
         "overflowing page returns err badreq");

  char oversized[160];
  strcpy(oversized, "@14 events.list ");
  const size_t baseLen = strlen(oversized);
  memset(oversized + baseLen, 'a', sizeof(oversized) - baseLen - 1);
  oversized[sizeof(oversized) - 1] = '\0';
  deliverNextWindow(protocol, capture, 0x1002, 0x0A000002, oversized);
  expect(payloadStartsWith(capture, "!14 err toolarge "),
         "oversized request returns err toolarge");
}

static void testReadOnlyPolicy() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  Capture capture;
  attachCapture(protocol, capture);

  TextRpc rpc;
  attachRpc(protocol, rpc);
  expect(rpc.registerCommand("mutate", mutatingHandler, 0),
         "register mutating command");
  expect(rpc.registerCommand("ro.cmd", readOnlyHandler,
                             TEXT_RPC_FLAG_READ_ONLY),
         "register read-only command");
  stub_millis = 1000;
  mutatingCalled = false;
  readOnlyCalled = false;

  deliverNextWindow(protocol, capture, 0x1003, 0x0A000003, "@1 mutate");
  expect(payloadStartsWith(capture, "!1 err readonly "),
         "mutating command is rejected");
  expect(!mutatingCalled, "mutating handler is not called");

  deliverNextWindow(protocol, capture, 0x1003, 0x0A000003, "@2 ro.cmd");
  expect(payloadStartsWith(capture, "!2 ok end ok"),
         "read-only command is dispatched");
  expect(readOnlyCalled, "read-only handler is called");
}

static void testRateLimit() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  Capture capture;
  attachCapture(protocol, capture);

  TextRpc rpc;
  attachRpc(protocol, rpc);
  expect(rpc.registerCommand("ping", pingHandler, TEXT_RPC_FLAG_READ_ONLY),
         "register ping");
  stub_millis = 1000;
  pingCalls = 0;

  capture.reset();
  deliverText(protocol, 0x1004, 0x0A000004, "@1 ping");
  expect(payloadStartsWith(capture, "!1 ok end p"), "first ping handled");

  capture.reset();
  deliverText(protocol, 0x1004, 0x0A000004, "@2 ping");
  expect(payloadStartsWith(capture, "!2 ok end p"), "second ping handled");

  capture.reset();
  deliverText(protocol, 0x1004, 0x0A000004, "@3 ping");
  expect(payloadStartsWith(capture, "!3 err rate "),
         "third ping in second is rate limited");
  expect(capture.target == 0x0A000004, "rate error is unicast");
  expect(pingCalls == 2, "rate-limited request does not call handler");

  stub_millis += 1000;
  capture.reset();
  deliverText(protocol, 0x1004, 0x0A000004, "@4 ping");
  expect(payloadStartsWith(capture, "!4 ok end p"),
         "request after new window is handled");
  expect(pingCalls == 3, "handler called after window reset");
}

static void testEventsListPaging() {
  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  Capture capture;
  attachCapture(protocol, capture);

  TextRpc rpc;
  attachRpc(protocol, rpc);
  const char* pages[] = {"+a\n", "+b\n", "+c\n"};
  expect(rpc.registerEventsList(pages, 3), "register 3 pages");
  stub_millis = 1000;

  deliverNextWindow(protocol, capture, 0x1005, 0x0A000005, "@1 events.list");
  expect(payloadStartsWith(capture, "!1 ok more 1 +a\n"),
         "default page 0 returns more 1");

  deliverNextWindow(protocol, capture, 0x1005, 0x0A000005,
                    "@2 events.list 1");
  expect(payloadStartsWith(capture, "!2 ok more 2 +b\n"),
         "page 1 returns more 2");

  deliverNextWindow(protocol, capture, 0x1005, 0x0A000005,
                    "@3 events.list 2");
  expect(payloadStartsWith(capture, "!3 ok end +c\n"),
         "last page returns ok end");

  deliverNextWindow(protocol, capture, 0x1005, 0x0A000005,
                    "@4 events.list 3");
  expect(payloadStartsWith(capture, "!4 err range "),
         "out-of-range page returns err range");

  deliverNextWindow(protocol, capture, 0x1005, 0x0A000005,
                    "@5 events.list 0 extra");
  expect(payloadStartsWith(capture, "!5 err badreq "),
         "unexpected args returns err badreq");

  TextRpc realRpc;
  attachRpc(protocol, realRpc);
  expect(realRpc.registerEventsList(kScriptEventsPages, kScriptEventsPageCount),
         "real generated pages register");
  deliverNextWindow(protocol, capture, 0x1005, 0x0A000005, "@6 events.list");
  char payload[PACKET_BUFFER_SIZE];
  copyPayload(capture, payload, sizeof(payload));
  expect(strstr(payload, "+btn:gpio,value") != nullptr,
         "real generated events page contains catalog");
}

static void testRegistryScope() {
  TextRpc rpc;
  expect(rpc.commandCount() == 0, "fresh registry is empty");
  expect(!rpc.registerEventsList(nullptr, 1), "null pages rejected");
  expect(!rpc.registerEventsList(kScriptEventsPages, 0),
         "zero pages rejected");
  expect(rpc.commandCount() == 0, "rejected registration adds no command");

  expect(rpc.registerEventsList(kScriptEventsPages, kScriptEventsPageCount),
         "events.list registers when script feature is enabled");
  expect(rpc.commandCount() == 1, "only events.list is registered");
  const TextRpcCommand* command = rpc.commandAt(0);
  expect(command && strcmp(command->name, "events.list") == 0 &&
             (command->flags & TEXT_RPC_FLAG_READ_ONLY) != 0,
         "events.list entry is read-only");
  expect(!rpc.isReadOnlyCommand("modbus", 6), "modbus is not registered");
  expect(!rpc.isReadOnlyCommand("info", 4), "info is not registered");
  expect(!rpc.isReadOnlyCommand("data", 4), "data is not registered");

  DeviceProtocol protocol;
  protocol.setup(0x01020304);
  Capture capture;
  attachCapture(protocol, capture);
  attachRpc(protocol, rpc);
  stub_millis = 1000;

  deliverNextWindow(protocol, capture, 0x1006, 0x0A000006, "@1 modbus");
  expect(payloadStartsWith(capture, "!1 err unknown "),
         "modbus command is absent");
  deliverNextWindow(protocol, capture, 0x1006, 0x0A000006, "@2 info");
  expect(payloadStartsWith(capture, "!2 err unknown "),
         "info command is absent");
  deliverNextWindow(protocol, capture, 0x1006, 0x0A000006, "@3 data");
  expect(payloadStartsWith(capture, "!3 err unknown "),
         "data command is absent");

  deliverNextWindow(protocol, capture, 0x1006, 0x0A000006, "@4 help");
  char payload[PACKET_BUFFER_SIZE];
  copyPayload(capture, payload, sizeof(payload));
  expect(strstr(payload, "events.list") != nullptr, "help contains events.list");
  expect(strstr(payload, "modbus") == nullptr, "help has no modbus stub");
  expect(strstr(payload, "info") == nullptr, "help has no info stub");
  expect(strstr(payload, "data") == nullptr, "help has no data stub");
}

static void testReplyParser() {
  PeerRpcReply reply;
  const char* endReply = "!7 ok end +btn:gpio,value\n";
  expect(parsePeerRpcReply(endReply, strlen(endReply), reply),
         "parse ok end reply");
  expect(reply.isOk && !reply.isMore && reply.reqIdLen == 1 &&
             reply.reqId[0] == '7',
         "ok end metadata");
  const char* expectedPayload = "+btn:gpio,value\n";
  expect(reply.payloadLen == strlen(expectedPayload) &&
             memcmp(reply.payload, expectedPayload, reply.payloadLen) == 0,
         "ok end payload preserved");

  const char* moreReply = "!req1 ok more 2 +b\n";
  expect(parsePeerRpcReply(moreReply, strlen(moreReply), reply),
         "parse ok more reply");
  expect(reply.isOk && reply.isMore && reply.reqIdLen == 4 &&
             memcmp(reply.reqId, "req1", 4) == 0 && reply.nextPage == 2,
         "ok more metadata");
  expect(reply.payloadLen == 3 && memcmp(reply.payload, "+b\n", 3) == 0,
         "ok more payload preserved");

  const char* errReply = "!9 err range page out of range";
  expect(parsePeerRpcReply(errReply, strlen(errReply), reply),
         "parse err reply");
  expect(!reply.isOk && reply.codeLen == 5 &&
             memcmp(reply.code, "range", 5) == 0,
         "err code parsed");
  expect(reply.textLen == strlen("page out of range") &&
             memcmp(reply.text, "page out of range", reply.textLen) == 0,
         "err text parsed");

  expect(parsePeerRpcReply("!1 ok end", strlen("!1 ok end"), reply) &&
             reply.isOk && reply.payloadLen == 0,
         "ok end with empty payload");
  expect(parsePeerRpcReply("!1 ok end ", strlen("!1 ok end "), reply) &&
             reply.isOk && reply.payloadLen == 0,
         "ok end with trailing space and empty payload");

  expect(!parsePeerRpcReply("", 0, reply), "reject empty reply");
  expect(!parsePeerRpcReply("7 ok end x", strlen("7 ok end x"), reply),
         "reject missing bang");
  expect(!parsePeerRpcReply("! ok end x", strlen("! ok end x"), reply),
         "reject empty reqId");
  expect(!parsePeerRpcReply("!7 nope end x", strlen("!7 nope end x"), reply),
         "reject unknown status");
  expect(!parsePeerRpcReply("!7 ok maybe x", strlen("!7 ok maybe x"), reply),
         "reject unknown result kind");
  expect(!parsePeerRpcReply("!7 ok more x y", strlen("!7 ok more x y"), reply),
         "reject non-numeric nextPage");
  expect(!parsePeerRpcReply("!7 err", strlen("!7 err"), reply),
         "reject err without code");
}

static void testRequestBuilder() {
  char out[64];
  expect(buildPeerRpcRequest(out, sizeof(out), "7", "events.list", false, 0) ==
             strlen("@7 events.list") &&
             strcmp(out, "@7 events.list") == 0,
         "build request without page");
  expect(buildPeerRpcRequest(out, sizeof(out), "7", "events.list", true, 2) ==
             strlen("@7 events.list 2") &&
             strcmp(out, "@7 events.list 2") == 0,
         "build request with page");
  expect(buildPeerRpcRequest(out, sizeof(out), "a", "events.list", true, 0) ==
             strlen("@a events.list 0"),
         "build request with zero page");

  expect(buildPeerRpcRequest(out, 5, "7", "events.list", false, 0) == 0,
         "reject too small request buffer");
  expect(buildPeerRpcRequest(out, sizeof(out), "", "events.list", false, 0) ==
             0,
         "reject empty reqId");
  expect(buildPeerRpcRequest(out, sizeof(out), "bad id", "events.list", false,
                             0) == 0,
         "reject invalid reqId");
  expect(buildPeerRpcRequest(out, sizeof(out), "7", "Events.List", false, 0) ==
             0,
         "reject invalid cmd");
}

static void testQueryParser() {
  PeerRpcParams params;
  expect(parsePeerRpcQuery("123", "events.list", nullptr, params),
         "parse query without page");
  expect(params.peerId == 123 && params.cmdLen == 11 &&
             strcmp(params.cmd, "events.list") == 0 && !params.hasPage,
         "query fields without page");

  expect(parsePeerRpcQuery("4294967294", "events.list", "2", params),
         "parse query with page");
  expect(params.peerId == 4294967294UL && params.hasPage && params.page == 2,
         "query fields with page");

  expect(parsePeerRpcQuery("1", "events.list", "", params) &&
             !params.hasPage,
         "empty page means absent");

  expect(!parsePeerRpcQuery(nullptr, "events.list", nullptr, params),
         "reject missing peer");
  expect(!parsePeerRpcQuery("1", nullptr, nullptr, params),
         "reject missing cmd");
  expect(!parsePeerRpcQuery("0", "events.list", nullptr, params),
         "reject zero peer");
  expect(!parsePeerRpcQuery("4294967295", "events.list", nullptr, params),
         "reject broadcast peer");
  expect(!parsePeerRpcQuery("abc", "events.list", nullptr, params),
         "reject non-numeric peer");
  expect(!parsePeerRpcQuery("1", "", nullptr, params), "reject empty cmd");
  expect(!parsePeerRpcQuery("1", "Events.List", nullptr, params),
         "reject invalid cmd token");
  expect(!parsePeerRpcQuery("1", "events.list", "x", params),
         "reject non-numeric page");
  expect(!parsePeerRpcQuery("1", "events.list", "4294967296", params),
         "reject overflowing page");
}

static void testPendingTable() {
  PeerRpcProxy proxy;
  expect(proxy.activeCount() == 0, "new pending table is empty");

  const int a = proxy.begin(0x1111, (void*)1, 1000);
  const int b = proxy.begin(0x2222, (void*)2, 1000);
  expect(a >= 0 && b >= 0 && a != b, "allocate two pending slots");

  const PeerRpcProxy::Pending* pa = proxy.get(a);
  const PeerRpcProxy::Pending* pb = proxy.get(b);
  expect(pa && pb && pa->active && pb->active, "slots active");
  expect(pa->peerId == 0x1111 && pa->userData == (void*)1 &&
             pa->deadline == 1000 + PEER_RPC_TIMEOUT_MS,
         "pending metadata stored");
  expect(strcmp(pa->reqId, pb->reqId) != 0, "pending reqIds are unique");

  char replyText[64];
  snprintf(replyText, sizeof(replyText), "!%s ok end hi", pa->reqId);
  PeerRpcReply reply;
  expect(parsePeerRpcReply(replyText, strlen(replyText), reply),
         "parse pending reply");
  expect(proxy.findMatch(0x1111, reply, 1100) == a,
         "findMatch matches peer and reqId");
  expect(proxy.findMatch(0x3333, reply, 1100) == -1,
         "findMatch rejects wrong sender");
  expect(proxy.findMatch(0x1111, reply,
                         1000 + PEER_RPC_TIMEOUT_MS) == -1,
         "findMatch rejects expired request");
  expect(proxy.findExpired(1000 + PEER_RPC_TIMEOUT_MS - 1) == -1,
         "not expired before deadline");
  expect(proxy.findExpired(1000 + PEER_RPC_TIMEOUT_MS) >= 0,
         "expired at deadline");

  proxy.cancel(a);
  expect(proxy.activeCount() == 1 && proxy.get(a) && !proxy.get(a)->active,
         "cancel releases slot");

  const int c = proxy.begin(0x3333, (void*)3, 1000);
  const int d = proxy.begin(0x4444, (void*)4, 1000);
  const int e = proxy.begin(0x5555, (void*)5, 1000);
  expect(c >= 0 && d >= 0 && e >= 0 && proxy.activeCount() == 4,
         "pending table fills to bound");
  expect(proxy.begin(0x6666, (void*)6, 1000) == -1,
         "pending table rejects overflow");
  expect(proxy.begin(0, (void*)7, 1000) == -1,
         "pending rejects zero peer");
  expect(proxy.begin(0xFFFFFFFFUL, (void*)8, 1000) == -1,
         "pending rejects broadcast peer");

  proxy.reset();
  expect(proxy.activeCount() == 0 && proxy.begin(0x1111, nullptr, 2000) >= 0,
         "reset clears pending table");
}

int main() {
  testEnvelopeHelp();
  testUnknownAndMalformed();
  testReadOnlyPolicy();
  testRateLimit();
  testEventsListPaging();
  testRegistryScope();
  testReplyParser();
  testRequestBuilder();
  testQueryParser();
  testPendingTable();

  if (failures == 0) {
    printf("All text RPC tests passed\n");
    return 0;
  }
  printf("%d text RPC test(s) failed\n", failures);
  return 1;
}
