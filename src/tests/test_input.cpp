#include <stdio.h>
#include <string.h>

#include "../device/input.h"

static int failures = 0;

static void expect(bool condition, const char* message) {
  if (!condition) {
    printf("FAIL: %s\n", message);
    failures++;
  }
}

struct InputEvent {
  uint8_t index;
  uint8_t type;
  uint8_t value;
  uint8_t count;
};

struct Recorder {
  InputEvent events[16];
  int count;

  Recorder() : count(0) {}

  void record(uint8_t index, uint8_t type, uint8_t value, uint8_t eventCount) {
    if (count < 16) {
      InputEvent event = {index, type, value, eventCount};
      events[count++] = event;
    }
  }
};

struct Emit {
  Recorder& recorder;

  explicit Emit(Recorder& value) : recorder(value) {}

  void operator()(uint8_t index, uint8_t type, uint8_t value, uint8_t eventCount) {
    recorder.record(index, type, value, eventCount);
  }
};

static void press(InputState& state, uint32_t pressAt) {
  updateInputState(state, 0, pressAt);
}

static void release(InputState& state, uint32_t releaseAt) {
  updateInputState(state, 1, releaseAt);
}

static void testSingleClickStartsWindowOnRelease() {
  InputState state = {};
  initInputState(state, 1);
  state.isButton = 1;

  Recorder recorder;
  press(state, 100);
  release(state, 120);

  processInputEvents(&state, 1, 120 + CLICK_WINDOW, Emit(recorder));
  expect(recorder.count == 0, "no click emitted before window expires");

  processInputEvents(&state, 1, 120 + CLICK_WINDOW + 1, Emit(recorder));
  expect(recorder.count == 1, "single click emits one event");
  expect(recorder.events[0].type == EVENT_CLICK, "event is click");
  expect(recorder.events[0].index == 0, "click uses input index");
  expect(recorder.events[0].count == 1, "single click has count=1");
  expect(state.count == 0, "single click resets count");
  expect(state.releaseAt == 0, "single click resets releaseAt");
}

static void testBurstClicksWithinWindow() {
  InputState state = {};
  initInputState(state, 1);
  state.isButton = 1;

  Recorder recorder;

  // First press is held 900 ms: below LONG_PRESS_TIME and the window must be
  // measured from release, not from press, so the count is still accumulating.
  press(state, 100);
  processInputEvents(&state, 1, 900, Emit(recorder));
  release(state, 1000);
  expect(recorder.count == 0, "held press does not emit click");

  // 300 ms pause between release and the next press.
  press(state, 1300);
  release(state, 1320);
  processInputEvents(&state, 1, 1320 + CLICK_WINDOW, Emit(recorder));
  expect(recorder.count == 0, "no click emitted before window expires after last release");
  processInputEvents(&state, 1, 1320 + CLICK_WINDOW + 1, Emit(recorder));

  expect(recorder.count == 1, "burst of two presses emits one click");
  expect(recorder.events[0].type == EVENT_CLICK, "event is click");
  expect(recorder.events[0].index == 0, "click uses input index");
  expect(recorder.events[0].count == 2, "click count accumulates in window");
  expect(state.count == 0, "burst count resets after click");

  // Three clicks with 400 ms and 900 ms release-to-press gaps below
  // CLICK_WINDOW accumulate.
  press(state, 3000);
  release(state, 3020);
  press(state, 3420);
  release(state, 3440);
  processInputEvents(&state, 1, 3500, Emit(recorder));
  expect(recorder.count == 1, "first click waits for click window");
  press(state, 4340);
  release(state, 4360);
  processInputEvents(&state, 1, 4360 + CLICK_WINDOW, Emit(recorder));
  expect(recorder.count == 1, "second click waits for click window");
  processInputEvents(&state, 1, 4360 + CLICK_WINDOW + 1, Emit(recorder));

  expect(recorder.count == 2, "burst of three presses emits one click");
  expect(recorder.events[1].type == EVENT_CLICK, "second event is click");
  expect(recorder.events[1].count == 3, "click count accumulates to three");
  expect(state.count == 0, "burst count resets after three clicks");
}

static void testPauseResetsCount() {
  InputState state = {};
  initInputState(state, 1);
  state.isButton = 1;

  Recorder recorder;

  press(state, 100);
  release(state, 120);
  processInputEvents(&state, 1, 120 + CLICK_WINDOW + 1, Emit(recorder));
  expect(recorder.count == 1, "first click emits event");
  expect(recorder.events[0].count == 1, "single click has count=1");

  // Pause longer than the click window: the next click starts from count=1.
  press(state, 1300);
  release(state, 1320);
  processInputEvents(&state, 1, 1320 + CLICK_WINDOW + 1, Emit(recorder));

  expect(recorder.count == 2, "click after pause emits event");
  expect(recorder.events[1].type == EVENT_CLICK, "second event is click");
  expect(recorder.events[1].count == 1, "click after pause has count=1");
  expect(state.count == 0, "burst count resets after click");
}

static void testLongPressKeepsBurstLogic() {
  InputState state = {};
  initInputState(state, 1);
  state.isButton = 1;

  Recorder recorder;
  press(state, 100);
  release(state, 1200);
  processInputEvents(&state, 1, 1201, Emit(recorder));

  expect(recorder.count == 1, "long press emits one event");
  expect(recorder.events[0].type == EVENT_LONG_PRESS, "event is long press");
  expect(state.count == 0, "burst count resets after long press");
  expect(state.releaseAt == 0, "releaseAt resets after long press");

  press(state, 2000);
  release(state, 2020);
  processInputEvents(&state, 1, 2020 + CLICK_WINDOW + 1, Emit(recorder));

  expect(recorder.count == 2, "click after long press emits event");
  expect(recorder.events[1].type == EVENT_CLICK, "second event is click");
  expect(recorder.events[1].count == 1, "click after long press has count=1");
}

static void testRepeatKeepsBurstLogic() {
  InputState state = {};
  initInputState(state, 1);
  state.isButton = 1;

  Recorder recorder;
  press(state, 100);
  processInputEvents(&state, 1, 100 + REPEAT_START_TIME + 1, Emit(recorder));

  expect(recorder.count == 1, "hold emits repeat");
  expect(recorder.events[0].type == EVENT_REPEAT, "event is repeat");
  expect(state.count == 1, "repeat keeps burst count");

  release(state, 2200);
  processInputEvents(&state, 1, 2201, Emit(recorder));
  expect(recorder.count == 1, "release after repeat emits no click or long press");
  expect(state.count == 0, "release after repeat resets count");
  expect(state.releaseAt == 0, "release after repeat resets releaseAt");
}

static void testApplyButtonsResetsBurstCount() {
  InputState state = {};
  initInputState(state, 1);
  state.isButton = 1;
  press(state, 100);
  release(state, 120);
  expect(state.count == 1, "press increments burst count");
  expect(state.releaseAt == 120, "release records releaseAt");

  applyInputButtons(&state, 1, 0x1);
  expect(state.isButton == 1, "button mask applied");
  expect(state.count == 0, "button refresh resets burst count");
  expect(state.releaseAt == 0, "button refresh resets releaseAt");
}

int main() {
  testSingleClickStartsWindowOnRelease();
  testBurstClicksWithinWindow();
  testPauseResetsCount();
  testLongPressKeepsBurstLogic();
  testRepeatKeepsBurstLogic();
  testApplyButtonsResetsBurstCount();

  if (failures == 0) {
    printf("All input tests passed\n");
    return 0;
  }
  printf("%d input test(s) failed\n", failures);
  return 1;
}
