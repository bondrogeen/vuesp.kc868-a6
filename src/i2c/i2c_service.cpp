#include "./i2c_service.h"

#include <Arduino.h>
#include <string.h>

#if defined(ESP32)
#include <freertos/FreeRTOS.h>
portMUX_TYPE i2cRequestMux = portMUX_INITIALIZER_UNLOCKED;
#define I2C_REQUEST_LOCK() portENTER_CRITICAL(&i2cRequestMux)
#define I2C_REQUEST_UNLOCK() portEXIT_CRITICAL(&i2cRequestMux)
#else
#define I2C_REQUEST_LOCK() ((void)0)
#define I2C_REQUEST_UNLOCK() ((void)0)
#endif

#include "../config/ConfigStore.h"
#include "../const/features.h"
#include "../const/protocol.h"
#include "../gpio/gpio.h"
#include "../gpio/servicePins.h"
#include "../tasks/tasks.h"
#include "../webserver/webserver.h"
#include "./i2c_bus.h"
#include "./i2c_config.h"
#include "./i2c_parse.h"
#if VUESP_SCRIPT
#include "./i2c_script.h"
#endif

namespace {

constexpr uint8_t kI2cStatusOk = 0;
constexpr uint8_t kI2cStatusInvalid = 1;
constexpr uint8_t kI2cStatusBusy = 2;
constexpr uint8_t kI2cStatusNack = 3;
constexpr uint8_t kI2cStatusIo = 4;
constexpr uint32_t kI2cBusTimeoutMs = 150;
constexpr uint32_t kI2cScanTimeoutMs = 200;

I2c i2cState;
I2c pendingRequest;
bool pendingFlag = false;
I2cConfig i2cConfig = {I2C_FREQUENCY_KHZ_DEFAULT};
bool i2cConfigLoaded = false;

void loadI2cConfig() {
  if (i2cConfigLoaded) return;
  i2cConfigLoaded = true;
  I2cConfig stored = {};
  if (configStore.read("i2c", &stored, sizeof(stored), CONFIG_I2C_VERSION) ==
          TConfigStatus::Ok &&
      i2cFrequencyKhzValid(stored.frequencyKhz)) {
    i2cConfig = stored;
  } else {
    i2cConfig.frequencyKhz = I2C_FREQUENCY_KHZ_DEFAULT;
  }
}

uint16_t currentFrequencyKhz() {
  loadI2cConfig();
  return i2cFrequencyKhzValid(i2cConfig.frequencyKhz) ? i2cConfig.frequencyKhz
                                                     : I2C_FREQUENCY_KHZ_DEFAULT;
}

uint8_t mapStatus(TI2cStatus status) {
  switch (status) {
    case TI2cStatus::Ok:
      return kI2cStatusOk;
    case TI2cStatus::Invalid:
      return kI2cStatusInvalid;
    case TI2cStatus::Busy:
      return kI2cStatusBusy;
    case TI2cStatus::Nack:
      return kI2cStatusNack;
    case TI2cStatus::IoError:
      return kI2cStatusIo;
    default:
      return kI2cStatusIo;
  }
}

uint16_t clampElapsed(uint32_t elapsedMs) {
  return (uint16_t)(elapsedMs > 0xFFFFu ? 0xFFFFu : elapsedMs);
}

void handleRequest(const I2c& req, I2c& response) {
  memset(&response, 0, sizeof(response));
  response.key = KEY_I2C;
  response.command = req.command;
  response.address = req.address;
  response.reg = req.reg;
  response.flags = req.flags;
  response.frequencyKhz = currentFrequencyKhz();

  // Frequency can be read and updated even when the bus pins are not assigned.
  if (req.command == CMD_GET) {
    response.status = kI2cStatusOk;
    response.length = 0;
    return;
  }
  if (req.command == CMD_SET) {
    if (!i2cFrequencyKhzValid(req.frequencyKhz)) {
      response.status = kI2cStatusInvalid;
      response.length = 0;
      return;
    }
    const I2cConfig next = {req.frequencyKhz};
    if (configStore.write("i2c", &next, sizeof(next), CONFIG_I2C_VERSION) != TConfigStatus::Ok) {
      response.status = kI2cStatusIo;
      response.length = 0;
      return;
    }
    i2cConfig = next;
    if (i2cBusReady()) {
      i2cBusSetClock((uint32_t)i2cConfig.frequencyKhz * 1000UL);
    }
    response.status = kI2cStatusOk;
    response.frequencyKhz = i2cConfig.frequencyKhz;
    response.length = 0;
    return;
  }

  if (!i2cBusReady()) {
    response.status = kI2cStatusInvalid;
    response.length = 0;
    return;
  }

  switch (req.command) {
    case CMD_SCAN: {
      uint8_t found[sizeof(response.data)];
      uint8_t count = 0;
      uint32_t elapsed = 0;
      if (i2cScanBus(found, (uint8_t)sizeof(found), count, elapsed,
                     kI2cScanTimeoutMs)) {
        response.status = kI2cStatusOk;
        response.length = count;
        memcpy(response.data, found, count);
      } else {
        response.status = kI2cStatusBusy;
        response.length = 0;
      }
      response.elapsed = clampElapsed(elapsed);
      break;
    }
    case CMD_READ: {
      if (!i2cAddressValid(req.address) || req.length < 1 ||
          req.length > kI2cMaxTransfer) {
        response.status = kI2cStatusInvalid;
        response.length = 0;
        break;
      }

      uint8_t data[kI2cMaxTransfer];
      memset(data, 0, sizeof(data));
      const bool hasReg = (req.flags & 1) != 0;
      const uint32_t startedAt = millis();
      const TI2cStatus status =
          hasReg ? i2cReadRegister(req.address, req.reg, data, req.length,
                                   kI2cBusTimeoutMs)
                 : i2cReadBytes(req.address, data, req.length,
                                kI2cBusTimeoutMs);
      const uint32_t elapsed = millis() - startedAt;
      response.status = mapStatus(status);
      response.elapsed = clampElapsed(elapsed);
      if (status == TI2cStatus::Ok) {
        response.length = req.length;
        memcpy(response.data, data, req.length);
      } else {
        response.length = 0;
      }
      break;
    }
    case CMD_WRITE: {
      if (!i2cAddressValid(req.address) || req.length < 1 ||
          req.length > kI2cMaxTransfer) {
        response.status = kI2cStatusInvalid;
        response.length = 0;
        break;
      }

      const bool hasReg = (req.flags & 1) != 0;
      const uint32_t startedAt = millis();
      const TI2cStatus status =
          hasReg ? i2cWriteRegister(req.address, req.reg, req.data, req.length,
                                    kI2cBusTimeoutMs)
                 : i2cWriteBytes(req.address, req.data, req.length,
                                 kI2cBusTimeoutMs);
      const uint32_t elapsed = millis() - startedAt;
      response.status = mapStatus(status);
      response.elapsed = clampElapsed(elapsed);
      if (status == TI2cStatus::Ok) {
        response.length = req.length;
      } else {
        response.length = 0;
      }
      break;
    }
    default:
      response.status = kI2cStatusInvalid;
      response.length = 0;
      break;
  }
}

}  // namespace

