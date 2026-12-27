#include "./TextRpc.h"

#include <string.h>

namespace {

bool isReqIdChar(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
}

bool isCommandChar(char c) {
  return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' ||
         c == '_';
}

bool isToken(const char* data, size_t length, bool (*validChar)(char)) {
  if (!data || length == 0) return false;
  for (size_t i = 0; i < length; i++) {
    if (!validChar(data[i])) return false;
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

bool tokenEquals(const char* data, size_t length, const char* text) {
  if (!data || !text) return false;
  const size_t textLen = strlen(text);
  return textLen == length && memcmp(data, text, length) == 0;
}

bool extractReqId(const uint8_t* data, size_t length, const char*& reqId,
                  uint8_t& reqIdLen) {
  if (!data || length < 3 || data[0] != '@') return false;
  size_t pos = 1;
  while (pos < length && data[pos] != ' ') pos++;
  const size_t tokenLen = pos - 1;
  if (tokenLen == 0 || tokenLen > TEXT_RPC_MAX_REQ_ID) return false;
  const char* token = (const char*)(data + 1);
  if (!isToken(token, tokenLen, isReqIdChar)) return false;
  reqId = token;
  reqIdLen = (uint8_t)tokenLen;
  return true;
}

}  // namespace

TextRpcReply::TextRpcReply(uint8_t* buffer, size_t capacity, const char* reqId,
                           uint8_t reqIdLen)
    : _buffer(buffer),
      _capacity(capacity),
      _length(0),
      _overflowed(false),
      _started(false),
      _reqId(reqId),
      _reqIdLen(reqIdLen) {}

bool TextRpcReply::appendChar(char value) {
  if (_overflowed) return false;
  if (_length >= _capacity) {
    _overflowed = true;
    return false;
  }
  _buffer[_length++] = (uint8_t)value;
  return true;
}

bool TextRpcReply::append(const char* data, size_t length) {
  if (_overflowed) return false;
  if (!data && length > 0) {
    _overflowed = true;
    return false;
  }
  if (length > _capacity - _length) {
    _overflowed = true;
    return false;
  }
  if (length > 0) memcpy(_buffer + _length, data, length);
  _length += length;
  return true;
}

bool TextRpcReply::appendUInt(uint32_t value) {
  char digits[10];
  size_t count = 0;
  do {
    digits[count++] = (char)('0' + (value % 10));
    value /= 10;
  } while (value > 0);
  for (size_t i = 0; i < count; i++) {
    if (!appendChar(digits[count - 1 - i])) return false;
  }
  return true;
}

bool TextRpcReply::begin(const char* status, size_t statusLen) {
  if (_started) return false;
  _started = true;
  if (!_reqId || _reqIdLen == 0) {
    _overflowed = true;
    return false;
  }
  if (!appendChar('!')) return false;
  if (!append(_reqId, _reqIdLen)) return false;
  if (!appendChar(' ')) return false;
  return append(status, statusLen);
}

bool TextRpcReply::okEnd() {
  if (_started) return false;
  if (!begin("ok end", 6)) return false;
  return appendChar(' ');
}

bool TextRpcReply::okMore(uint32_t nextPage) {
  if (_started) return false;
  if (!begin("ok more", 7)) return false;
  if (!appendChar(' ')) return false;
  if (!appendUInt(nextPage)) return false;
  return appendChar(' ');
}

bool TextRpcReply::error(const char* code, const char* text) {
  if (_started) return false;
  if (!begin("err", 3)) return false;
  if (!appendChar(' ')) return false;
  if (!append(code, code ? strlen(code) : 0)) return false;
  if (text) {
    if (!appendChar(' ')) return false;
    if (!append(text, strlen(text))) return false;
  }
  return true;
}

bool TextRpcReply::write(const char* data, size_t length) {
  if (!_started || _overflowed) return false;
  return append(data, length);
}

bool TextRpcReply::writeText(const char* text) {
  if (!text) return true;
  return write(text, strlen(text));
}

TextRpc::TextRpc()
    : _commandCount(0), _eventsPages(nullptr), _eventsPageCount(0) {
  for (uint8_t i = 0; i < TEXT_RPC_RATE_SENDERS; i++) {
    _rates[i].senderId = 0;
    _rates[i].windowStart = 0;
    _rates[i].count = 0;
    _rates[i].active = false;
  }
}

bool TextRpc::registerCommand(const char* name, TextRpcHandler handler,
                              uint8_t flags) {
  if (!name || !handler) return false;
  const size_t nameLen = strlen(name);
  if (nameLen == 0 || nameLen > TEXT_RPC_MAX_COMMAND_NAME) return false;
  if (!isToken(name, nameLen, isCommandChar)) return false;
  for (uint8_t i = 0; i < _commandCount; i++) {
    if (strcmp(_commands[i].name, name) == 0) return false;
  }
  if (_commandCount >= TEXT_RPC_MAX_COMMANDS) return false;
  _commands[_commandCount].name = name;
  _commands[_commandCount].handler = handler;
  _commands[_commandCount].flags = flags;
  _commandCount++;
  return true;
}

bool TextRpc::registerEventsList(const char* const* pages, uint8_t pageCount) {
  if (!pages || pageCount == 0) return false;
  _eventsPages = pages;
  _eventsPageCount = pageCount;
  if (!registerCommand("events.list", &TextRpc::onEventsList,
                       TEXT_RPC_FLAG_READ_ONLY)) {
    _eventsPages = nullptr;
    _eventsPageCount = 0;
    return false;
  }
  return true;
}

bool TextRpc::findCommand(const char* name, size_t length,
                          const TextRpcCommand** out) const {
  for (uint8_t i = 0; i < _commandCount; i++) {
    if (strlen(_commands[i].name) == length &&
        memcmp(_commands[i].name, name, length) == 0) {
      if (out) *out = &_commands[i];
      return true;
    }
  }
  return false;
}

const TextRpcCommand* TextRpc::commandAt(size_t index) const {
  if (index >= _commandCount) return nullptr;
  return &_commands[index];
}

bool TextRpc::isReadOnlyCommand(const char* name, size_t length) const {
  if (!name || length == 0) return false;
  if (tokenEquals(name, length, "help")) return true;
  const TextRpcCommand* command = nullptr;
  if (!findCommand(name, length, &command) || !command) return false;
  return (command->flags & TEXT_RPC_FLAG_READ_ONLY) != 0;
}

bool TextRpc::allowSender(uint32_t senderId) {
  const uint32_t now = millis();
  RateEntry* entry = nullptr;
  for (uint8_t i = 0; i < TEXT_RPC_RATE_SENDERS; i++) {
    if (_rates[i].active && _rates[i].senderId == senderId) {
      entry = &_rates[i];
      break;
    }
  }
  if (!entry) {
    for (uint8_t i = 0; i < TEXT_RPC_RATE_SENDERS; i++) {
      if (!_rates[i].active) {
        entry = &_rates[i];
        break;
      }
    }
    if (!entry) {
      // Reuse the entry with the oldest window.
      entry = &_rates[0];
      uint32_t oldestElapsed = now - _rates[0].windowStart;
      for (uint8_t i = 1; i < TEXT_RPC_RATE_SENDERS; i++) {
        const uint32_t elapsed = now - _rates[i].windowStart;
        if (elapsed > oldestElapsed) {
          oldestElapsed = elapsed;
          entry = &_rates[i];
        }
      }
    }
    entry->senderId = senderId;
    entry->windowStart = now;
    entry->count = 0;
    entry->active = true;
  }

  if (now - entry->windowStart >= TEXT_RPC_RATE_WINDOW_MS) {
    entry->windowStart = now;
    entry->count = 0;
  }
  if (entry->count >= TEXT_RPC_RATE_LIMIT) return false;
  entry->count++;
  return true;
}

bool TextRpc::sendError(DeviceProtocol& protocol, uint32_t senderId,
                        const char* reqId, uint8_t reqIdLen, const char* code,
                        const char* text) {
  TextRpcRequest request = {};
  request.reqId = reqId;
  request.reqIdLen = reqIdLen;
  ReplyContext context = {this, &request, nullptr, code, text, false};
  return protocol.sendRawText(senderId, &TextRpc::writeReply, &context);
}

size_t TextRpc::writeReply(uint8_t* out, size_t capacity, void* context) {
  ReplyContext* ctx = (ReplyContext*)context;
  if (!ctx || !ctx->rpc || !ctx->request) return 0;
  TextRpcReply reply(out, capacity, ctx->request->reqId,
                     ctx->request->reqIdLen);
  bool ok = false;
  if (ctx->errorCode) {
    ok = reply.error(ctx->errorCode, ctx->errorText);
  } else if (ctx->isHelp) {
    ok = ctx->rpc->handleHelp(*ctx->request, reply);
  } else if (ctx->handler) {
    ok = ctx->handler(*ctx->rpc, *ctx->request, reply);
  }
  if (!ok || !reply.started() || reply.overflowed() || reply.length() == 0) {
    return 0;
  }
  return reply.length();
}

bool TextRpc::handle(DeviceProtocol& protocol, uint32_t senderId,
                     const uint8_t* data, size_t length) {
  if (!data || length == 0 || data[0] != '@') return false;

  if (length > TEXT_RPC_MAX_REQUEST) {
    const char* reqId = nullptr;
    uint8_t reqIdLen = 0;
    if (!extractReqId(data, length, reqId, reqIdLen)) return true;
    if (!allowSender(senderId)) {
      sendError(protocol, senderId, reqId, reqIdLen, "rate",
                "too many requests");
    } else {
      sendError(protocol, senderId, reqId, reqIdLen, "toolarge",
                "request too long");
    }
    return true;
  }

  memcpy(_request, data, length);
  _request[length] = '\0';

  size_t pos = 1;
  const size_t reqIdStart = pos;
  while (pos < length && _request[pos] != ' ') pos++;
  const size_t reqIdLen = pos - reqIdStart;
  if (reqIdLen == 0 || reqIdLen > TEXT_RPC_MAX_REQ_ID ||
      !isToken(_request + reqIdStart, reqIdLen, isReqIdChar)) {
    return true;
  }
  const char* reqId = _request + reqIdStart;

  if (!allowSender(senderId)) {
    sendError(protocol, senderId, reqId, (uint8_t)reqIdLen, "rate",
              "too many requests");
    return true;
  }

  if (pos >= length) {
    sendError(protocol, senderId, reqId, (uint8_t)reqIdLen, "badreq",
              "missing command");
    return true;
  }

  while (pos < length && _request[pos] == ' ') pos++;
  const size_t cmdStart = pos;
  while (pos < length && _request[pos] != ' ') pos++;
  const size_t cmdLen = pos - cmdStart;
  if (cmdLen == 0 || cmdLen > TEXT_RPC_MAX_COMMAND_NAME ||
      !isToken(_request + cmdStart, cmdLen, isCommandChar)) {
    sendError(protocol, senderId, reqId, (uint8_t)reqIdLen, "badreq",
              "bad command");
    return true;
  }

  size_t rest = pos;
  while (rest < length && _request[rest] == ' ') rest++;
  bool hasPage = false;
  uint32_t page = 0;
  size_t argsStart = rest;
  size_t argsLen = 0;
  if (rest < length) {
    size_t tokenStart = rest;
    size_t tokenEnd = rest;
    while (tokenEnd < length && _request[tokenEnd] != ' ') tokenEnd++;
    if (tokenEnd > tokenStart &&
        allDigits(_request + tokenStart, tokenEnd - tokenStart)) {
      if (!parseUInt32(_request + tokenStart, tokenEnd - tokenStart, page)) {
        sendError(protocol, senderId, reqId, (uint8_t)reqIdLen, "badreq",
                  "bad page");
        return true;
      }
      hasPage = true;
      rest = tokenEnd;
      while (rest < length && _request[rest] == ' ') rest++;
      argsStart = rest;
      argsLen = length - rest;
    } else {
      argsStart = tokenStart;
      argsLen = length - rest;
    }
    while (argsLen > 0 && _request[argsStart + argsLen - 1] == ' ') argsLen--;
  }

  TextRpcRequest request = {};
  request.reqId = reqId;
  request.reqIdLen = (uint8_t)reqIdLen;
  request.cmd = _request + cmdStart;
  request.cmdLen = (uint8_t)cmdLen;
  request.args = argsLen > 0 ? _request + argsStart : nullptr;
  request.argsLen = (uint16_t)argsLen;
  request.page = page;
  request.hasPage = hasPage;

  if (tokenEquals(request.cmd, request.cmdLen, "help")) {
    ReplyContext context = {this, &request, nullptr, nullptr, nullptr, true};
    protocol.sendRawText(senderId, &TextRpc::writeReply, &context);
    return true;
  }

  const TextRpcCommand* command = nullptr;
  if (!findCommand(request.cmd, request.cmdLen, &command) || !command) {
    sendError(protocol, senderId, reqId, (uint8_t)reqIdLen, "unknown",
              "unknown command");
    return true;
  }
  if ((command->flags & TEXT_RPC_FLAG_READ_ONLY) == 0) {
    sendError(protocol, senderId, reqId, (uint8_t)reqIdLen, "readonly",
              "mutating commands are disabled");
    return true;
  }

  ReplyContext context = {this, &request, command->handler, nullptr, nullptr,
                          false};
  protocol.sendRawText(senderId, &TextRpc::writeReply, &context);
  return true;
}

bool TextRpc::onEventsList(TextRpc& rpc, const TextRpcRequest& request,
                           TextRpcReply& reply) {
  return rpc.handleEventsList(request, reply);
}

bool TextRpc::handleEventsList(const TextRpcRequest& request,
                               TextRpcReply& reply) {
  if (request.argsLen > 0) {
    return reply.error("badreq", "unexpected arguments");
  }
  const uint32_t page = request.hasPage ? request.page : 0;
  if (!_eventsPages || _eventsPageCount == 0 ||
      page >= (uint32_t)_eventsPageCount) {
    return reply.error("range", "page out of range");
  }
  const char* payload = _eventsPages[page];
  if (!payload) return reply.error("range", "page out of range");

  const bool hasMore = page + 1 < (uint32_t)_eventsPageCount;
  if (hasMore) {
    if (!reply.okMore(page + 1)) return false;
  } else {
    if (!reply.okEnd()) return false;
  }
  return reply.writeText(payload);
}

bool TextRpc::handleHelp(const TextRpcRequest& request, TextRpcReply& reply) {
  (void)request;
  if (!reply.okEnd()) return false;
  for (uint8_t i = 0; i < _commandCount; i++) {
    if (!reply.writeText(_commands[i].name)) return false;
    if (!reply.write("\n", 1)) return false;
  }
  return true;
}
