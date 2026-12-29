#include "./RestartService.h"

#include <Arduino.h>

#include "../config/ConfigStore.h"

namespace {

const uint32_t kFlushRetryMs = 50;

bool pending = false;
uint32_t restartAt = 0;
uint32_t flushDeadline = 0;
uint32_t nextFlushAt = 0;
TRestartSyncHook syncHook = nullptr;

}  // namespace

void requestRestart(uint32_t delayMs, uint32_t flushGraceMs) {
  if (pending) return;
  const uint32_t now = millis();
  restartAt = now + delayMs;
  flushDeadline = restartAt + flushGraceMs;
  nextFlushAt = restartAt;
  pending = true;
}

void loopRestart(uint32_t now) {
  if (!pending) return;
  if ((int32_t)(now - restartAt) < 0) return;

  if (configStore.dirty()) {
    const bool graceExpired = (int32_t)(now - flushDeadline) >= 0;
    if (!graceExpired && (int32_t)(now - nextFlushAt) < 0) return;

    const TConfigStatus status = configStore.flush();
    if (status != TConfigStatus::Ok && !graceExpired) {
      nextFlushAt = now + kFlushRetryMs;
      return;
    }
  }

  if (syncHook) syncHook();
  pending = false;
  ESP.restart();
}

bool isRestartPending() {
  return pending;
}

void setRestartSyncHook(TRestartSyncHook hook) {
  syncHook = hook;
}
