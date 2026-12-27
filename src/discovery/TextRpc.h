#ifndef VUESP_TEXT_RPC_H
#define VUESP_TEXT_RPC_H

#include <stddef.h>
#include <stdint.h>

#include "./protocol/DeviceProtocol.h"

// Minimal read-only TEXT RPC over the discovery UDP channel:
//   request:  @<reqId> <cmd> [page] [args]
//   reply:    !<reqId> ok end <payload>
//             !<reqId> ok more <nextPage> <payload>
//             !<reqId> err <code> <text>
// Fixed request buffer, no heap, no String.
const size_t TEXT_RPC_MAX_REQUEST = 128;
const size_t TEXT_RPC_MAX_REQ_ID = 8;
const size_t TEXT_RPC_MAX_COMMAND_NAME = 24;
const uint8_t TEXT_RPC_MAX_COMMANDS = 8;
const uint8_t TEXT_RPC_FLAG_READ_ONLY = 1 << 0;
const uint8_t TEXT_RPC_RATE_LIMIT = 2;
const uint32_t TEXT_RPC_RATE_WINDOW_MS = 1000;
const uint8_t TEXT_RPC_RATE_SENDERS = 4;

struct TextRpcRequest {
  const char* reqId;
  uint8_t reqIdLen;
  const char* cmd;
  uint8_t cmdLen;
  const char* args;
  uint16_t argsLen;
  uint32_t page;
  bool hasPage;
};

class TextRpc;
class TextRpcReply;

using TextRpcHandler = bool (*)(TextRpc& rpc, const TextRpcRequest& request,
                                TextRpcReply& reply);

struct TextRpcCommand {
  const char* name;
  TextRpcHandler handler;
  uint8_t flags;
};

// Writes a reply directly into the DeviceProtocol TX payload area.
class TextRpcReply {
 public:
  bool okEnd();
  bool okMore(uint32_t nextPage);
  bool error(const char* code, const char* text);
  bool write(const char* data, size_t length);
  bool writeText(const char* text);

  size_t length() const { return _length; }
  bool overflowed() const { return _overflowed; }
  bool started() const { return _started; }

 private:
  friend class TextRpc;
  TextRpcReply(uint8_t* buffer, size_t capacity, const char* reqId,
               uint8_t reqIdLen);

  bool appendChar(char value);
  bool append(const char* data, size_t length);
  bool appendUInt(uint32_t value);
  bool begin(const char* status, size_t statusLen);

  uint8_t* _buffer;
  size_t _capacity;
  size_t _length;
  bool _overflowed;
  bool _started;
  const char* _reqId;
  uint8_t _reqIdLen;
};

class TextRpc {
 public:
  TextRpc();

  // Returns false when the payload is not an RPC request (does not start with
  // '@'); callers may then fall back to logging it as plain text.
  bool handle(DeviceProtocol& protocol, uint32_t senderId, const uint8_t* data,
              size_t length);

  // Modules register commands during setup according to enabled features.
  bool registerCommand(const char* name, TextRpcHandler handler, uint8_t flags);
  // Registers the read-only events.list command over pre-generated flash pages.
  bool registerEventsList(const char* const* pages, uint8_t pageCount);

  bool isReadOnlyCommand(const char* name, size_t length) const;
  size_t commandCount() const { return _commandCount; }
  const TextRpcCommand* commandAt(size_t index) const;

 private:
  struct RateEntry {
    uint32_t senderId;
    uint32_t windowStart;
    uint8_t count;
    bool active;
  };

  struct ReplyContext {
    TextRpc* rpc;
    const TextRpcRequest* request;
    TextRpcHandler handler;
    const char* errorCode;
    const char* errorText;
    bool isHelp;
  };

  char _request[TEXT_RPC_MAX_REQUEST + 1];
  TextRpcCommand _commands[TEXT_RPC_MAX_COMMANDS];
  uint8_t _commandCount;
  const char* const* _eventsPages;
  uint8_t _eventsPageCount;
  RateEntry _rates[TEXT_RPC_RATE_SENDERS];

  bool allowSender(uint32_t senderId);
  bool findCommand(const char* name, size_t length,
                   const TextRpcCommand** out) const;
  bool sendError(DeviceProtocol& protocol, uint32_t senderId, const char* reqId,
                 uint8_t reqIdLen, const char* code, const char* text);

  static bool onEventsList(TextRpc& rpc, const TextRpcRequest& request,
                           TextRpcReply& reply);
  bool handleEventsList(const TextRpcRequest& request, TextRpcReply& reply);
  bool handleHelp(const TextRpcRequest& request, TextRpcReply& reply);
  static size_t writeReply(uint8_t* out, size_t capacity, void* context);
};

#endif
