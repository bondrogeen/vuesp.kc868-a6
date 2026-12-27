#ifndef SERVICE_PINS_H
#define SERVICE_PINS_H

#include <stdint.h>

#include "../const/protocol.h"
#include "../generated/boardPins.h"

// Port.role values.
#define PORT_ROLE_GPIO 0
#define PORT_ROLE_UART_RX 1
#define PORT_ROLE_UART_TX 2
#define PORT_ROLE_UART_DE 3
#define PORT_ROLE_I2C_SDA 4
#define PORT_ROLE_I2C_SCL 5

// Port.owner values: the pin assignment (free / usb bridge / i2c).
#define PORT_OWNER_FREE 0
#define PORT_OWNER_USB_BRIDGE 3
#define PORT_OWNER_I2C 4

#define PORT_CHANNEL_I2C 0

// Pure helpers shared by firmware and host tests (no Arduino dependencies).
const BoardInfo* servicePinsCurrentBoard();
bool servicePinIsService(const Port& port);
void servicePinNormalize(Port& port);
bool servicePinsPinSupportsRole(const BoardInfo* board, uint8_t gpio, uint8_t role);

// True for pins reserved by the board map (system UART, USB, RTC, flash,
// PSRAM, unavailable). They are listed in the ports table disabled with
// role=gpio, owner=free and channel=0, and cannot be edited.
bool servicePinsPinIsFixed(const BoardInfo* board, uint8_t gpio);

// True for board-owned fixed I2C pins (reserved with reason "board-i2c").
// They always keep their fixed I2C SDA/SCL role and cannot be reassigned.
bool servicePinsPinIsFixedI2c(const BoardInfo* board, uint8_t gpio);

// Validates the whole ports table: role/owner/channel semantics, board pin
// capabilities, UART RX+TX pairs per channel, optional single DE per channel,
// USB bridge channel reservation, I2C SDA+SCL pair, no system UART.
bool servicePinsValidate(const Port* ports, uint8_t count, const BoardInfo* board,
                         const char** error = nullptr);

// Finds the pins of a shared UART channel assigned in GPIO (owner=0).
// Returns false when the channel is missing, incomplete, invalid or reserved
// by the USB bridge.
bool servicePinsFindUartChannel(const Port* ports, uint8_t count, const BoardInfo* board,
                                uint8_t channel, int8_t& rxPin, int8_t& txPin,
                                int8_t& dePin);

// Lists assigned and valid shared UART channels in ascending order.
// Returns the number of channels written to `out`.
uint8_t servicePinsUartChannels(const Port* ports, uint8_t count, const BoardInfo* board,
                                uint8_t* out, uint8_t maxChannels);

bool servicePinsFindI2c(const Port* ports, uint8_t count, const BoardInfo* board,
                        uint8_t& sda, uint8_t& scl);

#endif
