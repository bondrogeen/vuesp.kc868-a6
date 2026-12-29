#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include <LittleFS.h>

#include "../runner/bytecode/BytecodeFormat.h"
#include "../runner/bytecode/BytecodeService.h"
#include "../runner/bytecode/ScriptFiles.h"
#include "arduino_stub.h"
#include "fixtures/bytecode_vectors.h"
#include "fixtures/script_files.h"

using namespace vuesp::bytecode;

// Host-side tests for per-script LittleFS storage through the real
// BytecodeService and ScriptFiles. The stub FS keeps the on-disk bytes visible
// so moves, failures and reboot rescans are checked directly.

std::map<std::string, std::vector<uint8_t>> stubFsFiles;
std::set<std::string> stubFsDirs;
unsigned stubFsFailOpen = 0;
unsigned stubFsFailReads = 0;
unsigned stubFsFailRename = 0;
unsigned stubFsFailRemove = 0;
unsigned stubFsRenameCalls = 0;
StubLittleFS LittleFS;

static int failures = 0;

static void expect(bool condition, const char* message) {
  if (!condition) {
    printf("FAIL: %s\n", message);
    failures++;
  }
}

static void expectStatus(uint8_t actual, uint8_t wanted, const char* message) {
  if (actual != wanted) {
    printf("FAIL: %s (got %u, want %u)\n", message, actual, wanted);
    failures++;
  }
}

static void resetFs() {
  stubFsFiles.clear();
  stubFsDirs.clear();
  stubFsFailOpen = 0;
  stubFsFailReads = 0;
  stubFsFailRename = 0;
  stubFsFailRemove = 0;
  stubFsRenameCalls = 0;
  stub_millis = 0;
  stub_micros_offset = 0;
}

static const fixtures::Vector* fixture(const char* name) {
  for (uint16_t i = 0; i < fixtures::kAllCount; i++) {
    if (strcmp(fixtures::kAll[i].name, name) == 0) return &fixtures::kAll[i];
  }
  return nullptr;
}

static void seed(const char* path, const uint8_t* data, uint16_t size) {
  stubFsFiles[path].assign(data, data + size);
}

// VSF3 file: 12-byte header (magic, u16 code size, u16 source size, u32
// source CRC32), the raw VBC container, then the original UTF-8 source.
static std::vector<uint8_t> scriptFileRaw(const fixtures::Vector& vec,
                                          const std::vector<uint8_t>& source) {
  static const char kMagic[4] = {'V', 'S', 'F', '3'};
  std::vector<uint8_t> file;
  file.insert(file.end(), kMagic, kMagic + 4);
  file.push_back((uint8_t)(vec.size & 0xff));
  file.push_back((uint8_t)(vec.size >> 8));
  file.push_back((uint8_t)(source.size() & 0xff));
  file.push_back((uint8_t)(source.size() >> 8));
  const uint32_t crc =
      crc32(source.data(), (uint16_t)source.size());
  for (int i = 0; i < 4; i++) file.push_back((uint8_t)(crc >> (8 * i)));
  file.insert(file.end(), vec.data, vec.data + vec.size);
  file.insert(file.end(), source.begin(), source.end());
  return file;
}

static std::vector<uint8_t> scriptFile(const fixtures::Vector& vec,
                                       const std::string& source) {
  return scriptFileRaw(vec, std::vector<uint8_t>(source.begin(), source.end()));
}

static void seedFixture(const char* path, const char* name,
                        const std::string& source = "// saved by host test\n") {
  const fixtures::Vector* vec = fixture(name);
  const std::vector<uint8_t> file = scriptFile(*vec, source);
  seed(path, file.data(), (uint16_t)file.size());
}

static void seedUpload(const char* name) {
  seedFixture("/tmp/upload.bc", name);
}

static void pump(BytecodeService& service, uint8_t updates = 8) {
  for (uint8_t i = 0; i < updates; i++) service.loop(stub_millis);
}

// ------------------------------------------------------------------ boot

