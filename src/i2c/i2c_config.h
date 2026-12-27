#ifndef I2C_CONFIG_H
#define I2C_CONFIG_H

#include <stdint.h>

#define I2C_FREQUENCY_KHZ_DEFAULT 400

// Stored in ConfigStore under the "i2c" key (CONFIG_I2C_VERSION).
struct I2cConfig {
  uint16_t frequencyKhz;
};

#endif
