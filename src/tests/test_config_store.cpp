#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "../config/ConfigStore.h"

#include <LittleFS.h>

#include "arduino_stub.h"

// Host-side tests for ConfigStore against the stub LittleFS. They pin the
// failure semantics of write() and flush(): a rejected write must not change
// the queue, the arena or the on-disk contents of other records, and a failing
// reopen of a previously valid file must abort the flush before any rename.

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

static void expectStatus(TConfigStatus actual, TConfigStatus wanted,
                         const char* message) {
  if (actual != wanted) {
    printf("FAIL: %s (got %d, want %d)\n", message, (int)actual, (int)wanted);
    failures++;
  }
}

static const char* kPath = "/conf.bin";

static void resetFs() {
  stubFsFiles.clear();
  stubFsDirs.clear();
  stubFsFailOpen = 0;
  stubFsFailReads = 0;
  stubFsFailRename = 0;
  stubFsFailRemove = 0;
  stubFsRenameCalls = 0;
}

static void fill(uint8_t* dst, size_t size, uint8_t seed) {
  for (size_t i = 0; i < size; i++) dst[i] = (uint8_t)(seed + i);
}

static void allowFlush() { stub_millis += CONFIG_STORE_MIN_FLUSH_INTERVAL_MS + 1; }

static TConfigStatus flushAfter(ConfigStore& store) {
  allowFlush();
  return store.flush();
}

// ---------------------------------------------------------------- write path

static void testFailedWriteKeepsStoredRecord() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);

  uint8_t a[10], b[20];
  fill(a, sizeof(a), 0x10);
  fill(b, sizeof(b), 0x40);
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(store.write("b", b, sizeof(b), 7), TConfigStatus::Ok, "b queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "seed flush ok");

  uint8_t aNew[10], tooBig[CONFIG_STORE_ARENA_SIZE];
  fill(aNew, sizeof(aNew), 0x70);
  memset(tooBig, 0xAA, sizeof(tooBig));
  expectStatus(store.write("a", aNew, sizeof(aNew), 2), TConfigStatus::Ok,
               "a update queued");
  expectStatus(store.write("b", tooBig, sizeof(tooBig), 8),
               TConfigStatus::NoSpace, "oversized b rejected");
  expect(store.dirty(), "flush still pending");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush ok");

  ConfigStore reopened;
  reopened.begin(kPath);
  uint8_t out[CONFIG_STORE_ARENA_SIZE];
  size_t actual = 0;
  expectStatus(reopened.read("a", out, sizeof(out), 2, &actual),
               TConfigStatus::Ok, "a updated");
  expect(actual == sizeof(aNew) && memcmp(out, aNew, sizeof(aNew)) == 0,
         "a holds new bytes");
  expectStatus(reopened.read("b", out, sizeof(out), 7, &actual),
               TConfigStatus::Ok, "b still readable at old version");
  expect(actual == sizeof(b) && memcmp(out, b, sizeof(b)) == 0,
         "b bytes unchanged");
}

static void testFailedWriteDoesNotCreateRecord() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);

  uint8_t a[10], tooBig[CONFIG_STORE_ARENA_SIZE];
  fill(a, sizeof(a), 0x10);
  memset(tooBig, 0xAA, sizeof(tooBig));
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(store.write("b", tooBig, sizeof(tooBig), 1),
               TConfigStatus::NoSpace, "oversized b rejected");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush ok");

  ConfigStore reopened;
  reopened.begin(kPath);
  uint8_t out[16];
  expectStatus(reopened.read("b", out, sizeof(out), 1),
               TConfigStatus::NotFound, "b absent after failed write");
}

static void testFailedWriteKeepsDirtyClear() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);

  uint8_t tooBig[CONFIG_STORE_ARENA_SIZE + 1];
  memset(tooBig, 0xAA, sizeof(tooBig));
  expectStatus(store.write("big", tooBig, sizeof(tooBig), 1),
               TConfigStatus::NoSpace, "oversized write rejected");
  expect(!store.dirty(), "failed write left store clean");

  uint8_t a[10];
  fill(a, sizeof(a), 0x10);
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok,
               "later write still works");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush ok");

  ConfigStore reopened;
  reopened.begin(kPath);
  uint8_t out[16];
  size_t actual = 0;
  expectStatus(reopened.read("a", out, sizeof(out), 1, &actual),
               TConfigStatus::Ok, "later write persisted");
}

