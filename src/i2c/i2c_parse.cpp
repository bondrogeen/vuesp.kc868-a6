#include "./i2c_parse.h"

bool i2cAddressValid(uint8_t address) {
  return address >= 0x08 && address <= 0x77;
}

bool i2cFrequencyKhzValid(uint16_t khz) {
  return khz == 100 || khz == 400 || khz == 1000;
}

bool i2cScanCountPlausible(uint8_t count) {
  return count < 64;
}
