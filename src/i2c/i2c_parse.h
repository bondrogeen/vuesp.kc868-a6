#ifndef I2C_PARSE_H
#define I2C_PARSE_H

#include <stdint.h>

// Shared by the I2C bus and ScriptRunner. Pure C++: no Arduino headers,
// safe to compile in host tests.
bool i2cAddressValid(uint8_t address);
bool i2cFrequencyKhzValid(uint16_t khz);
// False when a scan claims implausibly many devices (false ACKs on a floating
// or noisy bus, e.g. ESP8266 at 400 kHz returning every address).
bool i2cScanCountPlausible(uint8_t count);

#endif