static void testSameSizeRewriteReusesArena() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);

  uint8_t a[20], b[CONFIG_STORE_ARENA_SIZE - 20];
  fill(a, sizeof(a), 0x10);
  fill(b, sizeof(b), 0x40);
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(store.write("b", b, sizeof(b), 1), TConfigStatus::Ok,
               "b fills the arena");

  // The arena is full, but rewriting a at the same size must reuse its slot.
  for (uint8_t i = 0; i < 3; i++) {
    fill(a, sizeof(a), (uint8_t)(0x80 + i));
    expectStatus(store.write("a", a, sizeof(a), 2), TConfigStatus::Ok,
                 "same-size rewrite fits");
  }
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush ok");

  ConfigStore reopened;
  reopened.begin(kPath);
  uint8_t out[CONFIG_STORE_ARENA_SIZE];
  size_t actual = 0;
  expectStatus(reopened.read("a", out, sizeof(out), 2, &actual),
               TConfigStatus::Ok, "a persisted");
  expect(actual == sizeof(a) && memcmp(out, a, sizeof(a)) == 0,
         "a holds the last rewrite");
}

static void testTailGrowthAndShrink() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);

  uint8_t a[40];
  fill(a, 20, 0x10);
  expectStatus(store.write("a", a, 20, 1), TConfigStatus::Ok, "a queued");
  fill(a, 40, 0x30);
  expectStatus(store.write("a", a, 40, 1), TConfigStatus::Ok,
               "tail record grows");
  fill(a, 10, 0x50);
  expectStatus(store.write("a", a, 10, 1), TConfigStatus::Ok,
               "tail record shrinks");

  // The freed tail space must be usable by the next key.
  uint8_t c[CONFIG_STORE_ARENA_SIZE - 10];
  memset(c, 0x7E, sizeof(c));
  expectStatus(store.write("c", c, sizeof(c), 1), TConfigStatus::Ok,
               "freed tail space reusable");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush ok");

  ConfigStore reopened;
  reopened.begin(kPath);
  uint8_t out[CONFIG_STORE_ARENA_SIZE];
  size_t actual = 0;
  expectStatus(reopened.read("a", out, sizeof(out), 1, &actual),
               TConfigStatus::Ok, "a readable");
  expect(actual == 10 && memcmp(out, a, 10) == 0, "a holds shrunken value");
}

static void testFailedTailGrowthPreservesRecord() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);

  uint8_t head[20], b[CONFIG_STORE_ARENA_SIZE - 20];
  fill(head, sizeof(head), 0x10);
  fill(b, sizeof(b), 0x40);
  expectStatus(store.write("head", head, sizeof(head), 1), TConfigStatus::Ok,
               "head queued");
  expectStatus(store.write("b", b, sizeof(b), 9), TConfigStatus::Ok,
               "b is the tail record");

  uint8_t bigger[CONFIG_STORE_ARENA_SIZE];
  memset(bigger, 0xAA, sizeof(bigger));
  expectStatus(store.write("b", bigger, sizeof(bigger), 10),
               TConfigStatus::NoSpace, "oversized tail growth rejected");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush ok");

  ConfigStore reopened;
  reopened.begin(kPath);
  uint8_t out[CONFIG_STORE_ARENA_SIZE];
  size_t actual = 0;
  expectStatus(reopened.read("b", out, sizeof(out), 9, &actual),
               TConfigStatus::Ok, "b keeps old version");
  expect(actual == sizeof(b) && memcmp(out, b, sizeof(b)) == 0,
         "b keeps old bytes");
}

static void testEmptyKeySurvivesTailShrink() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);

  uint8_t a[40];
  fill(a, sizeof(a), 0x10);
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(store.write("b", nullptr, 0, 3), TConfigStatus::Ok,
               "empty b queued");
  fill(a, 10, 0x50);
  expectStatus(store.write("a", a, 10, 1), TConfigStatus::Ok,
               "a shrinks the arena tail");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush ok");

  ConfigStore reopened;
  reopened.begin(kPath);
  uint8_t out[16];
  size_t actual = 0;
  expectStatus(reopened.read("a", out, sizeof(out), 1, &actual),
               TConfigStatus::Ok, "a persisted");
  expect(actual == 10 && memcmp(out, a, 10) == 0, "a holds shrunken value");
  expectStatus(reopened.read("b", out, sizeof(out), 3, &actual),
               TConfigStatus::Ok, "empty b persisted");
  expect(actual == 0, "b is empty");
}

