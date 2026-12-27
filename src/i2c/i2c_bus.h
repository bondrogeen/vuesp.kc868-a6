#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stdint.h>

// Shared I2C bus. Wire is not thread-safe across tasks on ESP32, so every
// transaction locks the bus first. The bus stays stopped until
// i2cBusConfigure() selects pins and frequency; operations before that return
// TI2cStatus::Invalid.
constexpr uint8_t kI2cMaxTransfer = 32;

enum class TI2cStatus : uint8_t { Ok = 0, Busy, Nack, IoError, Invalid };

bool i2cBusConfigure(uint8_t sda, uint8_t scl, uint32_t frequencyHz);
bool i2cBusSetClock(uint32_t frequencyHz);
bool i2cBusReady();
bool i2cBusLock(uint32_t timeoutMs = 100);
void i2cBusUnlock();

TI2cStatus i2cWriteBytes(uint8_t address, const uint8_t* data, uint8_t len,
                         uint32_t lockTimeoutMs = 100);
TI2cStatus i2cReadBytes(uint8_t address, uint8_t* data, uint8_t len,
                        uint32_t lockTimeoutMs = 100);
TI2cStatus i2cWriteRead(uint8_t address, const uint8_t* tx, uint8_t txLen,
                        uint8_t* rx, uint8_t rxLen,
                        uint32_t lockTimeoutMs = 100);
TI2cStatus i2cWriteRegister(uint8_t address, uint8_t reg, const uint8_t* data,
                            uint8_t len, uint32_t lockTimeoutMs = 100);
TI2cStatus i2cReadRegister(uint8_t address, uint8_t reg, uint8_t* data,
                           uint8_t len, uint32_t lockTimeoutMs = 100);
bool i2cScanBus(uint8_t* addresses, uint8_t capacity, uint8_t& count,
                uint32_t& elapsedMs, uint32_t lockTimeoutMs = 200);

#endif
