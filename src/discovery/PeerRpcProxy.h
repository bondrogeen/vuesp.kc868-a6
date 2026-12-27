#ifndef VUESP_PEER_RPC_PROXY_H
#define VUESP_PEER_RPC_PROXY_H

#include <stddef.h>
#include <stdint.h>

const uint16_t PEER_RPC_TIMEOUT_MS = 400;
const uint8_t PEER_RPC_MAX_PENDING = 4;
const uint8_t PEER_RPC_MAX_REQ_ID = 8;
const size_t PEER_RPC_MAX_CMD_NAME = 24;

// Parsed reply of the minimal read-only TEXT RPC.
struct PeerRpcReply {
  const char* reqId;
  uint8_t reqIdLen;
  bool isOk;
  bool isMore;
  uint32_t nextPage;
  const char* code;
  uint8_t codeLen;
  const char* text;
  uint16_t textLen;
  const char* payload;
  uint16_t payloadLen;
};

bool parsePeerRpcReply(const char* data, size_t length, PeerRpcReply& out);

// Builds "@<reqId> <cmd>[ <page>]" into out. Returns 0 on invalid input or
// when the request does not fit.
size_t buildPeerRpcRequest(char* out, size_t capacity, const char* reqId,
                           const char* cmd, bool hasPage, uint32_t page);

struct PeerRpcParams {
  uint32_t peerId;
  char cmd[PEER_RPC_MAX_CMD_NAME + 1];
  uint8_t cmdLen;
  bool hasPage;
  uint32_t page;
};

// Parses the query values of GET /api/peer/rpc without Arduino String.
bool parsePeerRpcQuery(const char* peer, const char* cmd, const char* page,
                       PeerRpcParams& out);

class PeerRpcProxy {
 public:
  struct Pending {
    bool active;
    uint32_t peerId;
    char reqId[PEER_RPC_MAX_REQ_ID + 1];
    uint32_t deadline;
    void* userData;
  };

  PeerRpcProxy();

  void reset();
  // Allocates a bounded pending slot; returns -1 when the table is full.
  int begin(uint32_t peerId, void* userData, uint32_t now,
            uint16_t timeoutMs = PEER_RPC_TIMEOUT_MS);
  void cancel(int index);
  Pending* get(int index);
  const Pending* get(int index) const;

  // Finds an active, non-expired request matching sender and reply reqId.
  int findMatch(uint32_t senderId, const PeerRpcReply& reply,
                uint32_t now) const;
  // Returns an expired active slot or -1.
  int findExpired(uint32_t now) const;
  size_t activeCount() const;

 private:
  Pending _entries[PEER_RPC_MAX_PENDING];
  uint16_t _seq;
};

#endif
