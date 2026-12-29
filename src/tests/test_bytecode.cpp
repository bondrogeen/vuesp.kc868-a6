#include <stdio.h>
#include <string.h>

#include "../discovery/RemoteEvents.h"
#include "../runner/bytecode/BytecodeFormat.h"
#include "../runner/bytecode/BytecodeVM.h"
#include "../runner/bytecode/BytecodeVerifier.h"
#include "../runner/bytecode/Opcode.h"
#include "arduino_stub.h"
#include "fixtures/bytecode_vectors.h"

using namespace vuesp::bytecode;

static const FunctionSpec kFunctions[] = {
    {1, "fade", 3, 3, VALUE_INT},
    {2, "udp", 1, 2, VALUE_INT},
    {3, "subscribe", 2, 3, VALUE_INT},
    {5, "emit", 2, 2, VALUE_INT},
    {8, "getData", 1, 1, VALUE_ANY},
};

static const EventSpec kEvents[] = {
    {1, "btn", 2},
    {2, "btn_c", 3},
    {3, "btn_l", 2},
    {4, "btn_r", 2},
    {10, "udp", 3},
    {30, "remote", 0, "", "remote event from peer", true},
};

static const Capabilities kCaps = {
    1,
    VBC_MAX_CODE_BYTES,
    64,
    {10, 10, 5, 2, 5, 40, 4, 4},
    32,
    64,
    32,
    300,
    3000,
    kFunctions,
    5,
    kEvents,
    6,
};

static void fixCrc(uint8_t* data, uint16_t size) {
  const uint16_t crcOffset = kHeaderSize - 4;
  const uint32_t crc = crc32Container(data, size);
  writeU32(data + crcOffset, crc);
}

static int failures = 0;

static void expect(bool condition, const char* message) {
  if (!condition) {
    printf("FAIL: %s\n", message);
    failures++;
  }
}

struct HandlerBuildSpec {
  uint8_t eventId;
  const char* name;
  const uint8_t* code;
  uint8_t codeLength;
  uint32_t peerId;
};

// Builds a minimal VBC3 container with a HALT main entry and one handler per
// spec. Handler name constants use ConstantTag::NAME.
static uint16_t buildHandlerContainer(uint8_t* out, size_t capacity,
                                      const HandlerBuildSpec* handlers,
                                      uint8_t handlerCount) {
  uint8_t constants[256];
  uint16_t constantsSize = 0;
  for (uint8_t i = 0; i < handlerCount; i++) {
    const uint16_t nameLen = (uint16_t)strlen(handlers[i].name);
    if (constantsSize + 3u + nameLen > sizeof(constants)) return 0;
    constants[constantsSize++] = (uint8_t)ConstantTag::NAME;
    writeU16(constants + constantsSize, nameLen);
    constantsSize = (uint16_t)(constantsSize + 2);
    memcpy(constants + constantsSize, handlers[i].name, nameLen);
    constantsSize = (uint16_t)(constantsSize + nameLen);
  }

  uint8_t code[512];
  code[0] = (uint8_t)Opcode::HALT;
  uint16_t codeLength = 1;
  uint16_t entries[16];
  uint16_t ends[16];
  if (handlerCount > sizeof(entries) / sizeof(entries[0])) return 0;
  for (uint8_t i = 0; i < handlerCount; i++) {
    if (codeLength + handlers[i].codeLength > sizeof(code)) return 0;
    entries[i] = codeLength;
    memcpy(code + codeLength, handlers[i].code, handlers[i].codeLength);
    codeLength = (uint16_t)(codeLength + handlers[i].codeLength);
    ends[i] = codeLength;
  }

  const uint16_t total = (uint16_t)(kHeaderSize + constantsSize + codeLength +
                                    handlerCount * kHandlerSize);
  if (!out || total > capacity) return 0;
  memset(out, 0, total);
  memcpy(out, "VBC3", 4);
  out[4] = kVersion;
  out[5] = 0;
  writeU16(out + 6, kHeaderSize);
  writeU16(out + 8, codeLength);
  writeU16(out + 10, handlerCount);
  writeU16(out + 12, 0);
  writeU16(out + 14, handlerCount);
  writeU16(out + 16, 0);
  writeU16(out + 18, 1);
  writeU32(out + 20, 0);

  uint16_t offset = kHeaderSize;
  memcpy(out + offset, constants, constantsSize);
  offset = (uint16_t)(offset + constantsSize);
  memcpy(out + offset, code, codeLength);
  offset = (uint16_t)(offset + codeLength);
  for (uint8_t i = 0; i < handlerCount; i++) {
    out[offset++] = handlers[i].eventId;
    writeU16(out + offset, i);
    offset = (uint16_t)(offset + 2);
    writeU16(out + offset, entries[i]);
    offset = (uint16_t)(offset + 2);
    writeU16(out + offset, ends[i]);
    offset = (uint16_t)(offset + 2);
    writeU32(out + offset, handlers[i].peerId);
    offset = (uint16_t)(offset + 4);
  }
  writeU32(out + (kHeaderSize - 4), crc32Container(out, total));
  return total;
}

static bool verifySingleHandler(uint8_t eventId, const char* name,
                                const uint8_t* code, uint8_t codeLength,
                                const Capabilities& caps,
                                VerifyError* outError = nullptr,
                                uint32_t peerId = 0) {
  uint8_t container[256];
  HandlerBuildSpec spec = {eventId, name, code, codeLength, peerId};
  const uint16_t size =
      buildHandlerContainer(container, sizeof(container), &spec, 1);
  if (size == 0) return false;
  ContainerView view;
  ParseError parseError;
  if (!parseContainer(container, size, view, parseError)) return false;
  VerifyResult verify;
  const bool ok = verifyContainer(view, caps, verify);
  if (outError) *outError = verify.error;
  return ok;
}