static void testBootRunsFromFs() {
  resetFs();
  seedFixture("/scripts/boot.bc", "simple");

  BytecodeService service;
  service.begin();
  expect(service.savedCount() == 1, "boot script is discovered");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 5, "boot autorun executed");
  // The script may already have finished: it stays LOADED even when the
  // context completed within the pump window.
  expect((service.scriptState("boot") & SCRIPT_STATE_LOADED) != 0,
         "boot script is loaded");
  expect((service.scriptState("boot") & SCRIPT_STATE_BOOT) != 0,
         "boot flag reported");
}

static void testMissingBootStaysAbsent() {
  resetFs();
  BytecodeService service;
  service.begin();
  expect(service.savedCount() == 0, "empty fs gives no scripts");
  pump(service);
  expect(!LittleFS.exists("/scripts/boot.bc"), "no default boot written");

  BytecodeService second;
  second.begin();
  expect(second.savedCount() == 0, "still empty after restart");
  expect(!LittleFS.exists("/scripts/boot.bc"), "boot absent after restart");
}

// ------------------------------------------------------------------ save/run

static void testSaveRunReopen() {
  resetFs();
  BytecodeService service;
  service.begin();

  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "save ok");
  expect(LittleFS.exists("/scripts/demo.bc"), "demo file exists");
  expect(!LittleFS.exists("/tmp/upload.bc"), "upload moved, not copied");
  const std::vector<uint8_t> stored = stubFsFiles["/scripts/demo.bc"];
  const fixtures::Vector* simple = fixture("simple");
  const std::vector<uint8_t> wanted =
      scriptFile(*simple, "// saved by host test\n");
  expect(stored == wanted, "stored file equals uploaded VSF3 bytes");

  expect(service.runScript("demo"), "demo runs");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 5, "demo executed");

  BytecodeService reopened;
  reopened.begin();
  expect(reopened.savedCount() == 1, "script survives reopen");
  expect(reopened.runScript("demo"), "demo runs after reopen");
  pump(reopened);
  expect(reopened.vm().getUintVar(1, 0) == 5, "demo runs from disk copy");
}

static void testCacheRefreshOnOverwrite() {
  resetFs();
  BytecodeService service;
  service.begin();

  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", true),
               SCRIPTRES_OK, "first save runs");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 5, "simple result");

  seedUpload("ternary");
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", true),
               SCRIPTRES_OK, "overwrite ok");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 20, "cache holds the new container");
}

// ------------------------------------------------------------------ failures

static void testCorruptUploadKeepsFiles() {
  resetFs();
  BytecodeService service;
  service.begin();
  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "seed save ok");
  const std::vector<uint8_t> before = stubFsFiles["/scripts/demo.bc"];

  // Broken VBC CRC inside a valid VSF3 file must be rejected before commit.
  seedUpload("simple");
  std::vector<uint8_t>& upload = stubFsFiles["/tmp/upload.bc"];
  const fixtures::Vector* vec = fixture("simple");
  upload[kScriptFileHeaderSize + vec->size - 1] ^= 0x5A;
  expectStatus(service.saveScriptFromFile("bad", "/tmp/upload.bc", false),
               SCRIPTRES_VERIFY, "corrupt container rejected");
  expect(!LittleFS.exists("/scripts/bad.bc"), "corrupt script not stored");
  expect(stubFsFiles["/scripts/demo.bc"] == before, "existing file untouched");
}

static void testRenameFailureKeepsFiles() {
  resetFs();
  BytecodeService service;
  service.begin();
  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "seed save ok");
  const std::vector<uint8_t> before = stubFsFiles["/scripts/demo.bc"];

  seedUpload("ternary");
  stubFsFailRename = 1;
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
               SCRIPTRES_IO, "rename failure reported");
  expect(stubFsFiles["/scripts/demo.bc"] == before, "old file untouched");
  expect(LittleFS.exists("/tmp/upload.bc"), "upload kept for retry");
  expect(service.runScript("demo"), "old script still runs");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 5, "old version runs");
}

// ------------------------------------------------------------------ slots

