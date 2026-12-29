#ifndef I2C_SERVICE_H
#define I2C_SERVICE_H

#include <stddef.h>
#include <stdint.h>

#include "../const/protocol.h"
#include "protocol.h"

bool i2cServiceConfigure(uint8_t sda, uint8_t scl, uint32_t frequencyHz);
uint16_t i2cServiceFrequencyKhz();
bool i2cServiceReady();

void setupI2c();
void setupI2cModule();
void setupI2cScriptModule();
void loopI2c(uint32_t now);
void onWsEventI2c(void* arg, uint8_t* data, size_t len, uint32_t clientId, uint8_t task);

#endif