static void testFixturesParseAndVerify() {
  for (uint16_t i = 0; i < fixtures::kAllCount; i++) {
    ContainerView view;
    ParseError parseError;
    const bool parsed =
        parseContainer(fixtures::kAll[i].data, fixtures::kAll[i].size, view, parseError);
    if (!parsed) {
      printf("FAIL parse %s: %s\n", fixtures::kAll[i].name, parseErrorName(parseError));
      failures++;
      continue;
    }
    VerifyResult verify;
    if (!verifyContainer(view, kCaps, verify)) {
      printf("FAIL verify %s: %s at %u\n", fixtures::kAll[i].name,
             verifyErrorName(verify.error), (unsigned)verify.offset);
      failures++;
    }
  }
}

static void testBadMagic() {
  uint8_t copy[fixtures::kAll[0].size];
  memcpy(copy, fixtures::kAll[0].data, fixtures::kAll[0].size);
  copy[0] = 'X';
  ContainerView view;
  ParseError error;
  expect(!parseContainer(copy, fixtures::kAll[0].size, view, error), "bad magic must fail");
  expect(error == ParseError::MAGIC, "bad magic error");
}

static void testBadCrc() {
  uint8_t copy[fixtures::kAll[0].size];
  memcpy(copy, fixtures::kAll[0].data, fixtures::kAll[0].size);
  copy[fixtures::kAll[0].size - 2] ^= 0xff;
  ContainerView view;
  ParseError error;
  expect(!parseContainer(copy, fixtures::kAll[0].size, view, error), "bad crc must fail");
  expect(error == ParseError::CRC, "bad crc error");
}

static void testBadJump() {
  uint8_t copy[fixtures::kAll[2].size];
  memcpy(copy, fixtures::kAll[2].data, fixtures::kAll[2].size);
  ContainerView view;
  ParseError parseError;
  expect(parseContainer(copy, fixtures::kAll[2].size, view, parseError), "fixture parses");
  // while_loop: find the first JUMP and point it outside the code.
  uint16_t jump = 0xffff;
  for (uint16_t i = 0; i + 2 < view.header.codeLength; i++) {
    if (view.code[i] == (uint8_t)Opcode::JUMP) {
      jump = i;
      break;
    }
  }
  expect(jump != 0xffff, "while fixture has a jump");
  if (jump != 0xffff) {
    const uint16_t target = (uint16_t)(view.header.codeLength + 8);
    copy[kHeaderSize + view.constantsSize + jump + 1] =
        (uint8_t)(target & 0xff);
    copy[kHeaderSize + view.constantsSize + jump + 2] =
        (uint8_t)((target >> 8) & 0xff);
    fixCrc(copy, fixtures::kAll[2].size);
    ContainerView patched;
    expect(parseContainer(copy, fixtures::kAll[2].size, patched, parseError), "patched fixture parses");
    VerifyResult verify;
    expect(!verifyContainer(patched, kCaps, verify), "bad jump must fail");
    expect(verify.error == VerifyError::JUMP, "bad jump error");
  }
}

static void testFuzzParse() {
  uint8_t buffer[128];
  for (uint16_t i = 0; i < 10000; i++) {
    const uint16_t size = (uint16_t)(i % sizeof(buffer));
    for (uint16_t j = 0; j < size; j++) {
      buffer[j] = (uint8_t)((i * 31u + j * 17u + 13u) & 0xff);
    }
    ContainerView view;
    ParseError error;
    (void)parseContainer(buffer, size, view, error);
  }
  expect(true, "fuzz parse completed");
}

// ---------------------------------------------------------------------------
// VM tests

static uint16_t g_ports[64];
static uint32_t g_date;
static char g_log[256];
static bool g_hasFade;
static int32_t g_fadeArgs[3];
static uint32_t g_fadeAdvanceUs;

static void resetVmState() {
  memset(g_ports, 0, sizeof(g_ports));
  g_date = 0;
  memset(g_log, 0, sizeof(g_log));
  memset(g_fadeArgs, 0, sizeof(g_fadeArgs));
  g_hasFade = false;
  g_fadeAdvanceUs = 0;
  stub_millis = 0;
  stub_micros_offset = 0;
}

static bool testPortProvider(uint8_t gpio, uint8_t action, uint16_t& value) {
  if (gpio >= sizeof(g_ports) / sizeof(g_ports[0])) return false;
  if (action == PORT_WRITE) {
    g_ports[gpio] = value;
  } else {
    value = g_ports[gpio];
  }
  return true;
}

static bool testDataProvider(const char* id, DataKind kind, DataValue& value, bool write,
                             void*) {
  if (strcmp(id, "$info.date") != 0) return false;
  if (write) {
    if (kind != KIND_UINT) return false;
    g_date = value.uintVal;
    return true;
  }
  value.uintVal = g_date;
  return true;
}

static void testLogProvider(const char* message) {
  if (!message) return;
  strncpy(g_log, message, sizeof(g_log) - 1);
  g_log[sizeof(g_log) - 1] = '\0';
}

static bool testFadeHandler(uint8_t count, const Value* params, Value& result, void*) {
  g_hasFade = true;
  stub_micros_offset += g_fadeAdvanceUs;
  for (uint8_t i = 0; i < 3; i++) {
    g_fadeArgs[i] = i < count ? (int32_t)params[i].uintVal : 0;
  }
  result.type = VAL_INT;
  result.intVal = 7;
  return true;
}

static void setupVm(BytecodeVM& vm) {
  vm.setCapabilities(kCaps);
  vm.setPortProvider(testPortProvider);
  vm.setDataProvider(testDataProvider, nullptr);
  vm.setLogProvider(testLogProvider);
  vm.registerFunction(1, testFadeHandler);
}

struct ResolveEntry {
  const char* name;
  uint8_t id;
  const fixtures::Vector* vec;
};

static const ResolveEntry* g_resolveEntries = nullptr;
static uint8_t g_resolveCount = 0;

