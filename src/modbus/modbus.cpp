#include "./modbus_internal.h"

#include <string.h>

#include "../config/ConfigStore.h"
#include "../gpio/gpio.h"
#include "../gpio/servicePins.h"
#include "../tasks/tasks.h"
#include "../utils/log.h"
#include "../webserver/webserver.h"
#include "./modbus_master.h"
#include "./modbus_raw.h"
#include "./modbus_script.h"
#include "./profile.h"

#if VUESP_SCRIPT
#include "../runner/bytecode/BytecodeService.h"
#endif

Modbus modbus = {};
ModbusProfile modbusProfile;

static uint32_t lastStatus = 0;
static bool statusDirty = false;

// Picks the shared UART channel for the initial Modbus config: channel 1 if
// assigned, otherwise the first assigned channel, otherwise none (0).
static uint8_t pickInitialModbusChannel() {
  uint8_t channels[4] = {};
  const uint8_t count = servicePinsUartChannels(
      ports, (uint8_t)ports_len, servicePinsCurrentBoard(), channels, 4);
  if (count == 0) return 0;
  for (uint8_t i = 0; i < count; i++) {
    if (channels[i] == 1) return 1;
  }
  return channels[0];
}

void modbusRequestSend() { statusDirty = true; }

static void sendModbus() {
  if (wsClientCount() > 0) wsSendAll((uint8_t*)&modbus, sizeof(modbus));
}

static void saveConfig() {
  modbus.key = KEY_MODBUS;
  const TConfigStatus status = configStore.write("modbus", &modbus, sizeof(modbus), CONFIG_MODBUS_VERSION);
#if VUESP_LOG_LEVEL >= 1
  if (status != TConfigStatus::Ok) {
    VUESP_LOG(1, "[config] modbus write: %d\n", (int)status);
  }
#endif
}

static void applyConfig() {
  if (modbus.dataBits != MODBUS_DATA_BITS) modbus.dataBits = MODBUS_DATA_BITS;
  if (modbus.parity > MODBUS_PARITY_ODD) modbus.parity = MODBUS_PARITY_NONE;
  if (modbus.stopBits != 1 && modbus.stopBits != 2) modbus.stopBits = 1;
  if (modbus.channel > 2) modbus.channel = 0;

  if (modbus.role == MODBUS_ROLE_SLAVE) {
    if (modbus.address < 1 || modbus.address > 247) modbus.address = MODBUS_DEFAULT_ADDRESS;
    if (modbus.baud != 4800 && modbus.baud != 9600 && modbus.baud != 19200) modbus.baud = MODBUS_DEFAULT_BAUD;
    modbusTransportStart();
    modbus.status = modbusUartStarted() ? 1 : 0;
  } else if (modbus.role == MODBUS_ROLE_MASTER) {
    if (modbus.baud != 4800 && modbus.baud != 9600 && modbus.baud != 19200) modbus.baud = MODBUS_DEFAULT_BAUD;
    resetMaster();
    modbusTransportStart();
    modbus.status = modbusUartStarted() ? 1 : 0;
  } else {
    modbusTransportStop();
    modbusTransportSyncPins();
    modbus.status = 0;
  }
}

static void handleCommand() {
  if (!tasks[KEY_MODBUS]) return;
  tasks[KEY_MODBUS] = 0;

  if (modbus.command == CMD_SAVE) {
    if (modbus.role > MODBUS_ROLE_MASTER) modbus.role = MODBUS_ROLE_OFF;
    applyConfig();
    saveConfig();
  } else if (modbus.command == CMD_SET) {
    if (modbus.role > MODBUS_ROLE_MASTER) modbus.role = MODBUS_ROLE_OFF;
    applyConfig();
  } else if (modbus.command == CMD_WRITE) {
    if (modbus.role == MODBUS_ROLE_MASTER) {
      // 1 = queued, 0 = point missing or not writable. Visible in MODBUS.
      modbus.ok = masterQueueWrite(modbus.point, modbus.value, modbus.text) ? 1 : 0;
    }
  }

  modbus.command = 0;
  sendModbus();
}