bool i2cServiceConfigure(uint8_t sda, uint8_t scl, uint32_t frequencyHz) {
  if (!i2cBusConfigure(sda, scl, frequencyHz)) return false;
  memset(&i2cState, 0, sizeof(i2cState));
  i2cState.key = KEY_I2C;
  i2cState.frequencyKhz = currentFrequencyKhz();
  return true;
}

uint16_t i2cServiceFrequencyKhz() { return currentFrequencyKhz(); }

bool i2cServiceReady() {
  return i2cBusReady();
}

void setupI2c() {
  loadI2cConfig();
  memset(&i2cState, 0, sizeof(i2cState));
  i2cState.key = KEY_I2C;
  i2cState.frequencyKhz = currentFrequencyKhz();
  I2C_REQUEST_LOCK();
  pendingFlag = false;
  I2C_REQUEST_UNLOCK();
  tasks[KEY_I2C] = 0;
}

void setupI2cModule() {
  setupI2c();
  uint8_t i2cSda = 0;
  uint8_t i2cScl = 0;
  if (servicePinsFindI2c(ports, (uint8_t)ports_len, servicePinsCurrentBoard(), i2cSda,
                         i2cScl)) {
    i2cServiceConfigure(i2cSda, i2cScl, (uint32_t)i2cServiceFrequencyKhz() * 1000UL);
  }
}

void setupI2cScriptModule() {
#if VUESP_SCRIPT
  setupI2cScript();
#endif
}

void onWsEventI2c(void* arg, uint8_t* data, size_t len, uint32_t clientId,
                  uint8_t task) {
  (void)clientId;
  if (!arg || !data || task != KEY_I2C) return;
  AwsFrameInfo* info = (AwsFrameInfo*)arg;
  if (info->len != sizeof(I2c) || len < sizeof(I2c)) return;

  I2C_REQUEST_LOCK();
  memcpy(&pendingRequest, data, sizeof(I2c));
  pendingFlag = true;
  I2C_REQUEST_UNLOCK();
  tasks[KEY_I2C] = 1;
}

void loopI2c(uint32_t now) {
  (void)now;

  I2c request;
  bool hasRequest = false;
  I2C_REQUEST_LOCK();
  if (pendingFlag) {
    request = pendingRequest;
    pendingFlag = false;
    hasRequest = true;
  }
  I2C_REQUEST_UNLOCK();

  tasks[KEY_I2C] = 0;
  if (!hasRequest) return;

  I2c response;
  handleRequest(request, response);
  i2cState = response;
  wsSendAll((uint8_t*)&response, sizeof(response));
}