static bool testScriptResolver(void*, const char* name, uint8_t& id,
                               const uint8_t*& data, uint16_t& size,
                               VmError& error) {
  for (uint8_t i = 0; i < g_resolveCount; i++) {
    if (strcmp(name, g_resolveEntries[i].name) == 0) {
      id = g_resolveEntries[i].id;
      data = g_resolveEntries[i].vec->data;
      size = g_resolveEntries[i].vec->size;
      error = VmError::NONE;
      return true;
    }
  }
  error = VmError::NO_SCRIPT;
  return false;
}

static void setResolveEntries(const ResolveEntry* entries, uint8_t count) {
  g_resolveEntries = entries;
  g_resolveCount = count;
}

static const fixtures::Vector* findFixture(const char* name) {
  for (uint16_t i = 0; i < fixtures::kAllCount; i++) {
    if (strcmp(fixtures::kAll[i].name, name) == 0) return &fixtures::kAll[i];
  }
  return nullptr;
}

static bool runFixture(BytecodeVM& vm, const char* name, uint8_t id, uint8_t updates = 6) {
  const fixtures::Vector* fixture = findFixture(name);
  if (!fixture) {
    expect(false, "fixture not found");
    return false;
  }
  if (!vm.loadScript(id, fixture->data, fixture->size)) {
    expect(false, "fixture did not load");
    return false;
  }
  if (vm.runScript(id) < 0) {
    expect(false, "fixture did not run");
    return false;
  }
  for (uint8_t i = 0; i < updates && vm.isBusy(); i++) {
    vm.update(stub_millis);
  }
  return true;
}

static void testVmSimple() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "simple", 1), "simple runs");
  expect(vm.getUintVar(0) == 5, "simple $u0");
  expect(vm.getUintVar(1) == 8, "simple $u1");
}

static void testVmIfElse() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "if_else", 1), "if_else runs");
  expect(g_ports[2] == 255, "if_else port 2");
}

static void testVmWhile() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "while_loop", 1), "while runs");
  expect(vm.getUintVar(0) == 5, "while $u0");
}

static void testVmTernary() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "ternary", 1), "ternary runs");
  expect(vm.getUintVar(0) == 20, "ternary $u0");
}

static void testVmArray() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "array", 1), "array runs");
  expect(vm.getUintVar(0) == 2, "array $u0");
  expect(vm.getArrayLen(0) == 3, "array length");
}

static void testVmData() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "data", 1), "data runs");
  expect(g_date == 1700000000u, "data date written");
}

static void testVmExternal() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "external", 1), "external runs");
  expect(vm.getUintVar(0) == 7, "external result");
  expect(g_hasFade, "fade called");
  expect(g_fadeArgs[0] == 2, "fade arg 0");
  expect(g_fadeArgs[1] == 255, "fade arg 1");
  expect(g_fadeArgs[2] == 1000, "fade arg 2");
}

// A 65 600 us external call must exhaust both the per-context and the update
// budget: 65 600 truncated to uint16_t is 64, which wrongly fits a 300 us
// budget. The deferred instruction and the next context run on the next
// update() — including when micros() wraps during the call.
static void checkBudgetLongCall(uint32_t startOffsetUs) {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  stub_micros_offset = startOffsetUs;

  const fixtures::Vector* external = findFixture("external");
  const fixtures::Vector* simple = findFixture("simple");
  expect(external && simple, "budget fixtures found");
  if (!external || !simple) return;
  expect(vm.loadScript(1, external->data, external->size), "external loads");
  expect(vm.loadScript(2, simple->data, simple->size), "simple loads");
  vm.runScript(1);
  vm.runScript(2);

  g_fadeAdvanceUs = 65600;
  vm.update(stub_millis);
  expect(g_hasFade, "fade ran in first update");
  expect(vm.getUintVar(1, 0) == 0, "instruction after fade deferred");
  expect(vm.getUintVar(2, 0) == 0, "second context deferred");

  vm.update(stub_millis);
  expect(vm.getUintVar(1, 0) == 7, "first context finishes on next update");
  expect(vm.getUintVar(2, 0) == 5, "second context finishes on next update");
}

static void testVmBudgetLongCall() {
  checkBudgetLongCall(0);
  checkBudgetLongCall(0xFFFFFF00UL);  // micros() wraps during the long call
  stub_micros_offset = 0;
}

// Compiled offline from: log('S', len('Test'), chr(66));
static const uint8_t kScratchPreempt[] = {
    0x56, 0x42, 0x43, 0x33, 0x03, 0x00, 0x18, 0x00, 0x0d, 0x00, 0x02, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x46, 0x7b, 0x97, 0xdf,
    0x04, 0x01, 0x00, 0x53, 0x04, 0x04, 0x00, 0x54, 0x65, 0x73, 0x74, 0x08,
    0x00, 0x00, 0x08, 0x01, 0x00, 0x4b, 0x04, 0x42, 0x4c, 0x46, 0x03, 0x43};

// One instruction per update preempts the context between CHR and LOG. The
// temporary string returned by chr(66) lives in scratch and must survive until
// log() formats its arguments; formatting the number 4 also uses scratch.
static void testVmScratchPreempt() {
  BytecodeVM vm;
  setupVm(vm);
  Capabilities preemptCaps = kCaps;
  preemptCaps.instrPerTick = 1;
  preemptCaps.usPerTick = 1;
  vm.setCapabilities(preemptCaps);

  expect(vm.loadScript(1, kScratchPreempt, (uint16_t)sizeof(kScratchPreempt)),
         "scratch_preempt loads");
  for (uint8_t run = 0; run < 20; run++) {
    resetVmState();
    if (vm.runScript(1) < 0) {
      expect(false, "scratch_preempt runs");
      break;
    }
    for (uint16_t i = 0; i < 32 && vm.isBusy(); i++) vm.update(stub_millis);
    const bool logged = strcmp(g_log, "LOG[1]: S 4 B") == 0;
    if (!logged || vm.isBusy() || vm.lastError() != VmError::NONE) {
      expect(!vm.isBusy(), "scratch_preempt completes");
      expect(vm.lastError() == VmError::NONE, "scratch_preempt has no error");
      expect(logged, "chr result survives preemption until log");
      break;
    }
  }
}

