#include "./device.h"
#include "./input.h"

#include "../config/ConfigStore.h"
#include "../const/features.h"
#include "../tasks/tasks.h"
#include "../utils/log.h"
#if VUESP_I2C
#include "../i2c/i2c_service.h"
#endif
#if VUESP_SCRIPT
#include "../data/DataSchema.h"
#include "../diag/diag.h"
#include "../files/files.h"
#include "../init/init.h"
#include "../runner/bytecode/BytecodeService.h"
#include "../runner/protocol.h"
#endif

UnixTime stamp(0);

Buffer myBuffer = {KEY_BUFFER};

// key, command, input, output, analog, now, list, message, inputButtons
Device device = {KEY_DEVICE, 0, 0, 0, 100, 1760640900, 2, "text", 0};

#define INPUT_POLL_INTERVAL_MS 10

uint32_t lastTimeDevice = 0;
uint32_t lastTimeInfo = 0;
uint32_t lastLoopInput = 0;
uint32_t lastInputPoll = 0;

#if VUESP_SCRIPT
#define VARS_SEND_INTERVAL_MS 100

Vars scriptVars = {KEY_VARS, 0};
static Vars scriptVarsSent = {KEY_VARS, 0};
static uint32_t lastVarsSend = 0;

static void onSendVars(uint32_t now) {
  scriptVars.key = KEY_VARS;
  scriptVars.command = 0;
  scriptVarsSent = scriptVars;
  lastVarsSend = now;
  wsSendAll((uint8_t*)&scriptVars, sizeof(scriptVars));
}
#endif

InputState inputStates[PORTS_LEN];

// Function ids come from vuesp.config.yaml (script.functions).
static constexpr uint8_t kFunctionInput = 6;
static constexpr uint8_t kFunctionOutput = 7;
static constexpr uint8_t kRelayMask = 0x3F;

void onWsEventDevice(void* arg, uint8_t* data, size_t len, uint32_t clientId, uint8_t task) {
  (void)clientId;
  AwsFrameInfo* info = (AwsFrameInfo*)arg;
#if VUESP_SCRIPT
  if (task == KEY_VARS && data && len > 0) {
    // Only a full frame with CMD.SET writes; a key-only or CMD.GET frame is a
    // read request and must never zero the shared variables.
    if (info->len == sizeof(Vars) && len >= sizeof(Vars) && data[1] == CMD_SET) {
      memcpy(&scriptVars, data, sizeof(Vars));
      scriptVars.key = KEY_VARS;
      scriptVars.command = 0;
    }
  }
#endif
  if (task != KEY_DEVICE || info->len != sizeof(device) || len < sizeof(device)) return;

  Device incoming;
  memcpy(&incoming, data, sizeof(device));

  if (incoming.command == CMD_INPUTS) {
    device.inputButtons = incoming.inputButtons;
    device.command = CMD_INPUTS;
    return;
  }

  // A blank KEY_DEVICE request (for example, after page load) must not reset
  // the input button mask; it is changed only through CMD_INPUTS.
  const uint32_t inputButtons = device.inputButtons;
  memcpy(&device, data, sizeof(device));
  device.inputButtons = inputButtons;
}

void onSendDevice() {
  wsSendAll((uint8_t*)&device, sizeof(device));
}

void getInput() {
  Wire.requestFrom(ADDRESS_INPUT, 1);
  while (Wire.available()) {
    device.input = Wire.read();
  }
}

void getOutput() {
  Wire.requestFrom(ADDRESS_OUTPUT, 1);
  while (Wire.available()) {
    device.output = Wire.read();
  }
}

void setOutput() {
  Wire.beginTransmission(ADDRESS_OUTPUT);
  Wire.write(device.output);
  Wire.endTransmission();
}

uint8_t bcdToDec(uint8_t val) {
  return ((val / 0x10) * 10) + (val % 0x10);
}

uint8_t decToBcd(uint8_t val) {
  return ((val / 10) * 0x10) + (val % 10);
}

void setDate(uint32_t unixTime) {
  stamp.getDateTime(unixTime);
  Wire.beginTransmission(ADDRESS_RTC);
  Wire.write(0);
  Wire.write(decToBcd(stamp.second));
  Wire.write(decToBcd(stamp.minute));
  Wire.write(decToBcd(stamp.hour));
  Wire.write(decToBcd(stamp.dayOfWeek));
  Wire.write(decToBcd(stamp.day));
  Wire.write(decToBcd(stamp.month));
  Wire.write(decToBcd(stamp.year - 2000));
  Wire.endTransmission(true);
}

