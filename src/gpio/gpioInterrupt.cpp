#include "./gpioInternal.h"

#include "../device/device.h"
#include "../tasks/tasks.h"
#if defined(ESP32)
#include <freertos/FreeRTOS.h>
#endif

// Flush interval for one-sided edge WS updates, independent of the 100 ms
// gesture tick (REPEAT_INTERVAL).
static constexpr uint32_t GPIO_WS_FLUSH_MS = 100;

IGpioRuntime runtime[PORTS_MAX];
uint64_t gpioGestureActive = 0;

// ISR-shared state: per-pin pending bits in two guarded 32-bit words plus a
// lock-free wake flag (atomic relaxed on ESP32, volatile on ESP8266).
static volatile uint32_t gpioPending[2] = {0, 0};
#if defined(ESP32)
static portMUX_TYPE gpioInterruptMux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t gpioWake = 0;
#else
static volatile uint32_t gpioWake = 0;
#endif

// Main-loop masks: debounce windows waiting for a deadline and one-sided
// edges pending a WS flush. gpioEarliest is the earliest deadline among
// gpioWaiting bits.
static uint64_t gpioWaiting = 0;
static uint32_t gpioEarliest = 0;
static uint64_t gpioDirty = 0;
static uint32_t lastWsFlush = 0;

// Scoped critical section for ISR-shared fields: ISR mux on ESP32,
// xt_rsil/xt_wsr_ps on ESP8266, no-op elsewhere.
struct IGpioGuard {
#if defined(ESP32)
  IGpioGuard() { portENTER_CRITICAL(&gpioInterruptMux); }
  ~IGpioGuard() { portEXIT_CRITICAL(&gpioInterruptMux); }
#elif defined(ESP8266)
  uint32_t previousInterruptState;
  IGpioGuard() : previousInterruptState(xt_rsil(15)) {}
  ~IGpioGuard() { xt_wsr_ps(previousInterruptState); }
#endif
};

__attribute__((always_inline)) static inline void gpioWakeSet() {
#if defined(ESP32)
  __atomic_store_n(&gpioWake, 1, __ATOMIC_RELAXED);
#else
  gpioWake = 1;
#endif
}

static inline void gpioWakeClear() {
#if defined(ESP32)
  __atomic_store_n(&gpioWake, 0, __ATOMIC_RELAXED);
#else
  gpioWake = 0;
#endif
}

static inline bool gpioWakeRead() {
#if defined(ESP32)
  return __atomic_load_n(&gpioWake, __ATOMIC_RELAXED) != 0;
#else
  return gpioWake != 0;
#endif
}

__attribute__((always_inline)) static inline void gpioPendingSet(uint8_t i) {
  gpioPending[i >> 5] |= (uint32_t)1 << (i & 31);
}

static inline void gpioPendingClear(uint8_t i) {
  gpioPending[i >> 5] &= ~((uint32_t)1 << (i & 31));
}

static inline bool gpioPendingRead(uint8_t i) {
  return (gpioPending[i >> 5] & ((uint32_t)1 << (i & 31))) != 0;
}

void gpioInterruptReset() {
  for (size_t i = 0; i < PORTS_MAX; i++) {
    runtime[i].reset();
  }
  gpioPending[0] = 0;
  gpioPending[1] = 0;
  gpioWakeClear();
  gpioWaiting = 0;
  gpioEarliest = 0;
  gpioGestureActive = 0;
  gpioDirty = 0;
  lastWsFlush = 0;
}

// CHANGE inputs: stamp the edge time and flag the pin; the loop derives the
// debounce deadline from lastEdge.
static void ICACHE_RAM_ATTR gpioChangeIsr(void* arg) {
  IGpioRuntime* state = static_cast<IGpioRuntime*>(arg);
#if defined(ESP32)
  portENTER_CRITICAL_ISR(&gpioInterruptMux);
#endif
  state->lastEdge = millis();
  gpioPendingSet((uint8_t)(state - runtime));
  gpioWakeSet();
#if defined(ESP32)
  portEXIT_CRITICAL_ISR(&gpioInterruptMux);
#endif
}

// RISING/FALLING inputs: count edges (saturating) and flag the pin; no
// timestamp is taken and no pin is read.
static void ICACHE_RAM_ATTR gpioEdgeIsr(void* arg) {
  IGpioRuntime* state = static_cast<IGpioRuntime*>(arg);
#if defined(ESP32)
  portENTER_CRITICAL_ISR(&gpioInterruptMux);
#endif
  if (state->edges != UINT32_MAX) ++state->edges;
  gpioPendingSet((uint8_t)(state - runtime));
  gpioWakeSet();
#if defined(ESP32)
  portEXIT_CRITICAL_ISR(&gpioInterruptMux);
#endif
}

// Drops all ISR/loop masks and counters for a pin: used on reserve and
// reconfigure so stale edges, timers and dirty flags never leak.
void clearPortRuntimeState(uint8_t i) {
  IGpioGuard guard;
  runtime[i].reset();
  gpioPendingClear(i);
  gpioWaiting &= ~(UINT64_C(1) << i);
  gpioGestureActive &= ~(UINT64_C(1) << i);
  gpioDirty &= ~(UINT64_C(1) << i);
}