static void testSlotIdsStableAcrossHoles() {
  resetFs();
  BytecodeService service;
  service.begin();

  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("a", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "a saved");
  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("b", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "b saved");
  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("c", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "c saved");

  char name[kMaxScriptNameLen];
  expectStatus(service.removeScript("b"), SCRIPTRES_OK, "b removed");
  expect(!LittleFS.exists("/scripts/b.bc"), "b file gone");
  expect(service.scriptName(1, name) && strcmp(name, "a") == 0, "a keeps id 1");
  expect(service.scriptName(3, name) && strcmp(name, "c") == 0, "c keeps id 3");
  expect(!service.scriptName(2, name), "id 2 is a hole");

  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("d", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "d saved into the hole");
  expect(service.scriptName(2, name) && strcmp(name, "d") == 0,
         "d takes the freed slot id");

  const char* list = service.listJson();
  expect(list && strstr(list, "\"a\"") && strstr(list, "\"c\"") &&
             strstr(list, "\"d\"") && !strstr(list, "\"b\""),
         "list reflects sparse slots");
}

static void testLimitAndReplacementAtFull() {
  resetFs();
  for (uint8_t i = 0; i < kMaxSavedScripts; i++) {
    char path[kScriptPathSize];
    char name[kMaxScriptNameLen];
    snprintf(name, sizeof(name), "s%02u", i);
    scriptPath(name, path);
    seedFixture(path, "simple");
  }

  BytecodeService service;
  service.begin();
  expect(service.savedCount() == kMaxSavedScripts, "all slots discovered");

  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("extra", "/tmp/upload.bc", false),
               SCRIPTRES_NO_SPACE, "new script rejected at limit");
  expect(!LittleFS.exists("/scripts/extra.bc"), "no file created");

  seedUpload("ternary");
  expectStatus(service.saveScriptFromFile("s00", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "overwrite allowed at limit");
  expect(service.savedCount() == kMaxSavedScripts, "count unchanged");
}

static void testUppercaseNormalized() {
  resetFs();
  BytecodeService service;
  service.begin();

  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("DeMo", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "mixed case accepted");
  expect(LittleFS.exists("/scripts/demo.bc"), "stored under lowercase name");
  char name[kMaxScriptNameLen];
  expect(service.scriptName(1, name) && strcmp(name, "demo") == 0,
         "reported name is normalized");
}

static void testInvalidNamesRejected() {
  resetFs();
  BytecodeService service;
  service.begin();

  static const char* bad[] = {"", "bad name", "a/b", ".bc", "9lives",
                              "aaaaaaaaaaaaaaaa", "demo.bc", "UPPER.CASE"};
  for (uint8_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
    seedUpload("simple");
    expectStatus(service.saveScriptFromFile(bad[i], "/tmp/upload.bc", false),
                 SCRIPTRES_INVALID, "invalid name rejected");
    expect(LittleFS.exists("/tmp/upload.bc"), "upload left for inspection");
  }
  expect(service.savedCount() == 0, "nothing stored");
}


// ESP8266 LittleFS auto-removes an emptied parent dir; commit must recreate it.
static void testLastScriptDeleteRecreatesDir() {
  resetFs();
  BytecodeService service;
  service.begin();

  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("boot", "/tmp/upload.bc", true),
               SCRIPTRES_OK, "boot saved");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 5, "boot ran");

  stubFsFailRemove = 1;
  expectStatus(service.removeScript("boot"), SCRIPTRES_IO,
               "failed remove returns IO");
  expect(service.savedCount() == 1, "name retained after failed remove");
  expect(LittleFS.exists("/scripts/boot.bc"), "file retained after failed remove");

  expectStatus(service.removeScript("boot"), SCRIPTRES_OK, "remove ok");
  expect(service.savedCount() == 0, "empty after remove");
  stubFsDirs.erase("/scripts");  // mimic ESP8266 auto-removing empty parent

  seedUpload("ternary");
  expectStatus(service.saveScriptFromFile("t", "/tmp/upload.bc", true),
               SCRIPTRES_OK, "save after dir vanished");
  expect(stubFsDirs.count("/scripts") != 0, "scripts dir recreated");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 20, "new script ran after recreate");

  BytecodeService reopened;
  reopened.begin();
  expect(!LittleFS.exists("/scripts/boot.bc"), "no boot file on disk");
  expect(reopened.savedCount() == 1, "only new script persists");
}


