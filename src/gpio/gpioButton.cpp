#include "./gpioInternal.h"

#include "../device/device.h"

static void emitButtonEvent(Port& port, uint8_t event) {
  deviceGPIO(&port, event);
#if VUESP_SCRIPT
  switch (event) {
    case EVENT_CLICK:
      bytecodeService.vm().emitEvent("btn_c", 3, (int)port.gpio, (int)port.value,
                                     (int)port.count);
      break;
    case EVENT_LONG_PRESS:
      bytecodeService.vm().emitEvent("btn_l", 2, (int)port.gpio, (int)port.value);
      break;
    case EVENT_REPEAT:
      bytecodeService.vm().emitEvent("btn_r", 2, (int)port.gpio, (int)port.value);
      break;
    default:
      break;
  }
#endif
}

static void resetGesture(Port& port, IGpioRuntime& state, uint8_t i) {
  port.count = 0;
  port.isPressed = 0;
  state.releasedAt = 0;
  gpioGestureActive &= ~(UINT64_C(1) << i);
}

// Button gestures (btn_c/btn_l/btn_r) are tracked only for button inputs,
// which are normalized to CHANGE interrupts; gpioGestureActive skips the 100
// ms scan entirely while no gesture is in progress.
void loopInterrupt(uint32_t now) {
  uint64_t active = gpioGestureActive;
  while (active) {
    const uint8_t i = (uint8_t)__builtin_ctzll(active);
    active &= active - 1;
    Port& p = ports[i];
    if (!p.isButton || !usesChangeInterrupt(p)) {
      gpioGestureActive &= ~(UINT64_C(1) << i);
      continue;
    }
    IGpioRuntime& state = runtime[i];

    if (p.isPressed) {
      if (p.count == 1 && now - p.pressStart > REPEAT_START_TIME) {
        emitButtonEvent(p, EVENT_REPEAT);
      }
      continue;
    }

    if (!p.count) {
      gpioGestureActive &= ~(UINT64_C(1) << i);
      continue;
    }

    const uint32_t hold = (state.releasedAt ? state.releasedAt : now) - p.pressStart;
    if (hold > REPEAT_START_TIME) {
      resetGesture(p, state, i);
    } else if (hold > LONG_PRESS_TIME) {
      if (p.count == 1) {
        emitButtonEvent(p, EVENT_LONG_PRESS);
      }
      resetGesture(p, state, i);
    } else if (state.releasedAt && now - state.releasedAt > CLICK_WINDOW) {
      emitButtonEvent(p, EVENT_CLICK);
      resetGesture(p, state, i);
    }
  }
}
