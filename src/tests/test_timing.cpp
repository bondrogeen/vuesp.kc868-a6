#include <stdio.h>
#include <string.h>

#include "../const/protocol.h"
#include "../diag/diag.h"
#include "../utils/uptime.h"
#include "arduino_stub.h"

// Definitions for the externs the host build of diag.cpp declares.
uint8_t isConnected = 0;
uint8_t wsClientCount() { return 0; }

// Host-side tests for loop-time diagnostics and the uptime helper. micros()
// is driven through stub_micros_offset so exact iteration durations, a 32-bit
// wrap and the diagnostics timeout are reproducible.

static int failures = 0;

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

static uint32_t g_clockUs = 0;

static void syncClock() {
  stub_millis = g_clockUs / 1000;
  stub_micros_offset = g_clockUs % 1000;
}

static void runIteration(uint32_t durationUs) {
  syncClock();
  diagLoopBegin();
  g_clockUs += durationUs;
  syncClock();
  diagLoopEnd();
}

static void testLongIterationsCounted() {
  g_clockUs = 0;
  stub_millis = 0;
  stub_micros_offset = 0;
  diagInit();
  diagSetDiagnostics(1);

  static const uint32_t samples[] = {59999, 60000, 60001, 250000};
  for (uint8_t i = 0; i < 4; i++) runIteration(samples[i]);

  Info info;
  memset(&info, 0, sizeof(info));
  diagFillInfo(info);
  expectU32(info.loopCount, 4, "all four iterations counted");
  expectU32(info.loopMaxUs, 250000, "longest iteration is the max");
  expectU32(info.loopLastUs, 250000, "last iteration recorded");
}

static void testMicrosRollover() {
  g_clockUs = 0xFFFFFF00UL;
  stub_millis = 0;
  stub_micros_offset = 0;
  diagInit();
  diagSetDiagnostics(1);
  syncClock();
  diagSetDiagnostics(1);

  runIteration(100000);

  Info info;
  memset(&info, 0, sizeof(info));
  diagFillInfo(info);
  expectU32(info.loopCount, 1, "iteration across micros() wrap counted");
  expectU32(info.loopMaxUs, 100000, "elapsed across wrap is exact");
}

static void testDiagnosticsTimeout() {
  g_clockUs = 0;
  stub_millis = 0;
  stub_micros_offset = 0;
  diagInit();
  diagSetDiagnostics(1);

  // Only slow iterations: the timeout check itself must still run every 64.
  for (uint8_t i = 0; i < 63; i++) runIteration(200000);
  g_clockUs += DIAG_TIMEOUT_MS * 1000UL + 1000000UL;
  runIteration(200000);

  Info info;
  memset(&info, 0, sizeof(info));
  diagFillInfo(info);
  expect(info.diagnostics == 0, "diagnostics disabled after timeout");
}

static void testElapsedSeconds() {
  uint32_t base = 0;
  expectU32(elapsedSeconds(999, base), 0, "below one second gives no step");
  expectU32(elapsedSeconds(1000, base), 1, "one second gives one step");
  expectU32(base, 1000, "base advanced by whole seconds");
  expectU32(elapsedSeconds(4500, base), 3, "3500 ms gap gives three steps");
  expectU32(base, 4000, "base keeps the remainder");
  expectU32(elapsedSeconds(4999, base), 0, "remainder below one second");
  expectU32(elapsedSeconds(5000, base), 1, "remainder retained");

  base = 0xFFFFFC18UL;  // 1000 ms before the 32-bit wrap
  expectU32(elapsedSeconds(base + 2500, base), 2, "steps across millis() wrap");
  expectU32(base, 1000, "base advanced by whole seconds across wrap");
}

int main() {
  testLongIterationsCounted();
  testMicrosRollover();
  testDiagnosticsTimeout();
  testElapsedSeconds();

  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("OK\n");
  return 0;
}