// Cross-language pin: the VSF3 header for the "simple" fixture and source
// "123456789" (CRC32 0xcbf43926) must match the TS codec byte for byte.
static void testScriptFileLayoutPinned() {
  const fixtures::Vector* vec = fixture("simple");
  const std::vector<uint8_t> file = scriptFile(*vec, "123456789");
  const uint8_t header[] = {'V', 'S', 'F', '3',
                            (uint8_t)(vec->size & 0xff),
                            (uint8_t)(vec->size >> 8),
                            0x09, 0x00, 0x26, 0x39, 0xf4, 0xcb};
  expect(file.size() == 12 + vec->size + 9, "file size is header+code+source");
  expect(memcmp(file.data(), header, sizeof(header)) == 0, "header pinned");
  expect(memcmp(file.data() + 12, vec->data, vec->size) == 0,
         "VBC container follows header");
  expect(memcmp(file.data() + 12 + vec->size, "123456789", 9) == 0,
         "source follows container");
}

static void testHeaderRejections() {
  resetFs();
  BytecodeService service;
  service.begin();
  const fixtures::Vector* vec = fixture("simple");
  const std::vector<uint8_t> good = scriptFile(*vec, "src\n");

  struct Case {
    const char* label;
    std::vector<uint8_t> bytes;
  };
  std::vector<Case> cases;

  Case badMagic = {"bad magic", good};
  badMagic.bytes[0] = 'X';
  cases.push_back(badMagic);

  Case truncated = {"short file",
                    std::vector<uint8_t>(good.begin(), good.begin() + 8)};
  cases.push_back(truncated);

  Case trailing = {"trailing byte", good};
  trailing.bytes.push_back(0);
  cases.push_back(trailing);

  Case bigSource = {"oversized source size", good};
  bigSource.bytes[6] = 0x01;
  bigSource.bytes[7] = 0x09;  // 2305 > 2048
  cases.push_back(bigSource);

  Case bigCode = {"oversized code size", good};
  bigCode.bytes[4] = 0xff;
  bigCode.bytes[5] = 0x7f;
  cases.push_back(bigCode);

  Case tinyCode = {"code below VBC header", good};
  tinyCode.bytes[4] = 0x08;
  tinyCode.bytes[5] = 0x00;
  cases.push_back(tinyCode);

  for (const Case& c : cases) {
    seed("/tmp/upload.bc", c.bytes.data(), (uint16_t)c.bytes.size());
    expectStatus(service.saveScriptFromFile("bad", "/tmp/upload.bc", false),
                 SCRIPTRES_INVALID, c.label);
    expect(LittleFS.exists("/tmp/upload.bc"), "rejected upload kept");
  }
  expect(service.savedCount() == 0, "nothing stored from bad files");
}

static void testSourceCrcRejected() {
  resetFs();
  BytecodeService service;
  service.begin();
  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "seed save ok");
  const std::vector<uint8_t> before = stubFsFiles["/scripts/demo.bc"];

  seedUpload("simple");
  std::vector<uint8_t>& upload = stubFsFiles["/tmp/upload.bc"];
  upload.back() ^= 0x5A;  // source byte, leaves container intact
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
               SCRIPTRES_CRC, "source CRC mismatch reported");
  expect(stubFsFiles["/scripts/demo.bc"] == before, "target untouched");
}

