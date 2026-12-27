#ifndef VUESP_DEVICE_INPUT_H
#define VUESP_DEVICE_INPUT_H

#include <stdint.h>

#include "../gpio/button.h"

// Runtime state for board input channels (PCF8574, direct GPIO, etc.).
// Values are raw: the caller decides how to interpret active/inactive levels.
struct InputState {
  uint8_t value;
  uint8_t valueOld;
  uint8_t count;
  uint8_t isPressed;
  uint8_t isButton;
  uint32_t pressStart;
  uint32_t releaseAt;
};

inline void resetInputState(InputState& state) {
  state.count = 0;
  state.isPressed = 0;
  state.pressStart = 0;
  state.releaseAt = 0;
}

inline void initInputState(InputState& state, uint8_t raw) {
  state.value = raw;
  state.valueOld = raw;
  state.count = 0;
  state.isPressed = 0;
  state.isButton = 0;
  state.pressStart = 0;
  state.releaseAt = 0;
}

inline void applyInputButtons(InputState* states, uint8_t count, uint32_t mask) {
  for (uint8_t i = 0; i < count; i++) {
    states[i].isButton = (mask >> i) & 1u;
    resetInputState(states[i]);
  }
}

// PCF8574 inputs are active low: raw 0 means the input is active.
inline bool updateInputState(InputState& state, uint8_t raw, uint32_t now) {
  if (state.value == raw) return false;

  const bool pressed = raw == 0;

  state.valueOld = state.value;
  state.value = raw;
  state.isPressed = pressed ? 1 : 0;

  if (pressed) {
    state.count++;
    state.pressStart = now;
    state.releaseAt = 0;
  } else {
    state.releaseAt = now;
  }

  return true;
}

template <typename Emit>
inline void processInputEvents(InputState* states, uint8_t count, uint32_t now, Emit emit) {
  for (uint8_t i = 0; i < count; i++) {
    InputState& state = states[i];
    if (!state.isButton) continue;

    if (state.isPressed) {
      if (state.count == 1 && now - state.pressStart > REPEAT_START_TIME) {
        emit(i, EVENT_REPEAT, state.value, state.count);
      }
      continue;
    }

    if (!state.count) continue;

    const uint32_t hold = (state.releaseAt ? state.releaseAt : now) - state.pressStart;

    if (hold > REPEAT_START_TIME) {
      state.count = 0;
      state.releaseAt = 0;
    } else if (hold > LONG_PRESS_TIME) {
      if (state.count == 1) {
        emit(i, EVENT_LONG_PRESS, state.value, state.count);
      }
      state.count = 0;
      state.releaseAt = 0;
    } else if (state.releaseAt && now - state.releaseAt > CLICK_WINDOW) {
      emit(i, EVENT_CLICK, state.value, state.count);
      state.count = 0;
      state.releaseAt = 0;
    }
  }
}

#endif