// ---------------------------------------------------------------- flush path

static void testReopenFailureAbortsFlush() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);

  uint8_t a[10], b[10];
  fill(a, sizeof(a), 0x10);
  fill(b, sizeof(b), 0x40);
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(store.write("b", b, sizeof(b), 1), TConfigStatus::Ok, "b queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "seed flush ok");

  const std::vector<uint8_t> before = stubFsFiles[kPath];
  stubFsRenameCalls = 0;  // discount the seed flush's own rename

  // A transient open failure of the previously valid file must abort before
  // the temporary file is created or renamed.
  fill(a, sizeof(a), 0x70);
  expectStatus(store.write("a", a, sizeof(a), 2), TConfigStatus::Ok,
               "update queued");
  stubFsFailOpen = 1;
  expectStatus(flushAfter(store), TConfigStatus::IoError, "open failure");
  expect(stubFsRenameCalls == 0, "no rename on open failure");
  expect(stubFsFiles[kPath] == before, "file bytes unchanged after open failure");
  expect(store.dirty(), "queue kept after open failure");

  // A short read of the header must abort the same way.
  stubFsFailReads = 1;
  expectStatus(flushAfter(store), TConfigStatus::IoError, "header read failure");
  expect(stubFsRenameCalls == 0, "no rename on read failure");
  expect(stubFsFiles[kPath] == before, "file bytes unchanged after read failure");
  expect(store.dirty(), "queue kept after read failure");

  // Once reads recover, the retry must keep both old and new keys.
  expectStatus(flushAfter(store), TConfigStatus::Ok, "retry flush ok");
  ConfigStore reopened;
  reopened.begin(kPath);
  uint8_t out[16];
  size_t actual = 0;
  expectStatus(reopened.read("a", out, sizeof(out), 2, &actual),
               TConfigStatus::Ok, "updated a persisted");
  expect(actual == sizeof(a) && memcmp(out, a, sizeof(a)) == 0,
         "a holds new bytes");
  expectStatus(reopened.read("b", out, sizeof(out), 1, &actual),
               TConfigStatus::Ok, "old b preserved");
  expect(actual == sizeof(b) && memcmp(out, b, sizeof(b)) == 0,
         "b bytes preserved");
}

// -------------------------------------------------------------- begin states

static void testBeginEmptyState() {
  resetFs();
  ConfigStore store;
  expect(store.begin(kPath), "empty begin ok");
  expect(store.state() == TConfigStoreState::Empty, "state is empty");
  uint8_t out[8];
  expectStatus(store.read("a", out, sizeof(out), 1), TConfigStatus::NotFound,
               "read on empty store");
  expect(!store.exists("a"), "exists on empty store");
}

static void testBeginReadyState() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);
  uint8_t a[4] = {1, 2, 3, 4};
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush ok");
  expect(store.state() == TConfigStoreState::Ready, "state ready after flush");

  ConfigStore reopened;
  expect(reopened.begin(kPath), "ready begin ok");
  expect(reopened.state() == TConfigStoreState::Ready, "state ready after reopen");
}

static void testBeginCorruptState() {
  resetFs();
  stubFsFiles[kPath] = std::vector<uint8_t>(32, 0);
  ConfigStore store;
  expect(store.begin(kPath), "corrupt begin handled");
#if CONFIG_STORE_KEEP_BAD
  expect(store.state() == TConfigStoreState::Empty, "corrupt file moved away");
#else
  expect(store.state() == TConfigStoreState::Corrupt, "state is corrupt");
#endif

  uint8_t out[8];
#if !CONFIG_STORE_KEEP_BAD
  expectStatus(store.read("a", out, sizeof(out), 1), TConfigStatus::Corrupt,
               "read on corrupt store");
#endif
  expect(!store.exists("a"), "exists on corrupt store");

  uint8_t a[4] = {5, 6, 7, 8};
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok,
               "write over corrupt file");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush over corrupt file");
  expect(store.state() == TConfigStoreState::Ready, "state ready after rewrite");

  ConfigStore reopened;
  reopened.begin(kPath);
  size_t actual = 0;
  expectStatus(reopened.read("a", out, sizeof(out), 1, &actual), TConfigStatus::Ok,
               "new record readable");
  expect(actual == sizeof(a) && memcmp(out, a, sizeof(a)) == 0,
         "new record holds written bytes");
}