static void testEmptyAndLargeSource() {
  resetFs();
  BytecodeService service;
  service.begin();

  // Valid file with zero source bytes (CRC32 of empty input is 0).
  const fixtures::Vector* vec = fixture("simple");
  const std::vector<uint8_t> noSource = scriptFile(*vec, "");
  expect(noSource.size() == 12 + vec->size, "empty source file layout");
  expect(noSource[8] == 0 && noSource[9] == 0 && noSource[10] == 0 &&
             noSource[11] == 0,
         "empty source CRC is zero");
  seed("/tmp/upload.bc", noSource.data(), (uint16_t)noSource.size());
  expectStatus(service.saveScriptFromFile("bare", "/tmp/upload.bc", true),
               SCRIPTRES_OK, "zero-source file saved");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 5, "zero-source script ran");

  // Source larger than the VBC code slot: 2048 bytes is the maximum.
  const std::string big(2048, '#');
  const std::vector<uint8_t> bigFile = scriptFile(*vec, big);
  expect(bigFile.size() > kMaxCodeBytes, "file exceeds code-only limit");
  expect(bigFile.size() <= kMaxScriptFileBytes, "file within VSF3 limit");
  seed("/tmp/upload.bc", bigFile.data(), (uint16_t)bigFile.size());
  expectStatus(service.saveScriptFromFile("big", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "max-source file saved");

  BytecodeService reopened;
  reopened.begin();
  expect(reopened.savedCount() == 2, "both scripts survive reopen");
  expect(reopened.runScript("big"), "big-source script runs after reopen");
  pump(reopened);
  expect(reopened.vm().getUintVar(2, 0) == 5, "big-source result");
}

static void testExecutionSkipsSource() {
  resetFs();
  const fixtures::Vector* vec = fixture("simple");
  const std::string big(2048, '#');
  const std::vector<uint8_t> file = scriptFile(*vec, big);
  seed("/scripts/demo.bc", file.data(), (uint16_t)file.size());

  BytecodeService service;
  service.begin();
  stubFsReadBytes() = 0;
  expect(service.runScript("demo"), "demo runs");
  pump(service);
  expect(service.vm().getUintVar(1, 0) == 5, "demo executed");
  expect(stubFsReadBytes() == 12 + vec->size,
         "only header and VBC read, source skipped");

  BytecodeService reopened;
  reopened.begin();
  stubFsReadBytes() = 0;
  expect(reopened.runScript("demo"), "reopened run");
  pump(reopened);
  expect(stubFsReadBytes() == 12 + vec->size,
         "reopen also reads only header and VBC");
}

// ------------------------------------------------------------------ UTF-8