uint32_t getDate() {
  Wire.beginTransmission(ADDRESS_RTC);
  Wire.write(0);
  Wire.endTransmission(true);

  Wire.requestFrom(ADDRESS_RTC, 7);
  if (Wire.available() < 7) return device.now;

  const uint8_t second = bcdToDec(Wire.read());
  const uint8_t minute = bcdToDec(Wire.read());
  const uint8_t hour = bcdToDec(Wire.read() & 0b111111);
  const uint8_t weekDay = bcdToDec(Wire.read());
  const uint8_t monthDay = bcdToDec(Wire.read());
  const uint8_t month = bcdToDec(Wire.read());
  const uint8_t year = bcdToDec(Wire.read());

  (void)weekDay;
  stamp.setDateTime(2000 + year, month, monthDay, hour, minute, second);
  device.now = stamp.getUnix();
  return device.now;
}

void getGPIO() {
  getInput();
  onSendDevice();
}

void getData() {
  getInput();
  getOutput();
  getDate();
}

static void inputEvent(uint8_t index, uint8_t type, uint8_t value, uint8_t count) {
#if VUESP_SCRIPT
  switch (type) {
    case EVENT_CLICK:
      bytecodeService.vm().emitEvent("port_c", 3, (int32_t)index, (int32_t)value, (int32_t)count);
      break;
    case EVENT_LONG_PRESS:
      bytecodeService.vm().emitEvent("port_l", 2, (int32_t)index, (int32_t)value);
      break;
    case EVENT_REPEAT:
      bytecodeService.vm().emitEvent("port_r", 2, (int32_t)index, (int32_t)value);
      break;
    default:
      break;
  }
#else
  (void)index;
  (void)type;
  (void)value;
  (void)count;
#endif
}

void loopInput(uint32_t now) {
  processInputEvents(inputStates, PORTS_LEN, now, inputEvent);
}

void findPort() {
  const uint32_t now = millis();

  for (uint8_t i = 0; i < PORTS_LEN; i++) {
    const uint8_t raw = (device.input >> i) & 1u;
    if (!updateInputState(inputStates[i], raw, now)) continue;

#if VUESP_SCRIPT
    bytecodeService.vm().emitEvent("port", 2, (int32_t)i, (int32_t)raw);
#endif
  }
}

// GPIO13 is the board's interrupt input; it mirrors PCF8574 inputs.
void deviceGPIO(Port* port, uint8_t type) {
  (void)type;
  if (port->gpio == GPIO_IO13 && port->value == 0) {
    getInput();
    findPort();
    onSendDevice();
  }
}

#if VUESP_SCRIPT
bool inputHandler(uint8_t paramCount, const Value* params, Value& result, void* userData) {
  if (paramCount != 1) return false;
  const uint32_t pin = params[0].uintVal;
  if (pin >= 1 && pin < 7) {
    result.type = VAL_UINT;
    result.intVal = bitRead(device.input, pin - 1);
    return true;
  }
  return false;
}

bool outputHandler(uint8_t paramCount, const Value* params, Value& result, void* userData) {
  if (paramCount < 1) return false;

  // output(-1, value) applies to all six relays; output(-1) reads their mask.
  if (params[0].type == VAL_INT && params[0].intVal == -1) {
    if (paramCount >= 2) {
      const uint32_t value = params[1].uintVal;
      if (value) {
        device.output |= kRelayMask;
      } else {
        device.output &= (uint8_t)~kRelayMask;
      }
      setOutput();
      onSendDevice();
    }

    result.type = VAL_UINT;
    result.uintVal = device.output & kRelayMask;
    return true;
  }

  const uint32_t pin = params[0].uintVal;
  if (pin >= 6) return false;

  if (paramCount >= 2) {
    const uint32_t value = params[1].uintVal;
    if (value) {
      bitSet(device.output, pin);
    } else {
      bitClear(device.output, pin);
    }
    setOutput();
    onSendDevice();
  }

  result.type = VAL_UINT;
  result.uintVal = bitRead(device.output, pin);
  return true;
}
#endif

