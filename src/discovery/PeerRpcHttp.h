#ifndef VUESP_PEER_RPC_HTTP_H
#define VUESP_PEER_RPC_HTTP_H

#include <ESPAsyncWebServer.h>
#include <stddef.h>
#include <stdint.h>

// Local studio proxy: GET /api/peer/rpc?peer=<id>&cmd=events.list[&page=].
// It sends the RPC on demand over discovery UDP and completes the HTTP
// response later from loop() without blocking.
void setupPeerRpcHttp(AsyncWebServer& server);
void loopPeerRpcHttp(uint32_t now);
// Returns true when the incoming TEXT was an RPC reply ('!...').
bool handlePeerRpcText(uint32_t senderId, const uint8_t* data, size_t len);

#endif