static void testUtf8Validation() {
  const fixtures::Vector* vec = fixture("simple");

  const std::string cyrillic =
      "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82, "
      "\xD0\xBC\xD0\xB8\xD1\x80\n";
  const std::string emoji = "// \xF0\x9F\x98\x80 ok\n";
  std::string boundary(63, 'A');
  boundary += "\xD1\x8F";  // 'я' starts at offset 63 and continues at 64
  boundary += "tail\n";
  expect(boundary.size() > 64, "boundary source spans two 64-byte blocks");
  expect((uint8_t)boundary[63] == 0xD1 && (uint8_t)boundary[64] == 0x8F,
         "multibyte char straddles the 64-byte read boundary");

  struct ValidCase {
    const char* label;
    std::string source;
  };
  std::vector<ValidCase> valid;
  valid.push_back({"valid cyrillic", cyrillic});
  valid.push_back({"valid emoji", emoji});
  valid.push_back({"valid across 64-byte boundary", boundary});
  for (size_t i = 0; i < valid.size(); i++) {
    resetFs();
    BytecodeService service;
    service.begin();
    const std::vector<uint8_t> file = scriptFile(*vec, valid[i].source);
    seed("/tmp/upload.bc", file.data(), (uint16_t)file.size());
    expectStatus(service.saveScriptFromFile("valid", "/tmp/upload.bc", false),
                 SCRIPTRES_OK, valid[i].label);
    expect(service.runScript("valid"), valid[i].label);
    pump(service);
    expect(service.vm().getUintVar(1, 0) == 5, valid[i].label);
  }

  resetFs();
  BytecodeService service;
  service.begin();
  seedUpload("simple");
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "utf8 seed save ok");
  const std::vector<uint8_t> before = stubFsFiles["/scripts/demo.bc"];

  struct InvalidCase {
    const char* label;
    std::vector<uint8_t> bytes;
  };
  std::vector<InvalidCase> invalid;
  invalid.push_back({"lone continuation 0x80", {0x80}});
  invalid.push_back({"overlong C0 AF", {0xC0, 0xAF}});
  invalid.push_back({"truncated E2 82", {0xE2, 0x82}});
  invalid.push_back({"surrogate ED A0 80", {0xED, 0xA0, 0x80}});
  invalid.push_back({"above U+10FFFF F4 90 80 80", {0xF4, 0x90, 0x80, 0x80}});
  for (size_t i = 0; i < invalid.size(); i++) {
    const std::vector<uint8_t> file = scriptFileRaw(*vec, invalid[i].bytes);
    seed("/tmp/upload.bc", file.data(), (uint16_t)file.size());
    expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
                 SCRIPTRES_INVALID, invalid[i].label);
    expect(stubFsFiles["/scripts/demo.bc"] == before,
           "invalid UTF-8 leaves existing target untouched");

    seed("/tmp/upload.bc", file.data(), (uint16_t)file.size());
    expectStatus(service.saveScriptFromFile("fresh", "/tmp/upload.bc", false),
                 SCRIPTRES_INVALID, invalid[i].label);
    expect(!LittleFS.exists("/scripts/fresh.bc"),
           "invalid UTF-8 creates no new file");
  }

  // checkSource checks CRC before UTF-8, so both broken reports CRC.
  const std::vector<uint8_t> invalidUtf8 =
      scriptFileRaw(*vec, std::vector<uint8_t>{0xFF, 0xFE, 0x80});
  std::vector<uint8_t> badCrc = invalidUtf8;
  badCrc[8] ^= 0xFF;
  seed("/tmp/upload.bc", badCrc.data(), (uint16_t)badCrc.size());
  expectStatus(service.saveScriptFromFile("demo", "/tmp/upload.bc", false),
               SCRIPTRES_CRC, "CRC checked before UTF-8 for existing target");
  expect(stubFsFiles["/scripts/demo.bc"] == before,
         "CRC priority leaves existing target untouched");
  seed("/tmp/upload.bc", badCrc.data(), (uint16_t)badCrc.size());
  expectStatus(service.saveScriptFromFile("fresh", "/tmp/upload.bc", false),
               SCRIPTRES_CRC, "CRC checked before UTF-8 for new target");
  expect(!LittleFS.exists("/scripts/fresh.bc"),
         "CRC priority creates no new file");
}

// ------------------------------------------------- broken files on disk