void setupDevice() {
#if VUESP_SCRIPT
  bytecodeService.addData("device", &device, kDeviceFields, kDeviceFieldCount);
  bytecodeService.addData("info", &infoFS, kInfoFields, kInfoFieldCount);
  bytecodeService.addData("vars", &scriptVars, kVarsFields, kVarsFieldCount);
  bytecodeService.vm().registerFunction(kFunctionInput, inputHandler);
  bytecodeService.vm().registerFunction(kFunctionOutput, outputHandler);
#endif

#if VUESP_I2C
  // The I2C module configures Wire from the assigned SDA/SCL service pins.
  // Fall back to the board pins only when the bus is not configured.
  if (!i2cServiceReady()) {
    Wire.begin(GPIO_SDA, GPIO_SCL);
    Wire.setClock(400000);
  }
#else
  Wire.begin(GPIO_SDA, GPIO_SCL);
#endif
  setOutput();
  getDate();
  getOutput();
  getGPIO();

  for (uint8_t i = 0; i < PORTS_LEN; i++) {
    initInputState(inputStates[i], (device.input >> i) & 1u);
    inputStates[i].isButton = (device.inputButtons >> i) & 1u;
  }
}

void setupFirstDevice() {
  const TConfigStatus status =
      configStore.read("device", &device, sizeof(device), CONFIG_DEVICE_VERSION);
  if (status == TConfigStatus::Ok) {
    device.command = 0;
  }
#if VUESP_LOG_LEVEL >= 1
  else if (status != TConfigStatus::NotFound) {
    VUESP_LOG(1, "[config] device read: %d\n", (int)status);
  }
#endif
}

void loopDevice(uint32_t now) {
  if (now - lastInputPoll >= INPUT_POLL_INTERVAL_MS) {
    lastInputPoll = now;
    const uint8_t previousInput = device.input;
    getInput();
    findPort();
    if (device.input != previousInput) onSendDevice();
  }

  if (now - lastLoopInput > REPEAT_INTERVAL) {
    lastLoopInput = now;
    loopInput(now);
  }

  if (now - lastTimeDevice > 10000) {
    lastTimeDevice = now;
    getData();
    onSendDevice();
  }

#if VUESP_SCRIPT
  // Scripts read info directly from RAM, so refresh it even without a UI.
  if (now - lastTimeInfo > 5000) {
    lastTimeInfo = now;
    getInfo(&infoFS);
    diagFillInfo(infoFS);
  }
#endif

  if (tasks[KEY_BUFFER]) {
    wsSendAll((uint8_t*)&myBuffer, sizeof(myBuffer));
    tasks[KEY_BUFFER] = 0;
  }

#if VUESP_SCRIPT
  // GET and SET requests are answered immediately; script writes are pushed
  // when the shared struct changes (throttled so a busy script cannot flood WS).
  if (tasks[KEY_VARS]) {
    tasks[KEY_VARS] = 0;
    if (wsClientCount() > 0) onSendVars(now);
  } else if (wsClientCount() > 0 &&
             memcmp(&scriptVars, &scriptVarsSent, sizeof(Vars)) != 0 &&
             now - lastVarsSend >= VARS_SEND_INTERVAL_MS) {
    onSendVars(now);
  }
#endif

  if (tasks[KEY_DEVICE]) {
    if (device.command == CMD_INPUTS) {
      applyInputButtons(inputStates, PORTS_LEN, device.inputButtons);
      const TConfigStatus status =
          configStore.write("device", &device, sizeof(device), CONFIG_DEVICE_VERSION);
#if VUESP_LOG_LEVEL >= 1
      if (status != TConfigStatus::Ok) {
        VUESP_LOG(1, "[config] device write: %d\n", (int)status);
      }
#endif
    } else if (device.command == 1) {
      setDate(device.now);
    } else if (device.command == 2) {
      setOutput();
    } else if (device.command == 4 || device.command == CMD_SAVE) {
      const TConfigStatus status =
          configStore.write("device", &device, sizeof(device), CONFIG_DEVICE_VERSION);
#if VUESP_LOG_LEVEL >= 1
      if (status != TConfigStatus::Ok) {
        VUESP_LOG(1, "[config] device write: %d\n", (int)status);
      }
#endif
    } else {
      getData();
    }

    device.command = 0;
    tasks[KEY_DEVICE] = 0;
    onSendDevice();
  }
}
