#include "./uartManager.h"

#include <Arduino.h>

#include "../gpio/gpio.h"

namespace {

bool channelStarted[3] = {false, false, false};
uint8_t channelClient[3] = {0, 0, 0};

#if defined(ESP8266)
HardwareSerial* serialForChannel(uint8_t channel) {
  // UART0 is the system console, UART1 is TX-only, there is no UART2.
  return channel == 1 ? &Serial1 : nullptr;
}
#elif defined(ARDUINO_ARCH_ESP32)
HardwareSerial* serialForChannel(uint8_t channel) {
  if (channel == 1) return &Serial1;
#if !defined(ARDUINO_ESP32C3_DEV)
  if (channel == 2) return &Serial2;
#endif
  return nullptr;
}
#else
HardwareSerial* serialForChannel(uint8_t) { return nullptr; }
#endif

HardwareSerial* activeSerial(const UartChannelHandle& handle) {
  if (!handle.valid || handle.channel == 0 || handle.channel >= 3) return nullptr;
  if (!channelStarted[handle.channel]) return nullptr;
  if (channelClient[handle.channel] != handle.client) return nullptr;
  return serialForChannel(handle.channel);
}

}  // namespace

bool uartManagerFindChannel(uint8_t channel, uint8_t client, UartChannelHandle& handle) {
  handle.valid = false;
  handle.client = client;
  handle.channel = 0;
  handle.rxPin = -1;
  handle.txPin = -1;
  handle.dePin = -1;
  if (client != UART_CLIENT_SERIAL && client != UART_CLIENT_MODBUS) {
    return false;
  }

  int8_t rxPin = -1;
  int8_t txPin = -1;
  int8_t dePin = -1;
  if (!servicePinsFindUartChannel(ports, (uint8_t)ports_len, servicePinsCurrentBoard(),
                                  channel, rxPin, txPin, dePin)) {
    return false;
  }
  handle.valid = true;
  handle.client = client;
  handle.channel = channel;
  handle.rxPin = rxPin;
  handle.txPin = txPin;
  handle.dePin = dePin;
  return true;
}

bool uartManagerStart(const UartChannelHandle& handle, uint32_t baud, uint32_t config) {
  if (!handle.valid) return false;
  if (handle.channel == 0 || handle.channel >= 3) return false;
  HardwareSerial* serial = serialForChannel(handle.channel);
  if (!serial) return false;

  if (channelStarted[handle.channel]) {
    if (channelClient[handle.channel] != handle.client) return false;
    serial->end();
    channelStarted[handle.channel] = false;
    channelClient[handle.channel] = 0;
  }

  if (handle.dePin >= 0) {
    pinMode((uint8_t)handle.dePin, OUTPUT);
    digitalWrite((uint8_t)handle.dePin, LOW);
  }

#if defined(ESP8266)
  if (handle.channel != 1 || handle.txPin < 0 || handle.rxPin >= 0) return false;
  Serial1.begin(baud, (SerialConfig)config, SERIAL_TX_ONLY,
                (uint8_t)handle.txPin);
#else
  if (handle.txPin < 0) return false;
  serial->begin(baud, config, handle.rxPin, handle.txPin);
#endif
  channelStarted[handle.channel] = true;
  channelClient[handle.channel] = handle.client;
  return true;
}

void uartManagerStop(const UartChannelHandle& handle) {
  if (!handle.valid) return;
  if (handle.channel == 0 || handle.channel >= 3) return;
  if (!channelStarted[handle.channel] || channelClient[handle.channel] != handle.client) {
    return;
  }
  HardwareSerial* serial = serialForChannel(handle.channel);
  if (serial) serial->end();
  channelStarted[handle.channel] = false;
  channelClient[handle.channel] = 0;
  if (handle.dePin >= 0) {
    pinMode((uint8_t)handle.dePin, OUTPUT);
    digitalWrite((uint8_t)handle.dePin, LOW);
  }
}

bool uartManagerReady(const UartChannelHandle& handle) {
  return activeSerial(handle) != nullptr;
}

int uartManagerAvailable(const UartChannelHandle& handle) {
  HardwareSerial* serial = activeSerial(handle);
  return serial ? serial->available() : 0;
}

int uartManagerRead(const UartChannelHandle& handle) {
  HardwareSerial* serial = activeSerial(handle);
  return serial ? serial->read() : -1;
}

size_t uartManagerWrite(const UartChannelHandle& handle, const uint8_t* data,
                        size_t len) {
  HardwareSerial* serial = activeSerial(handle);
  if (!serial || !data || len == 0) return 0;
  return serial->write(data, len);
}

int uartManagerAvailableForWrite(const UartChannelHandle& handle) {
  HardwareSerial* serial = activeSerial(handle);
  return serial ? serial->availableForWrite() : 0;
}

void uartManagerFlush(const UartChannelHandle& handle) {
  HardwareSerial* serial = activeSerial(handle);
  if (serial) serial->flush();
}

void uartManagerUpdateBaud(const UartChannelHandle& handle, uint32_t baud) {
  HardwareSerial* serial = activeSerial(handle);
  if (serial) serial->updateBaudRate(baud);
}

Print* uartManagerPrint(const UartChannelHandle& handle) {
  HardwareSerial* serial = activeSerial(handle);
  return serial ? static_cast<Print*>(serial) : nullptr;
}