static void testCorruptStoredFiles() {
  const fixtures::Vector* vec = fixture("simple");
  const std::string source = "// stored source\n";
  const std::vector<uint8_t> good = scriptFile(*vec, source);

  struct Case {
    const char* label;
    std::vector<uint8_t> bytes;
  };
  std::vector<Case> headerCases;
  Case badMagic = {"bad magic", good};
  badMagic.bytes[0] = 'X';
  headerCases.push_back(badMagic);
  headerCases.push_back(
      {"short file", std::vector<uint8_t>(good.begin(), good.begin() + 8)});
  headerCases.push_back(
      {"truncated file", std::vector<uint8_t>(good.begin(), good.end() - 3)});

  Case wrongCode = {"wrong code size", good};
  wrongCode.bytes[4] = (uint8_t)((vec->size + 1) & 0xff);
  wrongCode.bytes[5] = (uint8_t)((vec->size + 1) >> 8);
  headerCases.push_back(wrongCode);

  Case wrongSource = {"wrong source size", good};
  const uint16_t sourceSize = (uint16_t)source.size();
  wrongSource.bytes[6] = (uint8_t)((sourceSize + 1) & 0xff);
  wrongSource.bytes[7] = (uint8_t)((sourceSize + 1) >> 8);
  headerCases.push_back(wrongSource);

  for (size_t i = 0; i < headerCases.size(); i++) {
    resetFs();
    seed("/scripts/bad.bc", headerCases[i].bytes.data(),
         (uint16_t)headerCases[i].bytes.size());
    seed("/scripts/Upper.bc", (const uint8_t*)"x", 1);
    seed("/scripts/note.txt", (const uint8_t*)"x", 1);

    BytecodeService service;
    service.begin();
    expect(service.savedCount() == 1, "only canonical .bc counted");
    expect(!service.runScript("bad"), headerCases[i].label);
    const uint8_t state = service.scriptState("bad");
    expect((state & (SCRIPT_STATE_LOADED | SCRIPT_STATE_ACTIVE)) == 0,
           "corrupt header file not marked loaded/active");
    expect(service.lastErrorCode() != (uint8_t)VmError::NONE,
           "corrupt header file reports error");
    expectStatus(service.removeScript("bad"), SCRIPTRES_OK,
                 "corrupt header file removable");
    expect(!LittleFS.exists("/scripts/bad.bc"),
           "corrupt header file removed");
  }

  std::vector<Case> vbcCases;
  Case badCrc = {"bad VBC CRC", good};
  badCrc.bytes[kScriptFileHeaderSize + vec->size - 1] ^= 0x5A;
  vbcCases.push_back(badCrc);
  Case badStructure = {"bad VBC magic", good};
  badStructure.bytes[kScriptFileHeaderSize] ^= 0x01;
  vbcCases.push_back(badStructure);

  for (size_t i = 0; i < vbcCases.size(); i++) {
    resetFs();
    seed("/scripts/bad.bc", vbcCases[i].bytes.data(),
         (uint16_t)vbcCases[i].bytes.size());
    BytecodeService service;
    service.begin();
    expect(service.savedCount() == 1, "valid VSF3 wrapper discovered");
    expect(!service.runScript("bad"), vbcCases[i].label);
    const uint8_t state = service.scriptState("bad");
    expect((state & (SCRIPT_STATE_LOADED | SCRIPT_STATE_ACTIVE)) == 0,
           "corrupt VBC not marked loaded/active");
    expect(service.lastErrorCode() != (uint8_t)VmError::NONE,
           "corrupt VBC reports error");
    expect(service.scriptCount() == 0, "corrupt VBC leaves no VM entry");
    expectStatus(service.removeScript("bad"), SCRIPTRES_OK,
                 "corrupt VBC file removable");
  }
}

// ------------------------------------------------ fixtures::kScriptFiles

static void testCrossLanguageScriptFiles() {
  for (uint16_t i = 0; i < fixtures::kScriptFileCount; i++) {
    const fixtures::ScriptFileVector& f = fixtures::kScriptFiles[i];
    resetFs();
    BytecodeService service;
    service.begin();
    seed("/tmp/upload.bc", f.data, f.size);
    expectStatus(service.saveScriptFromFile("ts_fixture", "/tmp/upload.bc", false),
                 SCRIPTRES_OK, f.name);
    expect(LittleFS.exists("/scripts/ts_fixture.bc"),
           "cross-language fixture stored");
    const std::vector<uint8_t> stored = stubFsFiles["/scripts/ts_fixture.bc"];
    const std::vector<uint8_t> expected(f.data, f.data + f.size);
    expect(stored == expected, "stored bytes equal fixture byte for byte");
    expect(!LittleFS.exists("/tmp/upload.bc"), "fixture upload moved");

    BytecodeService reopened;
    reopened.begin();
    expect(reopened.savedCount() == 1, "fixture survives reopen");
    expect(reopened.runScript("ts_fixture"), "fixture runs after reopen");
    pump(reopened);
    expect(reopened.vm().getUintVar(1, 0) == f.u0, "fixture $u0");
    expect(reopened.vm().getUintVar(1, 1) == f.u1, "fixture $u1");
  }
}

// ------------------------------------------- save/reload/edit cycle

