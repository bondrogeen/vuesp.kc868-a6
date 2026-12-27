#include "./PeerRpcHttp.h"

#include "../const/features.h"

#if VUESP_DISCOVERY

#include <stdio.h>

#include "../webserver/webserver.h"
#include "./PeerRpcProxy.h"
#include "./discovery.h"

namespace {

PeerRpcProxy proxy;
// Continuation handles for paused /api/peer/rpc requests, indexed by slot.
AsyncWebServerRequestPtr pendingRequests[PEER_RPC_MAX_PENDING];

void cancelPending(int slot) {
  proxy.cancel(slot);
  if (slot >= 0 && slot < PEER_RPC_MAX_PENDING) {
    pendingRequests[slot].reset();
  }
}

AsyncWebServerRequestPtr takePendingRequest(int slot) {
  if (slot < 0 || slot >= PEER_RPC_MAX_PENDING) {
    return AsyncWebServerRequestPtr();
  }
  AsyncWebServerRequestPtr requestPtr = pendingRequests[slot];
  pendingRequests[slot].reset();
  return requestPtr;
}

void sendJsonError(AsyncWebServerRequest* request, int status,
                   const char* error) {
  char body[64];
  snprintf(body, sizeof(body), "{\"state\":false,\"error\":\"%s\"}", error);
  request->send(status, RES_TYPE_JSON, body);
}

void writeJsonEscaped(AsyncResponseStream& out, const char* data,
                      size_t length) {
  if (!data) return;
  for (size_t i = 0; i < length; i++) {
    const unsigned char c = (unsigned char)data[i];
    switch (c) {
      case '"':
        out.print("\\\"");
        break;
      case '\\':
        out.print("\\\\");
        break;
      case '\n':
        out.print("\\n");
        break;
      case '\r':
        out.print("\\r");
        break;
      case '\t':
        out.print("\\t");
        break;
      default:
        if (c < 0x20) {
          out.printf("\\u%04x", (unsigned)c);
        } else {
          out.write(c);
        }
        break;
    }
  }
}

void sendProxyReply(AsyncWebServerRequest* request, const PeerRpcReply& reply) {
  AsyncResponseStream* response = request->beginResponseStream(RES_TYPE_JSON);
  if (reply.isOk) {
    response->print("{\"state\":true,\"status\":\"ok\",\"more\":");
    response->print(reply.isMore ? "true" : "false");
    if (reply.isMore) {
      response->printf(",\"nextPage\":%u", (unsigned)reply.nextPage);
    }
    response->print(",\"payload\":\"");
    writeJsonEscaped(*response, reply.payload, reply.payloadLen);
    response->print("\"}");
  } else {
    response->print("{\"state\":false,\"status\":\"err\",\"code\":\"");
    writeJsonEscaped(*response, reply.code, reply.codeLen);
    response->print("\",\"text\":\"");
    writeJsonEscaped(*response, reply.text, reply.textLen);
    response->print("\"}");
  }
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void onPeerRpcRequest(AsyncWebServerRequest* request) {
  if (!settings.discovery || !isConnected) {
    sendJsonError(request, 503, "offline");
    return;
  }

  const AsyncWebParameter* peerParam = request->getParam("peer");
  const AsyncWebParameter* cmdParam = request->getParam("cmd");
  const AsyncWebParameter* pageParam = request->getParam("page");

  const char* peer = peerParam ? peerParam->value().c_str() : nullptr;
  const char* cmd = cmdParam ? cmdParam->value().c_str() : nullptr;
  const char* page =
      (pageParam && pageParam->value().length() > 0)
          ? pageParam->value().c_str()
          : nullptr;

  PeerRpcParams params;
  if (!parsePeerRpcQuery(peer, cmd, page, params)) {
    sendJsonError(request, 400, "request");
    return;
  }

  const PeerInfo* peerInfo = protocol.getPeer(params.peerId);
  if (!peerInfo || peerInfo->status != 1) {
    sendJsonError(request, 404, "peer");
    return;
  }
  if (!textRpc.isReadOnlyCommand(params.cmd, params.cmdLen)) {
    sendJsonError(request, 400, "cmd");
    return;
  }

  const uint32_t now = millis();
  const int slot = proxy.begin(params.peerId, request, now);
  if (slot < 0) {
    sendJsonError(request, 409, "busy");
    return;
  }

  PeerRpcProxy::Pending* pending = proxy.get(slot);
  char frame[64];
  const size_t frameLen =
      buildPeerRpcRequest(frame, sizeof(frame), pending->reqId, params.cmd,
                          params.hasPage, params.page);
  if (frameLen == 0) {
    cancelPending(slot);
    sendJsonError(request, 400, "request");
    return;
  }

  request->onDisconnect([slot, request]() {
    PeerRpcProxy::Pending* entry = proxy.get(slot);
    if (entry && entry->active && entry->userData == request) {
      cancelPending(slot);
    }
  });

  if (!protocol.sendRawText(params.peerId, (const uint8_t*)frame, frameLen)) {
    cancelPending(slot);
    sendJsonError(request, 502, "send");
    return;
  }

  pendingRequests[slot] = request->pause();
}

}  // namespace

void setupPeerRpcHttp(AsyncWebServer& server) {
  proxy.reset();
  for (uint8_t i = 0; i < PEER_RPC_MAX_PENDING; i++) {
    pendingRequests[i].reset();
  }
  server.on("/api/peer/rpc", HTTP_GET, onPeerRpcRequest);
}

void loopPeerRpcHttp(uint32_t now) {
  for (;;) {
    const int slot = proxy.findExpired(now);
    if (slot < 0) break;
    AsyncWebServerRequestPtr requestPtr = takePendingRequest(slot);
    if (proxy.get(slot)) proxy.cancel(slot);
    if (auto request = requestPtr.lock()) {
      sendJsonError(request.get(), 504, "timeout");
    }
  }
}

bool handlePeerRpcText(uint32_t senderId, const uint8_t* data, size_t len) {
  if (!data || len == 0 || data[0] != '!') return false;

  PeerRpcReply reply;
  if (!parsePeerRpcReply((const char*)data, len, reply)) return true;

  const int slot = proxy.findMatch(senderId, reply, millis());
  if (slot < 0) return true;

  AsyncWebServerRequestPtr requestPtr = takePendingRequest(slot);
  if (proxy.get(slot)) proxy.cancel(slot);
  if (auto request = requestPtr.lock()) {
    sendProxyReply(request.get(), reply);
  }
  return true;
}

#endif
