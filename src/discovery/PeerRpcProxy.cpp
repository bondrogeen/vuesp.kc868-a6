#include "./PeerRpcProxy.h"

#include <stdio.h>
#include <string.h>

namespace {

bool isReqIdToken(const char* data, size_t length) {
  if (!data || length == 0) return false;
  for (size_t i = 0; i < length; i++) {
    const char c = data[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) {
      return false;
    }
  }
  return true;
}

bool isCommandToken(const char* data, size_t length) {
  if (!data || length == 0) return false;
  for (size_t i = 0; i < length; i++) {
    const char c = data[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' ||
          c == '_')) {
      return false;
    }
  }
  return true;
}

bool allDigits(const char* data, size_t length) {
  if (!data || length == 0) return false;
  for (size_t i = 0; i < length; i++) {
    if (data[i] < '0' || data[i] > '9') return false;
  }
  return true;
}

bool parseUInt32(const char* data, size_t length, uint32_t& out) {
  if (!allDigits(data, length)) return false;
  uint32_t value = 0;
  for (size_t i = 0; i < length; i++) {
    const uint32_t digit = (uint32_t)(data[i] - '0');
    if (value > (0xFFFFFFFFUL - digit) / 10UL) return false;
    value = value * 10UL + digit;
  }
  out = value;
  return true;
}

bool startsWith(const char* data, size_t length, const char* prefix) {
  const size_t prefixLen = strlen(prefix);
  return length >= prefixLen && memcmp(data, prefix, prefixLen) == 0;
}

bool deadlineReached(uint32_t now, uint32_t deadline) {
  return (int32_t)(now - deadline) >= 0;
}

}  // namespace

bool parsePeerRpcReply(const char* data, size_t length, PeerRpcReply& out) {
  out.reqId = nullptr;
  out.reqIdLen = 0;
  out.isOk = false;
  out.isMore = false;
  out.nextPage = 0;
  out.code = nullptr;
  out.codeLen = 0;
  out.text = nullptr;
  out.textLen = 0;
  out.payload = nullptr;
  out.payloadLen = 0;

  if (!data || length < 4 || length > 0xFFFF || data[0] != '!') return false;

  size_t pos = 1;
  const size_t idStart = pos;
  while (pos < length && data[pos] != ' ') pos++;
  const size_t idLen = pos - idStart;
  if (idLen == 0 || idLen > PEER_RPC_MAX_REQ_ID ||
      !isReqIdToken(data + idStart, idLen) || pos >= length) {
    return false;
  }
  out.reqId = data + idStart;
  out.reqIdLen = (uint8_t)idLen;
  pos++;  // space after reqId

  if (pos >= length) return false;

  if (startsWith(data + pos, length - pos, "ok")) {
    pos += 2;
    if (pos >= length || data[pos] != ' ') return false;
    pos++;
    if (startsWith(data + pos, length - pos, "end")) {
      pos += 3;
      if (pos < length) {
        if (data[pos] != ' ') return false;
        pos++;
      }
      out.isOk = true;
      out.isMore = false;
      out.payload = data + pos;
      out.payloadLen = (uint16_t)(length - pos);
      return true;
    }
    if (startsWith(data + pos, length - pos, "more")) {
      pos += 4;
      if (pos >= length || data[pos] != ' ') return false;
      pos++;
      const size_t pageStart = pos;
      while (pos < length && data[pos] != ' ') pos++;
      if (pos == pageStart ||
          !parseUInt32(data + pageStart, pos - pageStart, out.nextPage)) {
        return false;
      }
      if (pos >= length || data[pos] != ' ') return false;
      pos++;
      out.isOk = true;
      out.isMore = true;
      out.payload = data + pos;
      out.payloadLen = (uint16_t)(length - pos);
      return true;
    }
    return false;
  }

  if (startsWith(data + pos, length - pos, "err")) {
    pos += 3;
    if (pos >= length || data[pos] != ' ') return false;
    pos++;
    const size_t codeStart = pos;
    while (pos < length && data[pos] != ' ') pos++;
    if (pos == codeStart) return false;
    out.code = data + codeStart;
    out.codeLen = (uint8_t)(pos - codeStart);
    if (pos < length) {
      pos++;  // space after code
      out.text = data + pos;
      out.textLen = (uint16_t)(length - pos);
    } else {
      out.text = data + length;
      out.textLen = 0;
    }
    out.isOk = false;
    return true;
  }

  return false;
}

size_t buildPeerRpcRequest(char* out, size_t capacity, const char* reqId,
                           const char* cmd, bool hasPage, uint32_t page) {
  if (!out || capacity == 0 || !reqId || !cmd) return 0;
  const size_t reqIdLen = strlen(reqId);
  const size_t cmdLen = strlen(cmd);
  if (reqIdLen == 0 || reqIdLen > PEER_RPC_MAX_REQ_ID ||
      !isReqIdToken(reqId, reqIdLen)) {
    return 0;
  }
  if (cmdLen == 0 || cmdLen > PEER_RPC_MAX_CMD_NAME ||
      !isCommandToken(cmd, cmdLen)) {
    return 0;
  }

  char number[10];
  size_t numberLen = 0;
  if (hasPage) {
    uint32_t value = page;
    do {
      number[numberLen++] = (char)('0' + (value % 10));
      value /= 10;
    } while (value > 0);
  }

  size_t needed = 1 + reqIdLen + 1 + cmdLen;
  if (hasPage) needed += 1 + numberLen;
  if (needed + 1 > capacity) return 0;

  size_t pos = 0;
  out[pos++] = '@';
  memcpy(out + pos, reqId, reqIdLen);
  pos += reqIdLen;
  out[pos++] = ' ';
  memcpy(out + pos, cmd, cmdLen);
  pos += cmdLen;
  if (hasPage) {
    out[pos++] = ' ';
    for (size_t i = 0; i < numberLen; i++) {
      out[pos++] = number[numberLen - 1 - i];
    }
  }
  out[pos] = '\0';
  return pos;
}

