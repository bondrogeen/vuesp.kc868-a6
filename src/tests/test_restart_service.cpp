#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "../config/ConfigStore.h"
#include "../system/RestartService.h"

#include <LittleFS.h>

#include "arduino_stub.h"

// Host-side tests for RestartService: the requested delay is non-blocking,
// ConfigStore.flush() is retried until the grace deadline, and the sync hook
// runs before ESP.restart() even when the flush never succeeds.

std::map<std::string, std::vector<uint8_t>> stubFsFiles;
std::set<std::string> stubFsDirs;
unsigned stubFsFailOpen = 0;
unsigned stubFsFailReads = 0;
unsigned stubFsFailRename = 0;
unsigned stubFsFailRemove = 0;
unsigned stubFsRenameCalls = 0;
StubLittleFS LittleFS;

static int failures = 0;
static uint32_t hookCalls = 0;
static bool hookSawCleanStore = false;

static void expect(bool condition, const char* message) {
  if (!condition) {
    printf("FAIL: %s\n", message);
    failures++;
  }
}

static void expectU32(uint32_t actual, uint32_t wanted, const char* message) {
  if (actual != wanted) {
    printf("FAIL: %s (got %lu, want %lu)\n", message, (unsigned long)actual,
           (unsigned long)wanted);
    failures++;
  }
}

static void recordHook() {
  hookCalls++;
  hookSawCleanStore = !configStore.dirty();
}

// The firmware main loop passes the same millis() value to the service and to
// ConfigStore; keep the stub clock in sync the same way.
static void loopAt(uint32_t now) {
  stub_millis = now;
  loopRestart(now);
}

static void resetFs() {
  stubFsFiles.clear();
  stubFsDirs.clear();
  stubFsFailOpen = 0;
  stubFsFailReads = 0;
  stubFsFailRename = 0;
  stubFsFailRemove = 0;
  stubFsRenameCalls = 0;
  hookCalls = 0;
  hookSawCleanStore = false;
  stub_esp_restart_count = 0;
}

static const char* kPath = "/conf.bin";

static void testDelayIsHonored() {
  resetFs();
  stub_millis = 40000;
  configStore.begin(kPath);
  setRestartSyncHook(recordHook);

  requestRestart(1000, 3000);
  expect(isRestartPending(), "restart scheduled");

  // A second request while pending must not push the deadline out.
  stub_millis = 40500;
  requestRestart(5000, 3000);

  loopAt(40999);
  expectU32(stub_esp_restart_count, 0, "no restart before delay");
  expect(isRestartPending(), "still pending before delay");
  expectU32(hookCalls, 0, "hook not called before delay");

  loopAt(41000);
  expectU32(stub_esp_restart_count, 1, "restart after delay");
  expect(!isRestartPending(), "pending cleared");
  expectU32(hookCalls, 1, "hook called once before restart");
  setRestartSyncHook(nullptr);
}

static void testFlushBeforeRestart() {
  resetFs();
  stub_millis = 50000;
  configStore.begin(kPath);
  uint8_t usbMode = 1;
  expect(configStore.write("usb", &usbMode, sizeof(usbMode), 1) == TConfigStatus::Ok,
         "usb mode queued");
  expect(configStore.dirty(), "store dirty before restart");

  setRestartSyncHook(recordHook);
  requestRestart(250, 3000);
  loopAt(50249);
  expectU32(stub_esp_restart_count, 0, "no restart before delay");

  loopAt(50250);
  expectU32(stub_esp_restart_count, 1, "restart after flush");
  expect(!configStore.dirty(), "store flushed before restart");
  expectU32(hookCalls, 1, "hook called after successful flush");
  expect(hookSawCleanStore, "hook saw a clean store");
  setRestartSyncHook(nullptr);
}

static void testFlushRetriesUntilGraceExpires() {
  resetFs();
  stub_millis = 30000;
  configStore.begin(kPath);
  uint8_t usbMode = 1;
  expect(configStore.write("usb", &usbMode, sizeof(usbMode), 1) == TConfigStatus::Ok,
         "usb mode queued");
  stubFsFailOpen = 1000;

  setRestartSyncHook(recordHook);
  requestRestart(100, 3000);

  loopAt(30100);  // first flush fails (IoError), retry scheduled
  expectU32(stub_esp_restart_count, 0, "no restart on failed flush");
  expect(isRestartPending(), "pending after failed flush");
  expect(configStore.dirty(), "store still dirty");

  loopAt(30150);  // flush still inside min interval
  expectU32(stub_esp_restart_count, 0, "no restart while retrying");

  loopAt(33099);  // retry right before the deadline still fails
  expectU32(stub_esp_restart_count, 0, "no restart before deadline");
  expect(isRestartPending(), "still pending before deadline");

  // Deadline reached: restart even though the retry interval is still active.
  loopAt(33100);
  expectU32(stub_esp_restart_count, 1, "restart after grace deadline");
  expect(!isRestartPending(), "pending cleared after timeout");
  expectU32(hookCalls, 1, "hook called on timeout restart");
  expect(!hookSawCleanStore, "hook ran with unflushed store");
  setRestartSyncHook(nullptr);
}

static void testDeferredFlushRetriesThenSucceeds() {
  resetFs();
  stub_millis = 20000;
  configStore.begin(kPath);
  uint8_t usbMode = 1;
  expect(configStore.write("usb", &usbMode, sizeof(usbMode), 1) == TConfigStatus::Ok,
         "usb mode queued");
  stubFsFailOpen = 1;

  setRestartSyncHook(recordHook);
  requestRestart(100, 3000);
  loopAt(20100);
  expectU32(stub_esp_restart_count, 0, "first attempt failed");

  for (uint32_t now = 20150; now < 21100; now += 50) {
    loopAt(now);
  }
  expectU32(stub_esp_restart_count, 0, "no restart while flush is deferred");

  loopAt(21100);
  expectU32(stub_esp_restart_count, 1, "restart once flush succeeds");
  expect(!configStore.dirty(), "deferred flush persisted");
  expectU32(hookCalls, 1, "hook called after retried flush");
  expect(hookSawCleanStore, "hook saw a clean store");
  setRestartSyncHook(nullptr);
}

int main() {
  testDelayIsHonored();
  testFlushBeforeRestart();
  testFlushRetriesUntilGraceExpires();
  testDeferredFlushRetriesThenSucceeds();

  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("OK\n");
  return 0;
}