static void testVmLog() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "log", 1), "log runs");
  expect(strstr(g_log, "hello") != nullptr, "log string");
  expect(strstr(g_log, "42") != nullptr, "log number");
}

static void testVmStrings() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "strings", 1), "strings runs");
  expect(vm.getUintVar(0) == 2, "string length");
  expect(vm.getUintVar(1) == 97, "string ord");
  expect(strcmp(vm.getStringVar(0), "ab") == 0, "string concat");
  expect(strcmp(vm.getStringVar(1), "A") == 0, "string chr");
}

static void testVmArrayOps() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "array_ops", 1), "array_ops runs");
  expect(vm.getUintVar(0) == 9, "array set/get");
  expect(vm.getUintVar(1) == 3, "array len");
  expect(vm.getArrayLen(0) == 3, "array length");
}

static void testVmFloat() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "float_math", 1), "float_math runs");
  expect(vm.getFloatVar(0) == 1.5f, "float f0");
  expect(vm.getFloatVar(1) == 3.0f, "float f1");
  expect(vm.getUintVar(0) == 1, "float compare");
}

static void testVmInt() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "int_math", 1), "int_math runs");
  expect(vm.getIntVar(0) == -5, "int i0");
  expect(vm.getUintVar(0) == 2, "int add");
}

static void testVmBreakContinue() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "break_continue", 1, 12), "break_continue runs");
  expect(vm.getUintVar(0) == 5, "break/continue value");
}

static void testVmCallee() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* call = findFixture("call");
  const fixtures::Vector* callee = findFixture("callee");
  expect(call != nullptr && callee != nullptr, "callee fixtures");
  if (!call || !callee) return;
  const ResolveEntry entries[] = {{"callee", 2, callee}};
  setResolveEntries(entries, 1);
  vm.setScriptResolver(testScriptResolver);
  expect(vm.loadScript(1, call->data, call->size), "caller loads");
  expect(vm.loadScript(2, callee->data, callee->size), "callee loads");
  vm.runScript(1);
  for (uint8_t i = 0; i < 6; i++) vm.update(stub_millis);
  expect(vm.getUintVar(0) == 30, "call params");
}

static void testVmPortRead() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "port_read", 1), "port_read runs");
  expect(g_ports[2] == 255, "port written");
  expect(vm.getUintVar(0) == 255, "port read");
}

static void testVmPortWide() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "port_wide", 1), "port_wide runs");
  expect(g_ports[17] == 255, "port 17 written");
  expect(vm.getUintVar(0) == 255, "port 17 read");
}

static void testVmTwoEvents() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* fixture = findFixture("two_events");
  expect(fixture != nullptr, "two_events fixture");
  if (!fixture) return;
  expect(vm.loadScript(1, fixture->data, fixture->size), "two_events loads");
  vm.emitEvent("btn", 2, 4, 1);
  vm.emitEvent("btn_c", 3, 5, 1, 7);
  for (uint8_t i = 0; i < 8; i++) vm.update(stub_millis);
  expect(g_ports[13] == 4, "btn handler keeps its args");
  expect(g_ports[14] == 7, "btn_c handler keeps its args");
}

static void testVmDataRead() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(runFixture(vm, "data_read", 1), "data_read runs");
  expect(g_date == 1800000000u, "data written");
  expect(vm.getUintVar(0) == 1800000000u, "data read");
}

static void testVmHandlerReturn() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* fixture = findFixture("handler_return");
  expect(fixture != nullptr, "handler_return fixture");
  if (!fixture) return;
  expect(vm.loadScript(1, fixture->data, fixture->size), "handler_return loads");
  vm.runScript(1);
  vm.update(stub_millis);
  int32_t params[2] = {1, 1};
  expect(vm.emitEvent(1, 2, params), "handler_return event");
  vm.update(stub_millis);
  expect(g_ports[2] == 1, "return stops handler");
}

static void testVmHandler() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* fixture = findFixture("handler");
  expect(fixture != nullptr, "handler fixture");
  if (!fixture) return;
  expect(vm.loadScript(1, fixture->data, fixture->size), "handler loads");
  vm.runScript(1);
  vm.update(stub_millis);
  int32_t params[2] = {2, 3};
  expect(vm.emitEvent(1, 2, params), "handler event");
  vm.update(stub_millis);
  expect(vm.getUintVar(0) == 5, "handler sum");
}

static void testVmCall() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* call = findFixture("call_missing");
  expect(call != nullptr, "call_missing fixture");
  if (!call) return;
  setResolveEntries(nullptr, 0);
  vm.setScriptResolver(testScriptResolver);
  expect(vm.loadScript(1, call->data, call->size), "call_missing loads");
  vm.runScript(1);
  for (uint8_t i = 0; i < 4; i++) vm.update(stub_millis);
  expect(vm.lastError() == VmError::NO_SCRIPT, "missing script error");
}

static void testVmRecursion() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* recursion = findFixture("recursion");
  expect(recursion != nullptr, "recursion fixture");
  if (!recursion) return;
  const ResolveEntry entries[] = {{"recursion", 1, recursion}};
  setResolveEntries(entries, 1);
  vm.setScriptResolver(testScriptResolver);
  expect(vm.loadScript(1, recursion->data, recursion->size), "recursion loads");
  vm.runScript(1);
  for (uint8_t i = 0; i < 6; i++) vm.update(stub_millis);
  expect(vm.lastError() == VmError::RECURSION, "recursion error");
}

