#ifndef UTILS_UPTIME_H
#define UTILS_UPTIME_H

#include <stdint.h>

inline uint32_t elapsedSeconds(uint32_t now, uint32_t& base) {
  const uint32_t elapsed = now - base;
  if (elapsed < 1000) return 0;
  const uint32_t steps = elapsed / 1000;
  base += steps * 1000;
  return steps;
}

#endif
