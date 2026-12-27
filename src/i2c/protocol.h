#pragma once

// I2C bus protocol struct.
//
// Included by src/generated/protocol.modules.h inside the packed region of
// src/const/protocol.h, and directly by src/i2c/i2c_service.h so the module
// sources see the struct with the shared packed layout. Keep this file free
// of includes of ../const/protocol.h: it is included from there (include
// cycle).

#include <stdint.h>

struct I2c {
  uint8_t key;
  uint8_t command;
  uint8_t status;
  uint8_t address;
  uint8_t reg;
  uint8_t flags;
  uint8_t length;
  uint8_t reserved;
  uint16_t elapsed;
  uint8_t data[112];
  uint16_t frequencyKhz;
};