static void testVmCallDepth() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* d1 = findFixture("depth1");
  const fixtures::Vector* d2 = findFixture("depth2");
  const fixtures::Vector* d3 = findFixture("depth3");
  const fixtures::Vector* d4 = findFixture("depth4");
  const fixtures::Vector* d5 = findFixture("depth5");
  expect(d1 != nullptr && d2 != nullptr && d3 != nullptr && d4 != nullptr &&
             d5 != nullptr,
         "depth fixtures");
  if (!d1 || !d2 || !d3 || !d4 || !d5) return;
  const ResolveEntry entries[] = {
      {"depth1", 1, d1}, {"depth2", 2, d2}, {"depth3", 3, d3},
      {"depth4", 4, d4}, {"depth5", 5, d5},
  };
  setResolveEntries(entries, 5);
  vm.setScriptResolver(testScriptResolver);
  expect(vm.loadScript(1, d1->data, d1->size), "depth1 loads");
  expect(vm.loadScript(2, d2->data, d2->size), "depth2 loads");
  expect(vm.loadScript(3, d3->data, d3->size), "depth3 loads");
  expect(vm.loadScript(4, d4->data, d4->size), "depth4 loads");
  expect(vm.loadScript(5, d5->data, d5->size), "depth5 loads");
  vm.runScript(1);
  for (uint8_t i = 0; i < 30; i++) vm.update(stub_millis);
  expect(vm.lastError() == VmError::DEPTH, "call depth error");
}

static void testVmWait() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* fixture = findFixture("wait");
  expect(fixture != nullptr, "wait fixture");
  if (!fixture) return;
  expect(vm.loadScript(1, fixture->data, fixture->size), "wait loads");
  vm.runScript(1);
  vm.update(stub_millis);
  expect(vm.getUintVar(0) == 0, "wait blocks");
  stub_millis = 101;
  vm.update(stub_millis);
  expect(vm.getUintVar(0) == 1, "wait resumes");
}

static void testVmLocalVars() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* a = findFixture("local_vars_a");
  const fixtures::Vector* b = findFixture("local_vars_b");
  expect(a != nullptr && b != nullptr, "local variable fixtures");
  if (!a || !b) return;
  expect(vm.loadScript(1, a->data, a->size), "local_a loads");
  expect(vm.loadScript(2, b->data, b->size), "local_b loads");
  vm.runScript(1);
  vm.runScript(2);
  for (uint8_t i = 0; i < 6 && vm.isBusy(); i++) vm.update(stub_millis);

  expect(vm.getUintVar(1, 0) == 1, "local_a $u0");
  expect(vm.getUintVar(2, 0) == 100, "local_b $u0");
  expect(vm.getIntVar(1, 0) == -1, "local_a $i0");
  expect(vm.getIntVar(2, 0) == -100, "local_b $i0");
  expect(vm.getFloatVar(1, 0) == 1.5f, "local_a $f0");
  expect(vm.getFloatVar(2, 0) == 9.5f, "local_b $f0");
  expect(strcmp(vm.getStringVar(1, 0), "A") == 0, "local_a $s0");
  expect(strcmp(vm.getStringVar(2, 0), "B") == 0, "local_b $s0");
  expect(vm.getArrayLen(1, 0) == 3, "local_a $a0 len");
  expect(vm.getArrayLen(2, 0) == 1, "local_b $a0 len");
}

static void testVmDivZero() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* fixture = findFixture("div_zero");
  expect(fixture != nullptr, "div_zero fixture");
  if (!fixture) return;
  expect(vm.loadScript(1, fixture->data, fixture->size), "div_zero loads");
  vm.runScript(1);
  vm.update(stub_millis);
  expect(vm.lastError() == VmError::RUNTIME, "div zero runtime error");
}

static void testVmBadContainer() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  uint8_t copy[fixtures::kAll[0].size];
  memcpy(copy, fixtures::kAll[0].data, fixtures::kAll[0].size);
  copy[fixtures::kAll[0].size - 2] ^= 0xff;
  expect(!vm.loadScript(1, copy, fixtures::kAll[0].size), "bad container rejected");
  expect(vm.lastError() == VmError::PARSE, "bad container error");
}

static void testVmUnknownEvent() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(!vm.emitEvent((uint8_t)99, 0, nullptr), "unknown event rejected");
}

static void testVmMissingCallee() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* call = findFixture("call");
  expect(call != nullptr, "call fixture");
  if (!call) return;
  expect(vm.loadScript(1, call->data, call->size), "call loads");
  vm.runScript(1);
  for (uint8_t i = 0; i < 4; i++) vm.update(stub_millis);
  expect(vm.lastError() == VmError::NO_SCRIPT, "missing callee error");
}

static void testVmEventObserver() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();

  struct Observed {
    int calls;
    char name[16];
    uint8_t count;
    int32_t params[4];
  } observed = {};

  vm.setEventObserver([&observed](const char* name, uint8_t count,
                                  const int32_t* params) {
    observed.calls++;
    memset(observed.name, 0, sizeof(observed.name));
    if (name) strncpy(observed.name, name, sizeof(observed.name) - 1);
    observed.count = count;
    memset(observed.params, 0, sizeof(observed.params));
    for (uint8_t i = 0; i < count && i < 4; i++) {
      observed.params[i] = params[i];
    }
  });

  // No script handler: observer still sees the named emission.
  expect(!vm.emitEvent("btn", 2, 4, 1),
         "emit without handler returns no started handler");
  expect(observed.calls == 1 && strcmp(observed.name, "btn") == 0 &&
             observed.count == 2 && observed.params[0] == 4 &&
             observed.params[1] == 1,
         "observer publishes event without local handler");

  expect(!vm.emitEvent("nope", 0), "unknown event name rejected");
  expect(observed.calls == 1, "unknown event name not observed");

  // Local handler still runs alongside the observer.
  const fixtures::Vector* fixture = findFixture("two_events");
  expect(fixture != nullptr, "two_events fixture for observer");
  if ((!fixture) || !vm.loadScript(1, fixture->data, fixture->size)) {
    return;
  }
  vm.runScript(1);
  for (uint8_t i = 0; i < 8; i++) vm.update(stub_millis);
  observed.calls = 0;
  expect(vm.emitEvent("btn", 2, 4, 1), "event with local handler starts");
  for (uint8_t i = 0; i < 8; i++) vm.update(stub_millis);
  expect(observed.calls == 1 && strcmp(observed.name, "btn") == 0 &&
             observed.params[0] == 4,
         "observer runs together with local handler");
  expect(g_ports[13] == 4, "local handler still runs with observer");
}

