#include "./i2c_bus.h"

#include <Arduino.h>
#include <Wire.h>

#if defined(ESP32)
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#endif

#include "../utils/log.h"
#include "./i2c_parse.h"

namespace {

#if defined(ESP32)
SemaphoreHandle_t i2cMutex = nullptr;
#else
bool i2cBusBusy = false;
#endif
bool i2cStarted = false;
uint8_t i2cSdaPin = 0;
uint8_t i2cSclPin = 0;
uint32_t i2cClockHz = 0;

class BusLock {
 public:
  explicit BusLock(bool locked) : _locked(locked) {}
  ~BusLock() {
    if (_locked) i2cBusUnlock();
  }
  bool locked() const { return _locked; }

 private:
  bool _locked;
};

TI2cStatus wireStatus(uint8_t error) {
  if (error == 0) return TI2cStatus::Ok;
  if (error == 2 || error == 3) return TI2cStatus::Nack;
  return TI2cStatus::IoError;
}

bool validTransfer(uint8_t address, const void* buffer, uint8_t len) {
  return i2cAddressValid(address) && buffer && len >= 1 &&
         len <= kI2cMaxTransfer;
}

void clearRx() {
  while (Wire.available() > 0) (void)Wire.read();
}

TI2cStatus readFromBus(uint8_t address, uint8_t* data, uint8_t len) {
  const uint8_t received =
      (uint8_t)Wire.requestFrom((uint8_t)address, (uint8_t)len);
  if (received != len) {
    clearRx();
    return TI2cStatus::IoError;
  }
  for (uint8_t i = 0; i < len; i++) {
    if (!Wire.available()) {
      clearRx();
      return TI2cStatus::IoError;
    }
    data[i] = (uint8_t)Wire.read();
  }
  clearRx();
  return TI2cStatus::Ok;
}

TI2cStatus writeFrame(uint8_t address, const uint8_t* data, uint8_t len) {
  Wire.beginTransmission(address);
  const size_t written = Wire.write(data, len);
  if (written != len) return TI2cStatus::IoError;
  return wireStatus(Wire.endTransmission(true));
}

TI2cStatus writeReadLocked(uint8_t address, const uint8_t* tx, uint8_t txLen,
                           uint8_t* rx, uint8_t rxLen) {
  Wire.beginTransmission(address);
  const size_t written = Wire.write(tx, txLen);
  if (written != txLen) {
    Wire.endTransmission(false);
    clearRx();
    return TI2cStatus::IoError;
  }
  const TI2cStatus txStatus = wireStatus(Wire.endTransmission(false));
  if (txStatus != TI2cStatus::Ok) {
    clearRx();
    return txStatus;
  }
  return readFromBus(address, rx, rxLen);
}

}  // namespace

bool i2cBusConfigure(uint8_t sda, uint8_t scl, uint32_t frequencyHz) {
  if (frequencyHz == 0) return false;

#if defined(ESP32)
  if (!i2cMutex) i2cMutex = xSemaphoreCreateMutex();
  if (!i2cMutex) return false;
#endif

  BusLock lock(i2cBusLock(100));
  if (!lock.locked()) return false;

  if (i2cStarted) {
#if defined(ESP32)
    Wire.end();
#endif
    i2cStarted = false;
  }

  Wire.begin(sda, scl);
  Wire.setClock(frequencyHz);
  i2cSdaPin = sda;
  i2cSclPin = scl;
  i2cClockHz = frequencyHz;
  i2cStarted = true;
#if VUESP_LOG_LEVEL >= 2
  VUESP_LOG(2, "[i2c] bus ready: SDA=%d SCL=%d %lu Hz\n", (int)i2cSdaPin,
            (int)i2cSclPin, (unsigned long)i2cClockHz);
#endif
  return true;
}

bool i2cBusSetClock(uint32_t frequencyHz) {
  if (frequencyHz == 0) return false;
  BusLock lock(i2cBusLock(100));
  if (!lock.locked()) return false;
  if (!i2cStarted) return false;
  Wire.setClock(frequencyHz);
  i2cClockHz = frequencyHz;
  return true;
}