static void testBeginOpenFailureIsIoError() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);
  uint8_t saved[4] = {1, 2, 3, 4};
  expectStatus(store.write("saved", saved, sizeof(saved), 1), TConfigStatus::Ok,
               "saved queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "seed flush ok");
  const std::vector<uint8_t> before = stubFsFiles[kPath];

  stubFsFailOpen = 1;
  expect(!store.begin(kPath), "begin reports open failure");
  expect(store.state() == TConfigStoreState::IoError, "state is io error");
  expect(stubFsFiles[kPath] == before, "file unchanged on open failure");

  uint8_t out[8];
  stubFsFailOpen = 1;
  expectStatus(store.read("saved", out, sizeof(out), 1), TConfigStatus::IoError,
               "read reports io error while still failing");
  expect(store.state() == TConfigStoreState::IoError, "state stays io error after read");
  expect(!store.exists("saved"), "exists is false on io error");

  uint8_t next[4] = {9, 9, 9, 9};
  expectStatus(store.write("next", next, sizeof(next), 1), TConfigStatus::Ok,
               "pending write accepted");
  stubFsRenameCalls = 0;
  stubFsFailOpen = 1;
  expectStatus(flushAfter(store), TConfigStatus::IoError,
               "flush reports io error while still failing");
  expect(stubFsRenameCalls == 0, "no rename on io error flush");
  expect(stubFsFiles[kPath] == before, "file untouched on io error flush");
  expect(store.dirty(), "pending changes kept on io error flush");

  // Once I/O recovers, read() re-reads the existing file before any flush.
  expectStatus(store.read("saved", out, sizeof(out), 1), TConfigStatus::Ok,
               "read recovers after io error");
  expect(store.state() == TConfigStoreState::Ready, "state ready after recovery");
  expectStatus(store.read("next", out, sizeof(out), 1), TConfigStatus::NotFound,
               "pending write not persisted yet");

  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush recovers after io error");
  expect(store.state() == TConfigStoreState::Ready, "state ready after recovered flush");

  ConfigStore reopened;
  expect(reopened.begin(kPath), "reopen after recovery");
  expect(reopened.state() == TConfigStoreState::Ready, "reopened state ready");
  expectStatus(reopened.read("saved", out, sizeof(out), 1), TConfigStatus::Ok,
               "saved record still present");
  expectStatus(reopened.read("next", out, sizeof(out), 1), TConfigStatus::Ok,
               "pending write persisted after recovery");
}

static void testBeginReadFailureIsIoError() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);
  uint8_t a[4] = {1, 2, 3, 4};
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "seed flush ok");
  const std::vector<uint8_t> before = stubFsFiles[kPath];

  stubFsFailReads = 1;
  ConfigStore reopened;
  expect(!reopened.begin(kPath), "begin reports read failure");
  expect(reopened.state() == TConfigStoreState::IoError, "state is io error");
  expect(stubFsFiles[kPath] == before, "file unchanged on read failure");

  uint8_t out[8];
  stubFsFailReads = 1;
  expectStatus(reopened.read("a", out, sizeof(out), 1), TConfigStatus::IoError,
               "read still reports io error while failing");
  expect(reopened.state() == TConfigStoreState::IoError, "state stays io error");
  expectStatus(reopened.read("a", out, sizeof(out), 1), TConfigStatus::Ok,
               "read recovers after io error");
  expect(reopened.state() == TConfigStoreState::Ready, "state ready after read recovery");
}

static void testIoErrorReadBecomesEmptyWhenFileMissing() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);
  uint8_t a[4] = {1, 2, 3, 4};
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "seed flush ok");

  stubFsFailOpen = 1;
  expect(!store.begin(kPath), "begin reports open failure");
  expect(store.state() == TConfigStoreState::IoError, "state is io error");

  stubFsFiles.erase(kPath);
  uint8_t out[8];
  expectStatus(store.read("a", out, sizeof(out), 1), TConfigStatus::NotFound,
               "missing file reads as not found");
  expect(store.state() == TConfigStoreState::Empty, "state empty after missing file");
}