static void testVmObserverPublisherExclusion() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  stub_millis = 1000;

  RemoteEventPublisher publisher;
  expect(publisher.subscribe(0x11111111, "btn", 3, REMOTE_EVENT_FILTER_ANY,
                             30, 1000),
         "publisher subscribes btn");
  expect(publisher.subscribe(0x11111111, "udp", 3, REMOTE_EVENT_FILTER_ANY,
                             30, 1000),
         "publisher subscribes udp");
  expect(publisher.subscribe(0x11111111, "remote", 6,
                             REMOTE_EVENT_FILTER_ANY, 30, 1000),
         "publisher subscribes remote");

  int delivered = 0;
  char deliveredName[16] = {};
  vm.setEventObserver([&](const char* name, uint8_t count,
                          const int32_t* params) {
    if (!name) return;
    publisher.publish(
        name, strlen(name), count, params, stub_millis,
        [&](uint32_t, const char* eventName, uint8_t nameLen, uint8_t,
            const int32_t*) {
          delivered++;
          memset(deliveredName, 0, sizeof(deliveredName));
          memcpy(deliveredName, eventName,
                 nameLen <= sizeof(deliveredName) - 1
                     ? nameLen
                     : sizeof(deliveredName) - 1);
        });
  });

  vm.emitEvent("udp", 3, 1, 2, 3);
  vm.emitEvent("remote", 0);
  expect(delivered == 0, "udp and remote are not published");

  vm.emitEvent("btn", 2, 4, 1);
  expect(delivered == 1 && strcmp(deliveredName, "btn") == 0,
         "normal event publishes through observer");
}

static void testVerifierRemoteEvents() {
  const uint8_t ret[] = {(uint8_t)Opcode::RETURN};
  const uint32_t peer = 0x11223344u;
  VerifyError error = VerifyError::NONE;

  expect(verifySingleHandler(30, "port_c", ret, 1, kCaps, nullptr, peer),
         "valid remote event name verifies");
  expect(verifySingleHandler(30, "a1-b", ret, 1, kCaps, nullptr, peer),
         "remote name with digits and dash verifies");
  expect(verifySingleHandler(30, "abcdefghijklmnop", ret, 1, kCaps, nullptr, peer),
         "16-byte remote name verifies");
  expect(verifySingleHandler(30, "port_c", ret, 1, kCaps, nullptr, 1),
         "minimum remote peer id verifies");
  expect(verifySingleHandler(30, "port_c", ret, 1, kCaps, nullptr, 0xFFFFFFFEu),
         "maximum remote peer id verifies");

  expect(!verifySingleHandler(30, "port_c", ret, 1, kCaps, &error, 0) &&
             error == VerifyError::EVENT,
         "remote handler peer 0 rejected");
  expect(!verifySingleHandler(30, "port_c", ret, 1, kCaps, &error, 0xFFFFFFFFu) &&
             error == VerifyError::EVENT,
         "remote handler broadcast peer rejected");

  expect(!verifySingleHandler(30, "", ret, 1, kCaps, &error, peer) &&
             error == VerifyError::EVENT,
         "empty remote name rejected");
  expect(!verifySingleHandler(30, "Port", ret, 1, kCaps, nullptr, peer),
         "uppercase remote name rejected");
  expect(!verifySingleHandler(30, "1btn", ret, 1, kCaps, nullptr, peer),
         "leading digit remote name rejected");
  expect(!verifySingleHandler(30, "btn.c", ret, 1, kCaps, nullptr, peer),
         "disallowed char in remote name rejected");
  expect(!verifySingleHandler(30, "abcdefghijklmnopq", ret, 1, kCaps, nullptr, peer),
         "oversized remote name rejected");

  Capabilities noRemote = kCaps;
  noRemote.eventCount = 5;
  expect(!verifySingleHandler(30, "btn", ret, 1, noRemote, &error, peer) &&
             error == VerifyError::EVENT,
         "missing remote capability rejected");

  // Local events keep the previous checks and require peerId == 0.
  expect(verifySingleHandler(1, "Btn", ret, 1, kCaps),
         "local handler name checks unchanged");
  expect(!verifySingleHandler(1, "btn", ret, 1, kCaps, &error, peer) &&
             error == VerifyError::EVENT,
         "local handler with remote peer rejected");
  expect(!verifySingleHandler(99, "btn", ret, 1, kCaps, &error) &&
             error == VerifyError::EVENT,
         "unknown local event still rejected");
}

static void testUnsupportedVersionRejected() {
  const uint8_t versions[] = {1, 2, 4};
  for (uint8_t version : versions) {
    uint8_t copy[fixtures::kAll[0].size];
    memcpy(copy, fixtures::kAll[0].data, fixtures::kAll[0].size);
    copy[4] = version;
    ContainerView view;
    ParseError error;
    expect(!parseContainer(copy, fixtures::kAll[0].size, view, error),
           "non-VBC3 container rejected");
    expect(error == ParseError::VERSION,
           "non-VBC3 container reports unsupported version");
  }
}