bool i2cBusReady() {
  return i2cStarted;
}

bool i2cBusLock(uint32_t timeoutMs) {
#if defined(ESP32)
  if (!i2cMutex) return false;
  const TickType_t ticks =
      timeoutMs == 0 ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
  return xSemaphoreTake(i2cMutex, ticks) == pdTRUE;
#else
  (void)timeoutMs;
  if (i2cBusBusy) return false;
  i2cBusBusy = true;
  return true;
#endif
}

void i2cBusUnlock() {
#if defined(ESP32)
  if (i2cMutex) xSemaphoreGive(i2cMutex);
#else
  i2cBusBusy = false;
#endif
}

TI2cStatus i2cWriteBytes(uint8_t address, const uint8_t* data, uint8_t len,
                         uint32_t lockTimeoutMs) {
  if (!i2cStarted || !validTransfer(address, data, len)) {
    return TI2cStatus::Invalid;
  }

  BusLock lock(i2cBusLock(lockTimeoutMs));
  if (!lock.locked()) return TI2cStatus::Busy;
  return writeFrame(address, data, len);
}

TI2cStatus i2cReadBytes(uint8_t address, uint8_t* data, uint8_t len,
                        uint32_t lockTimeoutMs) {
  if (!i2cStarted || !validTransfer(address, data, len)) {
    return TI2cStatus::Invalid;
  }

  BusLock lock(i2cBusLock(lockTimeoutMs));
  if (!lock.locked()) return TI2cStatus::Busy;
  return readFromBus(address, data, len);
}

TI2cStatus i2cWriteRead(uint8_t address, const uint8_t* tx, uint8_t txLen,
                        uint8_t* rx, uint8_t rxLen, uint32_t lockTimeoutMs) {
  if (!i2cStarted || !i2cAddressValid(address) || !tx || !rx || txLen < 1 ||
      txLen > kI2cMaxTransfer || rxLen < 1 || rxLen > kI2cMaxTransfer) {
    return TI2cStatus::Invalid;
  }

  BusLock lock(i2cBusLock(lockTimeoutMs));
  if (!lock.locked()) return TI2cStatus::Busy;
  return writeReadLocked(address, tx, txLen, rx, rxLen);
}

TI2cStatus i2cWriteRegister(uint8_t address, uint8_t reg, const uint8_t* data,
                            uint8_t len, uint32_t lockTimeoutMs) {
  if (!i2cStarted || !validTransfer(address, data, len)) {
    return TI2cStatus::Invalid;
  }

  uint8_t frame[kI2cMaxTransfer + 1];
  frame[0] = reg;
  for (uint8_t i = 0; i < len; i++) frame[i + 1] = data[i];

  BusLock lock(i2cBusLock(lockTimeoutMs));
  if (!lock.locked()) return TI2cStatus::Busy;
  return writeFrame(address, frame, (uint8_t)(len + 1));
}

TI2cStatus i2cReadRegister(uint8_t address, uint8_t reg, uint8_t* data,
                           uint8_t len, uint32_t lockTimeoutMs) {
  if (!i2cStarted || !validTransfer(address, data, len)) {
    return TI2cStatus::Invalid;
  }

  BusLock lock(i2cBusLock(lockTimeoutMs));
  if (!lock.locked()) return TI2cStatus::Busy;
  return writeReadLocked(address, &reg, 1, data, len);
}

bool i2cScanBus(uint8_t* addresses, uint8_t capacity, uint8_t& count,
                uint32_t& elapsedMs, uint32_t lockTimeoutMs) {
  count = 0;
  elapsedMs = 0;
  if (!i2cStarted) return false;

  BusLock lock(i2cBusLock(lockTimeoutMs));
  if (!lock.locked()) return false;

  const uint32_t startedAt = millis();
  const uint8_t limit = addresses ? capacity : 0;
  for (uint8_t address = 0x08; address <= 0x77; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission(true) == 0 && count < limit) {
      addresses[count++] = address;
    }
  }
  if (!i2cScanCountPlausible(count)) count = 0;
  elapsedMs = millis() - startedAt;
  return true;
}