static void testSaveReloadEditCycle() {
  resetFs();
  const fixtures::Vector* simple = fixture("simple");
  const fixtures::Vector* ternary = fixture("ternary");
  const std::string sourceA = "// first version\n$u0 = 5;\n";
  const std::string sourceB =
      "// \xD0\xBE\xD1\x82\xD1\x80\xD0\xB5\xD0\xB4\xD0\xB0\xD0\xBA\xD1\x82"
      "\xD0\xB8\xD1\x80\xD0\xBE\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xBE\n"
      "$u0 = $u1 > 0 ? 10 : 20;\n";

  BytecodeService service;
  service.begin();
  const std::vector<uint8_t> first = scriptFile(*simple, sourceA);
  seed("/tmp/upload.bc", first.data(), (uint16_t)first.size());
  expectStatus(service.saveScriptFromFile("edit", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "first save ok");

  BytecodeService reopened;
  reopened.begin();
  expect(reopened.savedCount() == 1, "first version survives reopen");
  expect(reopened.runScript("edit"), "first version runs");
  pump(reopened);
  expect(reopened.vm().getUintVar(1, 0) == 5, "first version result");

  const std::vector<uint8_t> edited = scriptFile(*ternary, sourceB);
  seed("/tmp/upload.bc", edited.data(), (uint16_t)edited.size());
  expectStatus(reopened.saveScriptFromFile("edit", "/tmp/upload.bc", false),
               SCRIPTRES_OK, "edited version saves over same name");

  BytecodeService finalService;
  finalService.begin();
  expect(finalService.savedCount() == 1, "edited version survives reopen");
  expect(finalService.runScript("edit"), "edited version runs");
  pump(finalService);
  expect(finalService.vm().getUintVar(1, 0) == 20, "edited version result 20");

  const std::vector<uint8_t>& stored = stubFsFiles["/scripts/edit.bc"];
  expect(stored == edited, "on-disk VSF3 equals edited file");
  expect(stored.size() == kScriptFileHeaderSize + ternary->size +
                              sourceB.size(),
         "edited source size on disk");
  expect(stored[6] == (uint8_t)(sourceB.size() & 0xff) &&
             stored[7] == (uint8_t)(sourceB.size() >> 8),
         "edited source size in header");
  const uint32_t crc =
      crc32((const uint8_t*)sourceB.data(), (uint16_t)sourceB.size());
  for (int i = 0; i < 4; i++) {
    expect(stored[8 + i] == (uint8_t)(crc >> (8 * i)),
           "edited source CRC in header");
  }
  expect(memcmp(stored.data() + kScriptFileHeaderSize + ternary->size,
                sourceB.data(), sourceB.size()) == 0,
         "edited source bytes on disk");
}

static void testUnrelatedFilesSkipped() {
  resetFs();
  seed("/scripts/evil.txt", (const uint8_t*)"x", 1);
  seed("/scripts/Upper.bc", (const uint8_t*)"x", 1);
  seed("/scripts/sub/x.bc", (const uint8_t*)"x", 1);
  seed("/scripts/ok.bc", fixture("simple")->data, fixture("simple")->size);

  BytecodeService service;
  service.begin();
  expect(service.savedCount() == 1, "only canonical .bc files counted");
  char name[kMaxScriptNameLen];
  expect(service.scriptName(1, name) && strcmp(name, "ok") == 0,
         "canonical file discovered");
}

int main() {
  testBootRunsFromFs();
  testMissingBootStaysAbsent();
  testSaveRunReopen();
  testCacheRefreshOnOverwrite();
  testCorruptUploadKeepsFiles();
  testRenameFailureKeepsFiles();
  testSlotIdsStableAcrossHoles();
  testLimitAndReplacementAtFull();
  testUppercaseNormalized();
  testInvalidNamesRejected();
  testUnrelatedFilesSkipped();
  testLastScriptDeleteRecreatesDir();
  testScriptFileLayoutPinned();
  testHeaderRejections();
  testSourceCrcRejected();
  testEmptyAndLargeSource();
  testExecutionSkipsSource();
  testUtf8Validation();
  testCorruptStoredFiles();
  testCrossLanguageScriptFiles();
  testSaveReloadEditCycle();

  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("OK\n");
  return 0;
}