static void testIoErrorFlushCreatesFileWhenMissing() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);
  uint8_t a[4] = {1, 2, 3, 4};
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "seed flush ok");

  stubFsFailOpen = 1;
  expect(!store.begin(kPath), "begin reports open failure");
  expect(store.state() == TConfigStoreState::IoError, "state is io error");

  uint8_t next[4] = {5, 6, 7, 8};
  expectStatus(store.write("next", next, sizeof(next), 1), TConfigStatus::Ok,
               "next queued");
  stubFsFiles.erase(kPath);
  expectStatus(flushAfter(store), TConfigStatus::Ok,
               "flush creates new file when old file is gone");
  expect(store.state() == TConfigStoreState::Ready, "state ready after new file");

  ConfigStore reopened;
  expect(reopened.begin(kPath), "reopen after new file");
  uint8_t out[8];
  size_t actual = 0;
  expectStatus(reopened.read("next", out, sizeof(out), 1, &actual), TConfigStatus::Ok,
               "new record persisted");
  expect(actual == sizeof(next) && memcmp(out, next, sizeof(next)) == 0,
         "new record holds written bytes");
  expectStatus(reopened.read("a", out, sizeof(out), 1), TConfigStatus::NotFound,
               "old record dropped with missing file");
}

static void testIoErrorRecoversToCorrupt() {
  resetFs();
  ConfigStore store;
  store.begin(kPath);
  uint8_t a[4] = {1, 2, 3, 4};
  expectStatus(store.write("a", a, sizeof(a), 1), TConfigStatus::Ok, "a queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "seed flush ok");

  stubFsFailOpen = 1;
  expect(!store.begin(kPath), "begin reports open failure");
  expect(store.state() == TConfigStoreState::IoError, "state is io error");

  stubFsFiles[kPath] = std::vector<uint8_t>(32, 0);
  uint8_t out[8];
  expectStatus(store.read("a", out, sizeof(out), 1), TConfigStatus::Corrupt,
               "corrupt file detected on re-read");
  expect(store.state() == TConfigStoreState::Corrupt, "state corrupt after re-read");

  uint8_t next[4] = {5, 6, 7, 8};
  expectStatus(store.write("next", next, sizeof(next), 1), TConfigStatus::Ok,
               "next queued");
  expectStatus(flushAfter(store), TConfigStatus::Ok, "flush rewrites corrupt file");
  expect(store.state() == TConfigStoreState::Ready, "state ready after rewrite");

  ConfigStore reopened;
  expect(reopened.begin(kPath), "reopen after rewrite");
  expectStatus(reopened.read("a", out, sizeof(out), 1), TConfigStatus::NotFound,
               "old record dropped with corrupt file");
  size_t actual = 0;
  expectStatus(reopened.read("next", out, sizeof(out), 1, &actual), TConfigStatus::Ok,
               "new record readable after rewrite");
  expect(actual == sizeof(next) && memcmp(out, next, sizeof(next)) == 0,
         "new record holds written bytes");
}

#if CONFIG_STORE_KEEP_BAD
static void testKeepBadRenamesCorruptFile() {
  resetFs();
  stubFsFiles[kPath] = std::vector<uint8_t>(32, 0);
  ConfigStore store;
  expect(store.begin(kPath), "corrupt begin handled");
  expect(store.state() == TConfigStoreState::Empty, "bad file moved away");
  expect(stubFsFiles.find(kPath) == stubFsFiles.end(), "original path cleared");
  expect(stubFsFiles.count("/tmp/config.bad") == 1, "bad file kept");
}
#endif

int main() {
  testFailedWriteKeepsStoredRecord();
  testFailedWriteDoesNotCreateRecord();
  testFailedWriteKeepsDirtyClear();
  testSameSizeRewriteReusesArena();
  testTailGrowthAndShrink();
  testFailedTailGrowthPreservesRecord();
  testEmptyKeySurvivesTailShrink();
  testReopenFailureAbortsFlush();
  testBeginEmptyState();
  testBeginReadyState();
  testBeginCorruptState();
  testBeginOpenFailureIsIoError();
  testBeginReadFailureIsIoError();
  testIoErrorReadBecomesEmptyWhenFileMissing();
  testIoErrorFlushCreatesFileWhenMissing();
  testIoErrorRecoversToCorrupt();
#if CONFIG_STORE_KEEP_BAD
  testKeepBadRenamesCorruptFile();
#endif

  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("OK\n");
  return 0;
}
