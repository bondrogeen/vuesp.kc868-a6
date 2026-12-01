#include "../const/features.h"

#if VUESP_MODBUS

#include <Arduino.h>

#include "../gpio/gpio.h"
#include "../modbus/board.h"
#include "./device.h"

// KC868-A6 PCF8574 outputs and inputs are active low. The Modbus map uses
// invert: true for coils/discretes, so these hooks expose the raw PCF bits.
bool modbusBoardReadInput(uint16_t index) { return bitRead(device.input, index); }

bool modbusBoardReadOutput(uint16_t index) { return bitRead(device.output, index); }

bool modbusBoardWriteOutput(uint16_t index, bool on) {
  if (on) bitSet(device.output, (uint8_t)index);
  else bitClear(device.output, (uint8_t)index);
  setOutput();
  onSendDevice();
  return true;
}

bool modbusBoardReadInputRaw(uint16_t index) { return bitRead(device.input, index); }

bool modbusBoardReadOutputRaw(uint16_t index) { return bitRead(device.output, index); }

bool modbusBoardWriteAnalog(uint8_t gpio, uint16_t value) {
  const uint16_t dac = value > 255 ? 255 : value;
  dacWrite(gpio, (uint8_t)dac);
  updatePort(gpio, dac);
  return true;
}

#endif
