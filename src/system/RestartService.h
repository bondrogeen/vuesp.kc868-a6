#ifndef RESTART_SERVICE_H
#define RESTART_SERVICE_H

#include <stdint.h>

// Delay before restarting after a request gives the HTTP/Serial/WebSocket reply
// time to leave the device. Retries of a deferred or failed ConfigStore flush
// are bound by the grace window; after it expires the device restarts anyway.
static const uint32_t kRestartDefaultDelayMs = 1000;
static const uint32_t kRestartFlushGraceMs = 3000;

typedef void (*TRestartSyncHook)();

// Schedules one restart. Repeated requests while a restart is already pending
// keep the earlier deadline.
void requestRestart(uint32_t delayMs, uint32_t flushGraceMs = kRestartFlushGraceMs);

// Must be called from the main loop, independently of optional modules.
void loopRestart(uint32_t now);

bool isRestartPending();

// Last-chance hook for module-specific sync before ESP.restart() (for example
// USB MSC LittleFS). Set by the owning module during setup.
void setRestartSyncHook(TRestartSyncHook hook);

#endif
