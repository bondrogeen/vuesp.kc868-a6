#include "./modbus_internal.h"

#include <Arduino.h>

#include "../uart/uartManager.h"
#include "./modbus_codec.h"

// UART channel ownership and frame transmission. The channel is assigned by
// the GPIO service pins table; Modbus only claims and drives it.
static bool uartStarted = false;
static UartChannelHandle modbusUart = {false, UART_CLIENT_MODBUS, 0, -1, -1, -1};

void modbusAppendCrc(uint8_t* frame, size_t len) {
  const uint16_t crc = mbCrc16(frame, len);
  frame[len] = (uint8_t)(crc & 0xFF);
  frame[len + 1] = (uint8_t)(crc >> 8);
}

bool modbusUartStarted() { return uartStarted; }

bool modbusUartReady() { return uartStarted && modbusUart.valid; }

int modbusUartAvailable() {
  return uartStarted ? uartManagerAvailable(modbusUart) : 0;
}

int modbusUartRead() {
  return uartStarted ? uartManagerRead(modbusUart) : -1;
}

void modbusUartDrain() {
  while (modbusUartAvailable() > 0) {
    if (modbusUartRead() < 0) break;
  }
}

bool modbusTransmit(const uint8_t* data, size_t len) {
  if (!uartStarted || !modbusUart.valid) return false;
  if (!data || len == 0 || len > MODBUS_MAX_FRAME) return false;
  if (modbusUart.dePin >= 0) digitalWrite((uint8_t)modbusUart.dePin, HIGH);
  const size_t written = uartManagerWrite(modbusUart, data, len);
  uartManagerFlush(modbusUart);
  if (modbusUart.dePin >= 0) digitalWrite((uint8_t)modbusUart.dePin, LOW);
  return written == len;
}

static void syncChannelPins() {
  if (modbus.channel == 0 ||
      !uartManagerFindChannel(modbus.channel, UART_CLIENT_MODBUS, modbusUart)) {
    modbusUart.valid = false;
    modbus.txPin = 0;
    modbus.rxPin = 0;
    modbus.dePin = -1;
    return;
  }
  modbus.txPin = (uint8_t)modbusUart.txPin;
  modbus.rxPin = (uint8_t)modbusUart.rxPin;
  modbus.dePin = modbusUart.dePin;
}

void modbusTransportSyncPins() { syncChannelPins(); }

void modbusTransportStop() {
  if (uartStarted) {
    uartManagerStop(modbusUart);
    uartStarted = false;
  }
  if (modbusUart.valid && modbusUart.dePin >= 0) {
    pinMode((uint8_t)modbusUart.dePin, OUTPUT);
    digitalWrite((uint8_t)modbusUart.dePin, LOW);
  }
  modbusSlaveReset();
}

void modbusTransportStart() {
  modbusTransportStop();
  syncChannelPins();
  if (!modbusUart.valid) return;

  uint32_t config = SERIAL_8N1;
  if (modbus.parity == MODBUS_PARITY_EVEN) {
    config = (modbus.stopBits == 2) ? SERIAL_8E2 : SERIAL_8E1;
  } else if (modbus.parity == MODBUS_PARITY_ODD) {
    config = (modbus.stopBits == 2) ? SERIAL_8O2 : SERIAL_8O1;
  } else if (modbus.stopBits == 2) {
    config = SERIAL_8N2;
  }

  if (uartManagerStart(modbusUart, (uint32_t)modbus.baud, config)) {
    uartStarted = true;
  }
}
