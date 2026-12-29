#include "./gpioInternal.h"

#include "../tasks/tasks.h"
#include "../webserver/ws.h"
#include "./servicePins.h"

// Board port table and active port state: lookup, sanitize and the pending
// configuration draft edited by CMD.CHANGE/CMD.SET and saved by CMD.SAVE.
#if defined(ESP8266)
// Usable pins from config/boards/esp8266.yaml; fixed system pins are listed
// disabled (mode=PORT_NONE, list=role=channel=owner=0) and cannot be edited.
Port ports[] = {
    {KEY_PORT, 4, 0, PORT_INPUT_PULLUP, GPIO_INTERRUPT_CHANGE, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF, GPIO_EVENT_ON},
    {KEY_PORT, 5, 0, PORT_INPUT_PULLUP, GPIO_INTERRUPT_CHANGE, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF, GPIO_EVENT_ON},
    {KEY_PORT, 12, 0, PORT_OUTPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 13, 255, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 14, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 17, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_ON},
    {KEY_PORT, 0, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 2, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 15, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    // Fixed system pins: UART0 TX, UART0 RX, RTC.
    {KEY_PORT, 1, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 3, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 16, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
};
#elif defined(ARDUINO_ESP32C3_DEV)
// Usable pins from config/boards/esp32-c3.yaml; fixed system pins are listed
// disabled (mode=PORT_NONE, list=role=channel=owner=0) and cannot be edited.
Port ports[] = {
    {KEY_PORT, 0, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 1, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 2, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 3, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 4, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 5, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 6, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 7, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 8, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 9, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 10, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    // Fixed system pins: USB D-/D+, UART0 RX, UART0 TX.
    {KEY_PORT, 18, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 19, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 20, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 21, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
};
#elif defined(ARDUINO_ESP32S3_DEV)
// Usable pins from config/boards/esp32-s3.yaml; strapping, flash and PSRAM
// pins are omitted and fixed system pins are listed disabled. No DAC on S3;
// GPIO21/47 have no ADC either.
Port ports[] = {
    {KEY_PORT, 13, 0, PORT_INPUT_PULLUP, GPIO_INTERRUPT_CHANGE, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF, GPIO_EVENT_ON},
    {KEY_PORT, 14, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 6, 0, PORT_OUTPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 18, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 21, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 47, 0, PORT_ONEWIRE, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 1, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 2, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 4, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 5, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 0, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 3, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 7, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 8, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 9, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 10, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 11, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 12, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 15, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 16, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 17, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 38, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 39, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 40, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 41, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 42, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 45, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 46, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 48, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    // Fixed system pins: USB D-/D+, UART0 TX, UART0 RX.
    {KEY_PORT, 19, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 20, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 43, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 44, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
};
#elif defined(ESP32)
// Usable pins from config/boards/esp32.yaml; fixed system pins are listed
// disabled (mode=PORT_NONE, list=role=channel=owner=0) and cannot be edited.
Port ports[] = {
    {KEY_PORT, 13, 0, PORT_INPUT_PULLUP, GPIO_INTERRUPT_CHANGE, PORT_INPUT_PULLUP, GPIO_DISABLED_ON},
    {KEY_PORT, 12, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 25, 0, PORT_DAC, GPIO_INTERRUPT_OFF, PORT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 26, 0, PORT_DAC, GPIO_INTERRUPT_OFF, PORT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 32, 0, PORT_ONEWIRE, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 33, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 34, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 35, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 36, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 39, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 0, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 2, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 4, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 5, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 14, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 15, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 16, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 17, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 18, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 19, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 20, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 21, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 22, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 23, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 27, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 37, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_INPUT | PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 38, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_INPUT | PORT_ADC, GPIO_DISABLED_OFF},
    // Fixed system pins: UART0 TX, UART0 RX.
    {KEY_PORT, 1, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 3, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
};
#endif

static_assert(sizeof(ports) / sizeof(ports[0]) == PORTS_MAX && PORTS_MAX <= 64,
              "GPIO table must match runtime storage and interrupt masks");
int ports_len = PORTS_MAX;

// Pending configuration: CMD.CHANGE edits this draft instead of the active
// table; hardware is reconfigured only after CMD.SAVE persists it and the
// scheduled reboot. rebootAfterSave is set on a successful durable write.
static Port draft[PORTS_MAX];
static uint64_t edited = 0;
static bool rebootAfterSave = false;

// Sends the pending draft for edited pins or the active port otherwise. When
// the draft mode/role still matches the hardware, the live value is copied in
// and button gesture fields are mirrored (or cleared for non-buttons) so
// background updates do not clobber or contradict pending edits.
void sendPortState(uint8_t i) {
  if (edited & (UINT64_C(1) << i)) {
    if (draft[i].mode == ports[i].mode && draft[i].role == ports[i].role) {
      draft[i].value = ports[i].value;
      if (draft[i].isButton) {
        draft[i].isPressed = ports[i].isPressed;
        draft[i].count = ports[i].count;
        draft[i].pressStart = ports[i].pressStart;
        draft[i].valueOld = ports[i].valueOld;
      } else {
        draft[i].isPressed = 0;
        draft[i].count = 0;
        draft[i].pressStart = 0;
        draft[i].valueOld = 0;
      }
    }
    wsSendAll((uint8_t*)&draft[i], sizeof(draft[i]));
  } else {
    wsSendAll((uint8_t*)&ports[i], sizeof(ports[i]));
  }
}

void sanitizePort(uint8_t i) {
  Port& port = ports[i];
  port.command = 0;
  port.isPressed = 0;
  port.count = 0;
  port.valueOld = 0;
  port.pressStart = 0;
  clearPortRuntimeState(i);
}

void normalizeFixedPort(uint8_t i) {
  Port& port = ports[i];
  sanitizePort(i);
  port.value = 0;
  port.mode = PORT_NONE;
  port.interrupt = GPIO_INTERRUPT_OFF;
  port.list = 0;
  port.disabled = GPIO_DISABLED_ON;
  port.isButton = 0;
  const BoardInfo* board = servicePinsCurrentBoard();
  if (servicePinsPinIsFixedI2c(board, port.gpio)) {
    if (servicePinsPinSupportsRole(board, port.gpio, PORT_ROLE_I2C_SDA)) {
      port.role = PORT_ROLE_I2C_SDA;
      port.owner = PORT_OWNER_I2C;
    } else if (servicePinsPinSupportsRole(board, port.gpio, PORT_ROLE_I2C_SCL)) {
      port.role = PORT_ROLE_I2C_SCL;
      port.owner = PORT_OWNER_I2C;
    } else {
      port.role = PORT_ROLE_GPIO;
      port.owner = PORT_OWNER_FREE;
    }
    port.channel = PORT_CHANNEL_I2C;
    return;
  }
  port.role = PORT_ROLE_GPIO;
  port.channel = 0;
  port.owner = PORT_OWNER_FREE;
}

int findPortIndex(uint8_t gpio) {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio == gpio) return i;
  }
  return -1;
}

Port* findPortByGpio(uint8_t gpio) {
  const int i = findPortIndex(gpio);
  return i < 0 ? nullptr : &ports[i];
}

bool isFixedGpio(uint8_t gpio) {
  return servicePinsPinIsFixed(servicePinsCurrentBoard(), gpio);
}

void gpioReservePin(uint8_t gpio) {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio != gpio) continue;
    const uint8_t mode = ports[i].mode;
    const uint8_t interrupt = ports[i].interrupt;
    if ((mode == PORT_INPUT || mode == PORT_INPUT_PULLUP) && interrupt != GPIO_INTERRUPT_OFF) {
      detachInterrupt(digitalPinToInterrupt(gpio));
    }
    sanitizePort(i);
    ports[i].mode = PORT_NONE;
    ports[i].disabled = GPIO_DISABLED_ON;
    ports[i].interrupt = GPIO_INTERRUPT_OFF;
    ports[i].isButton = 0;
    return;
  }
}

uint8_t pinModeOf(uint8_t mode) {
  switch (mode) {
    case PORT_OUTPUT:
      return OUTPUT;
    case PORT_INPUT_PULLUP:
      return INPUT_PULLUP;
    case PORT_OUTPUT_OPEN_DRAIN:
      return OUTPUT_OPEN_DRAIN;
    default:
      return INPUT;
  }
}

bool isInputMode(const Port& port) {
  return port.mode == PORT_INPUT || port.mode == PORT_INPUT_PULLUP;
}

bool isInterruptInput(const Port& port) {
  return isInputMode(port) && port.interrupt != GPIO_INTERRUPT_OFF;
}

bool usesChangeInterrupt(const Port& input) {
  return isInputMode(input) && input.interrupt == GPIO_INTERRUPT_CHANGE;
}

void updatePort() {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio != port.gpio) continue;
    Port& target = ports[i];
    if (isFixedGpio(target.gpio)) {
      sendPortState(i);
      return;
    }
    // First touch: the draft starts as a copy of the active port, then the
    // request patches its config fields. Nothing is applied to hardware —
    // the change takes effect after CMD.SAVE persists it and the reboot.
    if (!(edited & (UINT64_C(1) << i))) {
      draft[i] = ports[i];
      edited |= UINT64_C(1) << i;
    }
    Port& d = draft[i];
    const bool wasService = servicePinIsService(d);
    // Safe default on mode/role changes: a pending output must not carry a
    // stale level (e.g. pulled-up input or ADC count) onto the pin.
    if (d.mode != port.mode || d.role != port.role) d.value = 0;
    d.role = port.role;
    d.channel = port.channel;
    d.owner = port.owner;
    d.mode = port.mode;
    d.interrupt = port.interrupt;
    d.isButton = port.isButton;
    d.debounce = port.debounce;
    if (d.gpio == GPIO_BOARD_IRQ_PIN) d.debounce = 0;
    d.disabled = port.disabled;
    if (servicePinIsService(d)) {
      servicePinNormalize(d);
    } else if (wasService) {
      if (d.mode == PORT_NONE) d.mode = PORT_INPUT;
      d.disabled = 0;
    }
    if (!usesChangeInterrupt(d)) d.isButton = 0;
    sendPortState(i);
    return;
  }
  wsSendAll((uint8_t*)&port, sizeof(port));
}

void updatePort(uint8_t gpio, uint16_t value) {
  const int i = findPortIndex(gpio);
  if (i < 0) return;
  if (servicePinIsService(ports[i]) || isFixedGpio(gpio)) return;
  ports[i].value = value;
  sendPortState((uint8_t)i);
}

bool isPortEdited(uint8_t i) {
  if (i >= PORTS_MAX) return false;
  return (edited & (UINT64_C(1) << i)) != 0;
}

Port* draftPort(uint8_t i) {
  if (i >= PORTS_MAX) return nullptr;
  return &draft[i];
}

// Mirrors unedited entries from the active table and refreshes live values of
// edited entries whose mode is unchanged, so CMD.SAVE persists current state.
const Port* prepareDraftForSave() {
  for (int i = 0; i < ports_len; i++) {
    if (!(edited & (UINT64_C(1) << i))) {
      draft[i] = ports[i];
    } else if (draft[i].mode == ports[i].mode) {
      draft[i].value = ports[i].value;
    }
    if (!isFixedGpio(draft[i].gpio) && servicePinIsService(draft[i])) {
      servicePinNormalize(draft[i]);
    }
  }
  return draft;
}

void resetPortDraft() { edited = 0; }

bool rebootAfterSavePending() { return rebootAfterSave; }

void setRebootAfterSave(bool pending) { rebootAfterSave = pending; }