static void testVmRemoteEvents() {
  const uint32_t kPeerA = 0x11223344u;
  const uint32_t kPeerB = 0x55667788u;
  const uint8_t localBtnCode[] = {
      (uint8_t)Opcode::LOAD_VAR, 0x60,
      (uint8_t)Opcode::STORE_VAR, 0x09,
      (uint8_t)Opcode::RETURN,
  };
  const uint8_t remoteBtnACode[] = {
      (uint8_t)Opcode::LOAD_VAR, 0x60,
      (uint8_t)Opcode::STORE_VAR, 0x04,
      (uint8_t)Opcode::LOAD_VAR, 0x61,
      (uint8_t)Opcode::STORE_VAR, 0x05,
      (uint8_t)Opcode::RETURN,
  };
  const uint8_t remoteBtnBCode[] = {
      (uint8_t)Opcode::LOAD_VAR, 0x60,
      (uint8_t)Opcode::STORE_VAR, 0x06,
      (uint8_t)Opcode::LOAD_VAR, 0x61,
      (uint8_t)Opcode::STORE_VAR, 0x07,
      (uint8_t)Opcode::RETURN,
  };
  const uint8_t remotePortCode[] = {
      (uint8_t)Opcode::LOAD_VAR, 0x60,
      (uint8_t)Opcode::STORE_VAR, 0x00,
      (uint8_t)Opcode::LOAD_VAR, 0x61,
      (uint8_t)Opcode::STORE_VAR, 0x01,
      (uint8_t)Opcode::LOAD_VAR, 0x62,
      (uint8_t)Opcode::STORE_VAR, 0x02,
      (uint8_t)Opcode::LOAD_VAR, 0x63,
      (uint8_t)Opcode::STORE_VAR, 0x03,
      (uint8_t)Opcode::RETURN,
  };
  HandlerBuildSpec handlers[] = {
      {1, "btn", localBtnCode, (uint8_t)sizeof(localBtnCode), 0},
      {30, "btn", remoteBtnACode, (uint8_t)sizeof(remoteBtnACode), kPeerA},
      {30, "btn", remoteBtnBCode, (uint8_t)sizeof(remoteBtnBCode), kPeerB},
      {30, "port_c", remotePortCode, (uint8_t)sizeof(remotePortCode), kPeerB},
  };
  uint8_t container[256];
  const uint16_t size = buildHandlerContainer(
      container, sizeof(container), handlers,
      (uint8_t)(sizeof(handlers) / sizeof(handlers[0])));
  expect(size > 0, "remote event test container builds");

  ContainerView view;
  ParseError parseError;
  expect(size > 0 && parseContainer(container, size, view, parseError),
         "remote event test container parses");
  VerifyResult verify;
  expect(verifyContainer(view, kCaps, verify),
         "remote event test container verifies");

  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  expect(vm.loadScript(1, container, size), "remote event script loads");
  vm.runScript(1);
  vm.update(stub_millis);

  int32_t portParams[4] = {5, 7, 9, 11};
  expect(!vm.emitRemoteEvent(kPeerA, "port_c", 4, portParams),
         "wrong remote peer starts nothing");
  expect(!vm.emitRemoteEvent(0, "port_c", 4, portParams),
         "zero remote peer starts nothing");
  expect(!vm.emitRemoteEvent(0xFFFFFFFFu, "port_c", 4, portParams),
         "broadcast remote peer starts nothing");
  expect(vm.emitRemoteEvent(kPeerB, "port_c", 4, portParams),
         "matching remote event starts handler");
  // Mutating the caller buffer before update proves params are copied into
  // the handler context, not referenced.
  portParams[0] = 0;
  portParams[1] = 0;
  portParams[2] = 0;
  portParams[3] = 0;
  vm.update(stub_millis);
  expect(vm.getUintVar(1, 0) == 5 && vm.getUintVar(1, 1) == 7 &&
             vm.getUintVar(1, 2) == 9 && vm.getUintVar(1, 3) == 11,
         "remote args delivered without peer from copied storage");
  expect(vm.getUintVar(1, 4) == 0 && vm.getUintVar(1, 5) == 0 &&
             vm.getUintVar(1, 6) == 0 && vm.getUintVar(1, 7) == 0,
         "non-matching remote handlers did not run");

  int32_t otherParams[1] = {11};
  expect(!vm.emitRemoteEvent(kPeerB, "missing", 1, otherParams),
         "non-matching remote name starts nothing");

  expect(vm.emitEvent("btn", 1, 42), "local btn starts local handler");
  vm.update(stub_millis);
  expect(vm.getUintVar(1, 9) == 42, "local btn handler ran");
  expect(vm.getUintVar(1, 4) == 0 && vm.getUintVar(1, 5) == 0 &&
             vm.getUintVar(1, 6) == 0 && vm.getUintVar(1, 7) == 0,
         "local event did not trigger remote handler with same name");

  int32_t btnAParams[2] = {88, 99};
  expect(vm.emitRemoteEvent(kPeerA, "btn", 2, btnAParams),
         "remote btn starts handler for peer A");
  vm.update(stub_millis);
  expect(vm.getUintVar(1, 4) == 88 && vm.getUintVar(1, 5) == 99,
         "remote handler receives event args without peer");
  expect(vm.getUintVar(1, 6) == 0 && vm.getUintVar(1, 7) == 0,
         "same-name handler for peer B did not run");
  expect(vm.getUintVar(1, 9) == 42,
         "remote event did not trigger local handler with same name");

  int32_t btnBParams[2] = {123, 456};
  expect(vm.emitRemoteEvent(kPeerB, "btn", 2, btnBParams),
         "remote btn starts handler for peer B");
  vm.update(stub_millis);
  expect(vm.getUintVar(1, 6) == 123 && vm.getUintVar(1, 7) == 456,
         "second handler on same name dispatches by peer");
  expect(vm.getUintVar(1, 4) == 88 && vm.getUintVar(1, 5) == 99,
         "peer A handler untouched by peer B event");

  int32_t blockedParams[2] = {1, 2};
  expect(!vm.emitEvent((uint8_t)30, 2, blockedParams),
         "local emitEvent skips remote handlers");
  vm.update(stub_millis);
  expect(vm.getUintVar(1, 4) == 88 && vm.getUintVar(1, 5) == 99 &&
             vm.getUintVar(1, 6) == 123 && vm.getUintVar(1, 7) == 456,
         "local emitEvent left remote handlers untouched");
  expect(vm.hasEventHandler(30), "remote handler discovered by event id");
}

static uint32_t g_subscribedPeer;
static int g_subscribeCalls;