void setupFirstModbus() {
  if (!loadModbusProfile(modbusProfile)) {
    defaultModbusProfile(modbusProfile);
  }

  const TConfigStatus status =
      configStore.read("modbus", &modbus, sizeof(modbus), CONFIG_MODBUS_VERSION);
  if (status == TConfigStatus::Ok) {
    modbus.key = KEY_MODBUS;
    modbus.command = 0;
    modbus.status = 0;
    modbus.lastFunction = 0;
    modbus.lastAddress = 0;
    modbus.lastError = MODBUS_ERR_NONE;
    modbus.requests = 0;
    modbus.errors = 0;
  } else {
    memset(&modbus, 0, sizeof(modbus));
    modbus.key = KEY_MODBUS;
    modbus.role = MODBUS_DEFAULT_ROLE;
    modbus.address = MODBUS_DEFAULT_ADDRESS;
    modbus.baud = MODBUS_DEFAULT_BAUD;
    modbus.dataBits = MODBUS_DATA_BITS;
    modbus.parity = MODBUS_PARITY_NONE;
    modbus.stopBits = 1;
    modbus.txPin = MODBUS_DEFAULT_TX_PIN;
    modbus.rxPin = MODBUS_DEFAULT_RX_PIN;
    modbus.dePin = MODBUS_DEFAULT_DE_PIN;
    modbus.channel = pickInitialModbusChannel();
  }

  if (modbus.role > MODBUS_ROLE_MASTER) modbus.role = MODBUS_ROLE_OFF;
  if (modbus.channel > 2) modbus.channel = 0;
}

void setupModbus() {
  modbus.key = KEY_MODBUS;
  modbus.command = 0;
  setupRaw();
#if VUESP_SCRIPT
  bytecodeService.vm().registerFunction(9, mbReadHandler);
  bytecodeService.vm().registerFunction(10, mbWriteHandler);
  bytecodeService.vm().registerFunction(11, mbWritableHandler);
  bytecodeService.vm().registerFunction(12, mbQualityHandler);
#endif
  applyConfig();
  resetMaster();
}

void onWsEventModbus(void* arg, uint8_t* data, size_t len, uint32_t clientId, uint8_t task) {
  if (!arg || !data || task != KEY_MODBUS) return;

  AwsFrameInfo* info = (AwsFrameInfo*)arg;
  if (info->len != sizeof(modbus)) return;

  Modbus incoming;
  memcpy(&incoming, data, sizeof(incoming));
  incoming.key = KEY_MODBUS;

  // GET is a request with a full-size zeroed payload. Write carries only the
  // write fields; everything else must keep the current runtime state.
  if (incoming.command == CMD_SET || incoming.command == CMD_SAVE) {
    modbus.role = incoming.role;
    modbus.address = incoming.address;
    modbus.baud = incoming.baud;
    modbus.dataBits = incoming.dataBits;
    modbus.parity = incoming.parity;
    modbus.stopBits = incoming.stopBits;
    modbus.channel = incoming.channel;
    modbus.command = incoming.command;
  } else if (incoming.command == CMD_WRITE) {
    modbus.point = incoming.point;
    modbus.value = incoming.value;
    memcpy(modbus.text, incoming.text, sizeof(modbus.text));
    modbus.command = CMD_WRITE;
  }

  tasks[KEY_MODBUS] = 1;
}

static void sendProfile() {
  if (wsClientCount() > 0) wsSendAll((uint8_t*)&modbusProfile, sizeof(modbusProfile));
}

void onWsEventModbusProfile(void* arg, uint8_t* data, size_t len, uint32_t clientId, uint8_t task) {
  if (!arg || !data || task != KEY_MODBUSPROFILE) return;

  AwsFrameInfo* info = (AwsFrameInfo*)arg;
  if (info->len != sizeof(ModbusProfile)) return;

  const ModbusProfile* incoming = (const ModbusProfile*)data;
  if (incoming->command == CMD_SET || incoming->command == CMD_SAVE) {
    if (validateModbusProfile(*incoming)) {
      modbusProfile = *incoming;
      resetMaster();
      if (incoming->command == CMD_SAVE) saveModbusProfile(modbusProfile);
    }
  }

  modbusProfile.command = 0;
  sendProfile();
}

void loopModbus(uint32_t now) {
  handleCommand();
  loopRaw(now);

  if (modbus.role == MODBUS_ROLE_SLAVE && modbusUartStarted()) {
    modbusSlaveLoop(now);
  } else if (modbus.role == MODBUS_ROLE_MASTER && modbusUartStarted() && !rawBusy()) {
    loopMaster(now);
  }

  if (wsClientCount() > 0 && (statusDirty || (uint32_t)(now - lastStatus) >= 5000)) {
    lastStatus = now;
    statusDirty = false;
    sendModbus();
  }
}
