#pragma once

#include <stdint.h>

static constexpr uint32_t GPIO_DEBOUNCE_MS = 20;

inline bool gpioDeadlineReached(uint32_t now, uint32_t deadline) {
  return (int32_t)(now - deadline) >= 0;
}

// Runtime state shared with the GPIO ISR; volatile fields are touched only
// under the critical-section guard outside the ISR. CHANGE inputs use
// lastEdge (debounce deadline = lastEdge + GPIO_DEBOUNCE_MS, wrap-safe);
// RISING/FALLING inputs use edges as a saturating delivered-event counter.
struct IGpioRuntime {
  volatile uint32_t edges = 0;
  volatile uint32_t lastEdge = 0;
  uint32_t releasedAt = 0;

  void reset() {
    edges = 0;
    lastEdge = 0;
    releasedAt = 0;
  }

  // Consumes a single queued edge; call under the critical-section guard.
  bool takeEdge() {
    if (!edges) return false;
    --edges;
    return true;
  }
};