bool parsePeerRpcQuery(const char* peer, const char* cmd, const char* page,
                       PeerRpcParams& out) {
  out.peerId = 0;
  out.cmd[0] = '\0';
  out.cmdLen = 0;
  out.hasPage = false;
  out.page = 0;

  if (!peer || !cmd) return false;
  const size_t peerLen = strlen(peer);
  if (!parseUInt32(peer, peerLen, out.peerId)) return false;
  if (out.peerId == 0 || out.peerId == 0xFFFFFFFFUL) return false;

  const size_t cmdLen = strlen(cmd);
  if (cmdLen == 0 || cmdLen > PEER_RPC_MAX_CMD_NAME ||
      !isCommandToken(cmd, cmdLen)) {
    return false;
  }
  memcpy(out.cmd, cmd, cmdLen);
  out.cmd[cmdLen] = '\0';
  out.cmdLen = (uint8_t)cmdLen;

  if (page && page[0] != '\0') {
    const size_t pageLen = strlen(page);
    if (!parseUInt32(page, pageLen, out.page)) return false;
    out.hasPage = true;
  }
  return true;
}

PeerRpcProxy::PeerRpcProxy() : _seq(0) { reset(); }

void PeerRpcProxy::reset() {
  for (uint8_t i = 0; i < PEER_RPC_MAX_PENDING; i++) {
    _entries[i].active = false;
    _entries[i].peerId = 0;
    _entries[i].reqId[0] = '\0';
    _entries[i].deadline = 0;
    _entries[i].userData = nullptr;
  }
}

int PeerRpcProxy::begin(uint32_t peerId, void* userData, uint32_t now,
                        uint16_t timeoutMs) {
  if (peerId == 0 || peerId == 0xFFFFFFFFUL) return -1;
  int slot = -1;
  for (uint8_t i = 0; i < PEER_RPC_MAX_PENDING; i++) {
    if (!_entries[i].active) {
      slot = (int)i;
      break;
    }
  }
  if (slot < 0) return -1;

  char candidate[PEER_RPC_MAX_REQ_ID + 1];
  bool unique = false;
  for (uint16_t attempt = 0; attempt < 0xFFFF && !unique; attempt++) {
    _seq++;
    if (_seq == 0) _seq = 1;
    snprintf(candidate, sizeof(candidate), "%u", (unsigned)_seq);
    unique = true;
    for (uint8_t i = 0; i < PEER_RPC_MAX_PENDING; i++) {
      if (_entries[i].active && strcmp(_entries[i].reqId, candidate) == 0) {
        unique = false;
        break;
      }
    }
  }
  if (!unique) return -1;

  Pending& entry = _entries[slot];
  entry.active = true;
  entry.peerId = peerId;
  memcpy(entry.reqId, candidate, strlen(candidate) + 1);
  entry.deadline = now + timeoutMs;
  entry.userData = userData;
  return slot;
}

void PeerRpcProxy::cancel(int index) {
  if (index < 0 || index >= PEER_RPC_MAX_PENDING) return;
  _entries[index].active = false;
  _entries[index].peerId = 0;
  _entries[index].reqId[0] = '\0';
  _entries[index].deadline = 0;
  _entries[index].userData = nullptr;
}

PeerRpcProxy::Pending* PeerRpcProxy::get(int index) {
  if (index < 0 || index >= PEER_RPC_MAX_PENDING) return nullptr;
  return &_entries[index];
}

const PeerRpcProxy::Pending* PeerRpcProxy::get(int index) const {
  if (index < 0 || index >= PEER_RPC_MAX_PENDING) return nullptr;
  return &_entries[index];
}

int PeerRpcProxy::findMatch(uint32_t senderId, const PeerRpcReply& reply,
                            uint32_t now) const {
  if (!reply.reqId || reply.reqIdLen == 0) return -1;
  for (uint8_t i = 0; i < PEER_RPC_MAX_PENDING; i++) {
    const Pending& entry = _entries[i];
    if (!entry.active || entry.peerId != senderId) continue;
    if (deadlineReached(now, entry.deadline)) continue;
    if (strlen(entry.reqId) != reply.reqIdLen) continue;
    if (memcmp(entry.reqId, reply.reqId, reply.reqIdLen) == 0) return (int)i;
  }
  return -1;
}

int PeerRpcProxy::findExpired(uint32_t now) const {
  for (uint8_t i = 0; i < PEER_RPC_MAX_PENDING; i++) {
    if (_entries[i].active &&
        deadlineReached(now, _entries[i].deadline)) {
      return (int)i;
    }
  }
  return -1;
}

size_t PeerRpcProxy::activeCount() const {
  size_t count = 0;
  for (uint8_t i = 0; i < PEER_RPC_MAX_PENDING; i++) {
    if (_entries[i].active) count++;
  }
  return count;
}
