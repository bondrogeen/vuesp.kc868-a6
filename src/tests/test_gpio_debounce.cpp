// Unit test for the GPIO debounce state machine (src/gpio/gpioDebounce.h).
#include <assert.h>
#include <stdint.h>

#include "../gpio/gpioDebounce.h"

int main() {
  // Deadline comparison: false before the deadline, true exactly at it and
  // after it.
  {
    assert(!gpioDeadlineReached(99, 100));
    assert(!gpioDeadlineReached(0, 1));
    assert(gpioDeadlineReached(100, 100));
    assert(gpioDeadlineReached(101, 100));
    assert(gpioDeadlineReached(200, 100));
  }

  // Deadline arithmetic wraps around uint32_t overflow: lastEdge = UINT32_MAX
  // - 19 + GPIO_DEBOUNCE_MS (20) lands on deadline 0.
  {
    uint32_t lastEdge = UINT32_MAX - 19;
    uint32_t deadline = lastEdge + GPIO_DEBOUNCE_MS;
    assert(deadline == 0);
    assert(!gpioDeadlineReached(UINT32_MAX, deadline));
    assert(!gpioDeadlineReached(lastEdge, deadline));
    assert(gpioDeadlineReached(0, deadline));
    assert(gpioDeadlineReached(1, deadline));
  }

  // Settle-debounce on lastEdge: a repeated edge moves lastEdge forward and
  // therefore pushes the deadline out; the old deadline no longer counts as
  // reached.
  {
    IGpioRuntime rt = {};
    rt.lastEdge = 100;
    uint32_t deadline = rt.lastEdge + GPIO_DEBOUNCE_MS;
    assert(deadline == 120);
    assert(!gpioDeadlineReached(119, deadline));

    // New edge at 110 before the settle deadline: deadline moves to 130.
    rt.lastEdge = 110;
    deadline = rt.lastEdge + GPIO_DEBOUNCE_MS;
    assert(deadline == 130);
    assert(!gpioDeadlineReached(120, deadline));
    assert(!gpioDeadlineReached(129, deadline));
    assert(gpioDeadlineReached(130, deadline));
  }

  // Settle-debounce across the uint32_t wrap: pushing lastEdge forward moves
  // the deadline forward as well.
  {
    IGpioRuntime rt = {};
    rt.lastEdge = UINT32_MAX - 19;
    uint32_t deadline = rt.lastEdge + GPIO_DEBOUNCE_MS;
    assert(deadline == 0);

    // Another edge shortly after the wrap.
    rt.lastEdge = 5;
    deadline = rt.lastEdge + GPIO_DEBOUNCE_MS;
    assert(deadline == 25);
    assert(!gpioDeadlineReached(0, deadline));
    assert(!gpioDeadlineReached(24, deadline));
    assert(gpioDeadlineReached(25, deadline));
  }

  // reset() clears every runtime field.
  {
    IGpioRuntime rt = {};
    rt.edges = 7;
    rt.lastEdge = 1234;
    rt.releasedAt = 5678;
    rt.reset();
    assert(rt.edges == 0);
    assert(rt.lastEdge == 0);
    assert(rt.releasedAt == 0);
  }

  // takeEdge(): false when empty, consumes queued edges one by one.
  {
    IGpioRuntime rt = {};
    assert(!rt.takeEdge());
    assert(rt.edges == 0);

    rt.edges = 3;
    assert(rt.takeEdge());
    assert(rt.edges == 2);
    assert(rt.takeEdge());
    assert(rt.edges == 1);
    assert(rt.takeEdge());
    assert(rt.edges == 0);
    assert(!rt.takeEdge());
    assert(rt.edges == 0);
  }

  // Edge counter saturation: the ISR only increments while edges != UINT32_MAX,
  // so the counter never wraps back to zero.
  {
    IGpioRuntime rt = {};
    rt.edges = UINT32_MAX - 1;
    if (rt.edges != UINT32_MAX) ++rt.edges;
    assert(rt.edges == UINT32_MAX);
    if (rt.edges != UINT32_MAX) ++rt.edges;
    assert(rt.edges == UINT32_MAX);
    assert(rt.takeEdge());
    assert(rt.edges == UINT32_MAX - 1);
  }

  return 0;
}
