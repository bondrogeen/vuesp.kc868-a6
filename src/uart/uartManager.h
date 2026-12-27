#ifndef UART_MANAGER_H
#define UART_MANAGER_H

#include <stddef.h>
#include <stdint.h>

#include "../gpio/servicePins.h"

class Print;

// UART clients: runtime modules that select a shared UART channel.
#define UART_CLIENT_SERIAL 1
#define UART_CLIENT_MODBUS 2

struct UartChannelHandle {
  bool valid;
  uint8_t client;  // Client that selected the channel (serial/modbus).
  uint8_t channel;
  int8_t rxPin;
  int8_t txPin;
  int8_t dePin;
};

// Resolves and controls a shared hardware UART channel assigned through the
// ports table. Channel 0 (system console) is never returned. `client` identifies
// the module so two modules cannot drive the same channel at the same time.
bool uartManagerFindChannel(uint8_t channel, uint8_t client, UartChannelHandle& handle);
bool uartManagerStart(const UartChannelHandle& handle, uint32_t baud, uint32_t config);
void uartManagerStop(const UartChannelHandle& handle);
bool uartManagerReady(const UartChannelHandle& handle);
int uartManagerAvailable(const UartChannelHandle& handle);
int uartManagerRead(const UartChannelHandle& handle);
size_t uartManagerWrite(const UartChannelHandle& handle, const uint8_t* data, size_t len);
int uartManagerAvailableForWrite(const UartChannelHandle& handle);
void uartManagerFlush(const UartChannelHandle& handle);
void uartManagerUpdateBaud(const UartChannelHandle& handle, uint32_t baud);
Print* uartManagerPrint(const UartChannelHandle& handle);

#endif