// Boot-only input setup: pin mode, baseline level and the typed ISR attached
// with a per-port runtime argument. Live configuration is applied by the
// save + reboot flow instead.
void setupInterruptInput(uint8_t i) {
  Port& port = ports[i];
  pinMode(port.gpio, pinModeOf(port.mode));
  port.value = digitalRead(port.gpio);
  port.valueOld = port.value;
  attachInterruptArg(
      digitalPinToInterrupt(port.gpio),
      port.interrupt == GPIO_INTERRUPT_CHANGE ? gpioChangeIsr : gpioEdgeIsr,
      &runtime[i], port.interrupt);
}

static void applyInterruptEdge(uint8_t i, uint8_t value, uint32_t now) {
  if (ports[i].isButton) {
    ports[i].isPressed = ports[i].valueOld != value;
    if (ports[i].isPressed) {
      ports[i].count++;
      ports[i].pressStart = now;
      runtime[i].releasedAt = 0;
    } else {
      runtime[i].releasedAt = now;
    }
    gpioGestureActive |= UINT64_C(1) << i;
  }
  ports[i].value = value;
#if VUESP_SCRIPT
  bytecodeService.vm().emitEvent("btn", 2, (int)ports[i].gpio, (int)ports[i].value);
#endif
  deviceGPIO(&ports[i], EVENT_NONE);
}

// CHANGE inputs: the debounce deadline is lastEdge + GPIO_DEBOUNCE_MS, so the
// pin is sampled only after it stays quiet (or immediately when debounce is
// off). While waiting, the pin sits in gpioWaiting and gpioEarliest tracks the
// soonest deadline. A pending bit set between the deadline check and the read
// defers the sample to the next pass without losing the edge.
static void processChangeInput(uint8_t i, uint32_t now) {
  Port& p = ports[i];
  uint32_t lastEdge;
  {
    IGpioGuard guard;
    lastEdge = runtime[i].lastEdge;
  }
  const uint32_t deadline = lastEdge + GPIO_DEBOUNCE_MS;
  // A6 IRQ line (GPIO13) is never debounced.
  if (p.debounce != 0 && p.gpio != GPIO_BOARD_IRQ_PIN && !gpioDeadlineReached(now, deadline)) {
    if (!gpioWaiting || (int32_t)(deadline - gpioEarliest) < 0) {
      gpioEarliest = deadline;
    }
    gpioWaiting |= UINT64_C(1) << i;
    return;
  }

  const uint8_t value = digitalRead(p.gpio);
  {
    IGpioGuard guard;
    if (gpioPendingRead(i)) return;
  }
  if (value == p.value) return;
  applyInterruptEdge(i, value, now);
  sendPortState(i);
}

// RISING/FALLING inputs: one queued edge is delivered per pass (the backlog
// stays pending and rearms the wake flag). The event reports the edge
// direction on a local copy so p.value is not latched; the actual level is
// pushed by the 100 ms dirty flush instead of per-edge WS frames.
static void processEdgeInput(uint8_t i) {
  Port local = ports[i];
  local.value = ports[i].interrupt == GPIO_INTERRUPT_RISING ? 1 : 0;
#if VUESP_SCRIPT
  bytecodeService.vm().emitEvent("btn", 2, (int)local.gpio, (int)local.value);
#endif
  deviceGPIO(&local, EVENT_NONE);
  gpioDirty |= UINT64_C(1) << i;
}

// One WS frame per dirty one-sided port per GPIO_WS_FLUSH_MS interval,
// carrying the latest actual pin level.
void flushDirtyPorts(uint32_t now) {
  if (!gpioDirty || now - lastWsFlush < GPIO_WS_FLUSH_MS) return;
  lastWsFlush = now;
  uint64_t dirty = gpioDirty;
  gpioDirty = 0;
  while (dirty) {
    const uint8_t i = (uint8_t)__builtin_ctzll(dirty);
    dirty &= dirty - 1;
    ports[i].value = digitalRead(ports[i].gpio);
    sendPortState(i);
  }
}

// One guarded snapshot per pass: pending bits are taken and cleared, one
// counted edge is consumed per flagged one-sided pin and any backlog is
// rearmed. No callbacks or pin reads happen inside the guard. Waiting
// debounce windows are folded in and only flagged pins are visited.
void processInterrupts(uint32_t now) {
  if (!gpioWakeRead() && !(gpioWaiting && gpioDeadlineReached(now, gpioEarliest))) {
    return;
  }

  uint64_t pendingMask;
  {
    IGpioGuard guard;
    pendingMask = ((uint64_t)gpioPending[1] << 32) | gpioPending[0];
    gpioPending[0] = 0;
    gpioPending[1] = 0;
    gpioWakeClear();
    uint64_t bits = pendingMask;
    while (bits) {
      const uint8_t i = (uint8_t)__builtin_ctzll(bits);
      bits &= bits - 1;
      if (ports[i].interrupt == GPIO_INTERRUPT_CHANGE) continue;
      runtime[i].takeEdge();
      if (runtime[i].edges) gpioPendingSet(i);
    }
    if (gpioPending[0] || gpioPending[1]) gpioWakeSet();
  }

  uint64_t todo = pendingMask | gpioWaiting;
  gpioWaiting = 0;
  while (todo) {
    const uint8_t i = (uint8_t)__builtin_ctzll(todo);
    todo &= todo - 1;
    if (!isInterruptInput(ports[i])) continue;
    if (ports[i].interrupt == GPIO_INTERRUPT_CHANGE) {
      processChangeInput(i, now);
    } else {
      processEdgeInput(i);
    }
  }
}