static bool testSubscribeHandler(uint8_t count, const Value* params, Value& result,
                                 void*) {
  if (count < 2) return false;
  g_subscribeCalls++;
  g_subscribedPeer = params[0].type == VAL_UINT ? params[0].uintVal
                                                : (uint32_t)params[0].intVal;
  result.type = VAL_INT;
  result.intVal = 1;
  return true;
}

static int g_getDataCalls;
static int g_getDataType;
static uint32_t g_getDataResult;

static bool testGetDataHandler(uint8_t count, const Value* params, Value& result,
                               void*) {
  g_getDataCalls++;
  if (count > 0) {
    g_getDataType = params[0].type == VAL_UINT
                        ? (int)params[0].uintVal
                        : (int)params[0].intVal;
  }
  result.type = VAL_UINT;
  result.uintVal = g_getDataResult;
  return true;
}

static void testVmRemoteFixture() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  g_subscribedPeer = 0;
  g_subscribeCalls = 0;
  vm.registerFunction(3, testSubscribeHandler);

  const fixtures::Vector* fixture = findFixture("remote_subscribe");
  expect(fixture != nullptr, "remote_subscribe fixture");
  if (!fixture) return;
  expect(vm.loadScript(1, fixture->data, fixture->size), "remote_subscribe loads");
  vm.runScript(1);
  for (uint8_t i = 0; i < 4; i++) vm.update(stub_millis);
  expect(g_subscribeCalls == 1 && g_subscribedPeer == 12345678u,
         "hidden subscribe call runs with peer id");
  expect(!vm.hasActiveRemoteEventHandler(12345678u, "remote_evt"),
         "no active remote handler before event");

  int32_t args[4] = {77, 1, 2, 3};
  expect(vm.emitRemoteEvent(12345678u, "remote_evt", 4, args),
         "compiled remote handler matches peer and name");
  expect(vm.hasActiveRemoteEventHandler(12345678u, "remote_evt"),
         "active remote handler matches peer and name");
  expect(!vm.hasActiveRemoteEventHandler(87654321u, "remote_evt"),
         "active remote handler ignores other peers");
  expect(!vm.hasActiveRemoteEventHandler(12345678u, "other"),
         "active remote handler ignores other names");
  expect(!vm.hasActiveRemoteEventHandler(0, "remote_evt") &&
             !vm.hasActiveRemoteEventHandler(0xFFFFFFFFu, "remote_evt") &&
             !vm.hasActiveRemoteEventHandler(12345678u, nullptr),
         "active remote handler rejects invalid peer or name");
  vm.update(stub_millis);
  expect(vm.getUintVar(1, 0) == 77, "compiled remote handler stores first arg");
  expect(!vm.hasActiveRemoteEventHandler(12345678u, "remote_evt"),
         "remote handler is no longer active after completion");
  expect(!vm.emitRemoteEvent(87654321u, "remote_evt", 4, args),
         "compiled remote handler ignores other peers");
}

static void testVmTypedRemoteFixture() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  g_getDataCalls = 0;
  g_getDataType = -1;
  g_getDataResult = 1234;
  vm.registerFunction(8, testGetDataHandler);

  const fixtures::Vector* fixture = findFixture("typed_remote");
  expect(fixture != nullptr, "typed_remote fixture");
  if (!fixture) return;
  expect(vm.loadScript(1, fixture->data, fixture->size), "typed_remote loads");
  vm.runScript(1);
  for (uint8_t i = 0; i < 2; i++) vm.update(stub_millis);

  const int32_t typedParams[2] = {2, 4};
  expect(vm.emitRemoteEvent(12345678u, "temp", 2, typedParams),
         "typed remote handler matches peer and name");
  expect(vm.hasActiveRemoteEventHandler(12345678u, "temp"),
         "typed remote handler is active");
  vm.update(stub_millis);
  expect(g_getDataCalls == 1 && g_getDataType == 2,
         "getData receives the event type inside typed handler");
  expect(vm.getUintVar(1, 0) == 4 && vm.getUintVar(1, 1) == 1234,
         "typed remote handler receives size and stores getData result");
  expect(!vm.emitRemoteEvent(87654321u, "temp", 2, typedParams),
         "typed remote handler ignores other peers");
}

static void testVmStopAll() {
  BytecodeVM vm;
  setupVm(vm);
  resetVmState();
  const fixtures::Vector* fixture = findFixture("wait");
  expect(fixture != nullptr, "wait fixture");
  if (!fixture) return;
  expect(vm.loadScript(1, fixture->data, fixture->size), "wait loads");
  vm.runScript(1);
  vm.update(stub_millis);
  expect(vm.activeContexts() == 1, "one active context");
  vm.stopAll();
  expect(vm.activeContexts() == 0, "stopAll clears contexts");
}

int main() {
  testFixturesParseAndVerify();
  testBadMagic();
  testBadCrc();
  testBadJump();
  testFuzzParse();

  testVmSimple();
  testVmIfElse();
  testVmWhile();
  testVmTernary();
  testVmArray();
  testVmData();
  testVmExternal();
  testVmLog();
  testVmScratchPreempt();
  testVmStrings();
  testVmArrayOps();
  testVmFloat();
  testVmInt();
  testVmBreakContinue();
  testVmCallee();
  testVmPortRead();
  testVmPortWide();
  testVmTwoEvents();
  testVmDataRead();
  testVmHandlerReturn();
  testVmHandler();
  testVmCall();
  testVmRecursion();
  testVmCallDepth();
  testVmWait();
  testVmLocalVars();
  testVmDivZero();
  testVmBadContainer();
  testVmUnknownEvent();
  testVmMissingCallee();
  testVmEventObserver();
  testVmObserverPublisherExclusion();
  testUnsupportedVersionRejected();
  testVerifierRemoteEvents();
  testVmRemoteEvents();
  testVmRemoteFixture();
  testVmTypedRemoteFixture();
  testVmStopAll();
  testVmBudgetLongCall();

  if (failures == 0) {
    printf("All bytecode tests passed\n");
    return 0;
  }
  printf("%d bytecode test(s) failed\n", failures);
  return 1;
}
