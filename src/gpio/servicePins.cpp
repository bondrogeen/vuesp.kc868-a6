#include "./servicePins.h"

#include <stddef.h>
#include <string.h>

namespace {

const BoardUart* findBoardUart(const BoardInfo* board, uint8_t channel) {
  if (!board || !board->uarts) return nullptr;
  for (uint8_t i = 0; i < board->uartCount; i++) {
    if (board->uarts[i].id == channel) return &board->uarts[i];
  }
  return nullptr;
}

bool pinUsable(const BoardInfo* board, uint8_t gpio, const BoardPin** out) {
  if (out) *out = nullptr;
  if (!board) return false;
  const BoardPin* pin = boardMapFindPin(*board, gpio);
  if (out) *out = pin;
  return pin != nullptr && !pin->reserved;
}

bool pinIsFixedI2c(const BoardPin* pin) {
  return pin != nullptr && pin->reserved && pin->reason != nullptr &&
         strcmp(pin->reason, "board-i2c") == 0;
}

bool pinHasRoleCapability(const BoardInfo* board, uint8_t gpio, uint8_t role) {
  if (!board) return false;
  const BoardPin* pin = boardMapFindPin(*board, gpio);
  if (!pin) return false;
  if (pin->reserved && !pinIsFixedI2c(pin)) return false;
  switch (role) {
    case PORT_ROLE_UART_RX:
      return !pin->reserved && boardMapPinHasCapability(pin, BOARD_CAP_UART_RX);
    case PORT_ROLE_UART_TX:
      return !pin->reserved && boardMapPinHasCapability(pin, BOARD_CAP_UART_TX);
    case PORT_ROLE_UART_DE:
      return !pin->reserved && boardMapPinHasCapability(pin, BOARD_CAP_OUTPUT);
    case PORT_ROLE_I2C_SDA:
      return board->i2cSupported && boardMapPinHasCapability(pin, BOARD_CAP_I2C_SDA);
    case PORT_ROLE_I2C_SCL:
      return board->i2cSupported && boardMapPinHasCapability(pin, BOARD_CAP_I2C_SCL);
    case PORT_ROLE_GPIO:
      return !pin->reserved;
    default:
      return false;
  }
}

bool isUartRole(uint8_t role) {
  return role == PORT_ROLE_UART_RX || role == PORT_ROLE_UART_TX ||
         role == PORT_ROLE_UART_DE;
}

bool isI2cRole(uint8_t role) {
  return role == PORT_ROLE_I2C_SDA || role == PORT_ROLE_I2C_SCL;
}

bool checkPortGpio(const BoardInfo* board, uint8_t gpio) {
  return pinUsable(board, gpio, nullptr);
}

bool uartControllerUsable(const BoardInfo* board, uint8_t channel) {
  if (channel == 0 || channel >= 4) return false;
  const BoardUart* uart = findBoardUart(board, channel);
  return uart && !uart->system && !uart->txOnly && uart->rx && uart->tx;
}

bool usbBridgeUsesChannel(const Port* ports, uint8_t count, uint8_t channel) {
  for (uint8_t i = 0; i < count; i++) {
    if (ports[i].owner == PORT_OWNER_USB_BRIDGE && ports[i].channel == channel) {
      return true;
    }
  }
  return false;
}

}  // namespace

const BoardInfo* servicePinsCurrentBoard() {
#if defined(ESP8266)
  return boardMapGet(BOARD_MAP_ESP8266);
#elif defined(ARDUINO_ESP32C3_DEV)
  return boardMapGet(BOARD_MAP_ESP32_C3);
#elif defined(ARDUINO_ESP32S3_DEV)
  return boardMapGet(BOARD_MAP_ESP32_S3);
#elif defined(ESP32)
  return boardMapGet(BOARD_MAP_ESP32);
#else
  return boardMapGet(BOARD_MAP_ESP32);
#endif
}

bool servicePinIsService(const Port& port) {
  return port.role != PORT_ROLE_GPIO || port.owner != PORT_OWNER_FREE;
}

void servicePinNormalize(Port& port) {
  if (!servicePinIsService(port)) return;
  port.mode = PORT_NONE;
  port.disabled = 1;
  port.interrupt = 0;
  port.isButton = 0;
}

bool servicePinsPinSupportsRole(const BoardInfo* board, uint8_t gpio, uint8_t role) {
  return pinHasRoleCapability(board, gpio, role);
}

bool servicePinsPinIsFixed(const BoardInfo* board, uint8_t gpio) {
  if (!board) return false;
  const BoardPin* pin = boardMapFindPin(*board, gpio);
  return pin != nullptr && pin->reserved;
}

bool servicePinsPinIsFixedI2c(const BoardInfo* board, uint8_t gpio) {
  if (!board) return false;
  return pinIsFixedI2c(boardMapFindPin(*board, gpio));
}

bool servicePinsValidate(const Port* ports, uint8_t count, const BoardInfo* board,
                         const char** error) {
  if (error) *error = nullptr;
  if (!ports || !board) {
    if (error) *error = "no board map";
    return false;
  }

  struct ChannelState {
    uint8_t owner;
    int8_t rxPin;
    int8_t txPin;
    int8_t dePin;
    bool used;
  };
  ChannelState channels[4] = {};
  for (uint8_t i = 0; i < 4; i++) {
    channels[i].owner = 0xFF;
    channels[i].rxPin = -1;
    channels[i].txPin = -1;
    channels[i].dePin = -1;
  }
  int8_t i2cSda = -1;
  int8_t i2cScl = -1;

  for (uint8_t i = 0; i < count; i++) {
    const Port& port = ports[i];

    if (port.role > PORT_ROLE_I2C_SCL) {
      if (error) *error = "unknown pin role";
      return false;
    }
    if (port.owner != PORT_OWNER_FREE && port.owner != PORT_OWNER_USB_BRIDGE &&
        port.owner != PORT_OWNER_I2C) {
      if (error) *error = "unknown pin owner";
      return false;
    }
    // Duplicate gpio entries are never valid: a pin has one role.
    for (uint8_t j = 0; j < i; j++) {
      if (ports[j].gpio == port.gpio) {
        if (error) *error = "duplicate pin";
        return false;
      }
    }

    if (servicePinsPinIsFixed(board, port.gpio)) {
      if (servicePinsPinIsFixedI2c(board, port.gpio)) {
        if (!isI2cRole(port.role) || port.mode != PORT_NONE || port.disabled != 1 ||
            port.list != 0 || port.owner != PORT_OWNER_I2C ||
            port.channel != PORT_CHANNEL_I2C ||
            !pinHasRoleCapability(board, port.gpio, port.role)) {
          if (error) *error = "fixed pin cannot be changed";
          return false;
        }
        if (port.role == PORT_ROLE_I2C_SDA) {
          if (i2cSda >= 0) {
            if (error) *error = "duplicate i2c sda";
            return false;
          }
          i2cSda = (int8_t)port.gpio;
        } else {
          if (i2cScl >= 0) {
            if (error) *error = "duplicate i2c scl";
            return false;
          }
          i2cScl = (int8_t)port.gpio;
        }
        continue;
      }
      if (port.mode != PORT_NONE || port.disabled != 1 || port.list != 0 ||
          port.role != PORT_ROLE_GPIO || port.owner != PORT_OWNER_FREE ||
          port.channel != 0) {
        if (error) *error = "fixed pin cannot be changed";
        return false;
      }
      continue;
    }

    if (port.role == PORT_ROLE_GPIO) {
      if (port.owner == PORT_OWNER_FREE) {
        if (port.channel != 0) {
          if (error) *error = "gpio channel must be 0";
          return false;
        }
        continue;
      }
      if (port.owner == PORT_OWNER_USB_BRIDGE) {
        if (port.channel != 1) {
          if (error) *error = "usb bridge channel must be 1";
          return false;
        }
        if (!checkPortGpio(board, port.gpio)) {
          if (error) *error = "usb pin unavailable";
          return false;
        }
        ChannelState& state = channels[port.channel];
        if (state.owner == 0xFF) {
          state.owner = port.owner;
        } else if (state.owner != port.owner) {
          if (error) *error = "usb bridge channel conflict";
          return false;
        }
        continue;
      }
      if (error) *error = "owner without role";
      return false;
    }

    if (!checkPortGpio(board, port.gpio)) {
      if (error) *error = "pin unavailable or reserved";
      return false;
    }
    if (!pinHasRoleCapability(board, port.gpio, port.role)) {
      if (error) *error = "pin lacks capability for role";
      return false;
    }

    if (isI2cRole(port.role)) {
      if (port.owner != PORT_OWNER_I2C) {
        if (error) *error = "i2c role requires i2c owner";
        return false;
      }
      if (port.channel != PORT_CHANNEL_I2C) {
        if (error) *error = "i2c channel must be 0";
        return false;
      }
      if (port.role == PORT_ROLE_I2C_SDA) {
        if (i2cSda >= 0) {
          if (error) *error = "duplicate i2c sda";
          return false;
        }
        i2cSda = (int8_t)port.gpio;
      } else {
        if (i2cScl >= 0) {
          if (error) *error = "duplicate i2c scl";
          return false;
        }
        i2cScl = (int8_t)port.gpio;
      }
      continue;
    }

    if (!isUartRole(port.role)) {
      if (error) *error = "unknown pin role";
      return false;
    }

    if (port.owner != PORT_OWNER_FREE && port.owner != PORT_OWNER_USB_BRIDGE) {
      if (error) *error = "uart pin owner must be free or usb bridge";
      return false;
    }
    if (port.channel == 0) {
      if (error) *error = "system uart cannot be assigned";
      return false;
    }
    if (port.channel >= 4) {
      if (error) *error = "unknown uart channel";
      return false;
    }
    const BoardUart* uart = findBoardUart(board, port.channel);
    if (!uart || uart->system) {
      if (error) *error = "system uart cannot be assigned";
      return false;
    }
    if (!uart->rx || !uart->tx || uart->txOnly) {
      if (error) *error = "uart rx and tx unsupported";
      return false;
    }

    ChannelState& state = channels[port.channel];
    state.used = true;
    if (state.owner == 0xFF) {
      state.owner = port.owner;
    } else if (state.owner != port.owner) {
      if (error) *error = "uart channel owned by another owner";
      return false;
    }

    int8_t* slot = nullptr;
    if (port.role == PORT_ROLE_UART_RX) slot = &state.rxPin;
    else if (port.role == PORT_ROLE_UART_TX) slot = &state.txPin;
    else slot = &state.dePin;
    if (*slot >= 0) {
      if (error) *error = "duplicate uart role on channel";
      return false;
    }
    *slot = (int8_t)port.gpio;
  }

  if ((i2cSda >= 0) != (i2cScl >= 0)) {
    if (error) *error = "i2c sda and scl must be paired";
    return false;
  }
  if (i2cSda >= 0 && i2cSda == i2cScl) {
    if (error) *error = "i2c sda and scl must differ";
    return false;
  }

  for (uint8_t channel = 0; channel < 4; channel++) {
    const ChannelState& state = channels[channel];
    if (!state.used) continue;
    if (state.rxPin < 0 || state.txPin < 0) {
      if (error) *error = "uart rx and tx must be paired";
      return false;
    }
    if (state.rxPin == state.txPin) {
      if (error) *error = "uart rx and tx must differ";
      return false;
    }
    if (state.dePin >= 0 &&
        !pinHasRoleCapability(board, (uint8_t)state.dePin, PORT_ROLE_UART_DE)) {
      if (error) *error = "uart de pin lacks output";
      return false;
    }
  }

  return true;
}

bool servicePinsFindUartChannel(const Port* ports, uint8_t count, const BoardInfo* board,
                                uint8_t channel, int8_t& rxPin, int8_t& txPin,
                                int8_t& dePin) {
  rxPin = -1;
  txPin = -1;
  dePin = -1;
  if (!ports || !board || !uartControllerUsable(board, channel)) return false;
  if (usbBridgeUsesChannel(ports, count, channel)) return false;

  bool found = false;
  for (uint8_t i = 0; i < count; i++) {
    const Port& port = ports[i];
    if (!isUartRole(port.role)) continue;
    if (port.channel != channel) continue;
    if (port.owner != PORT_OWNER_FREE) return false;
    if (!pinHasRoleCapability(board, port.gpio, port.role)) return false;
    if (port.role == PORT_ROLE_UART_RX) {
      if (rxPin >= 0) return false;
      rxPin = (int8_t)port.gpio;
    } else if (port.role == PORT_ROLE_UART_TX) {
      if (txPin >= 0) return false;
      txPin = (int8_t)port.gpio;
    } else {
      if (dePin >= 0) return false;
      dePin = (int8_t)port.gpio;
    }
    found = true;
  }

  if (!found) return false;
  if (rxPin < 0 || txPin < 0) return false;
  if (rxPin == txPin) return false;
  if (dePin >= 0 && !pinHasRoleCapability(board, (uint8_t)dePin, PORT_ROLE_UART_DE)) {
    return false;
  }
  return true;
}

uint8_t servicePinsUartChannels(const Port* ports, uint8_t count, const BoardInfo* board,
                                uint8_t* out, uint8_t maxChannels) {
  if (!ports || !board || !out || maxChannels == 0) return 0;
  uint8_t written = 0;
  for (uint8_t channel = 1; channel < 4 && written < maxChannels; channel++) {
    int8_t rx = -1;
    int8_t tx = -1;
    int8_t de = -1;
    if (servicePinsFindUartChannel(ports, count, board, channel, rx, tx, de)) {
      out[written++] = channel;
    }
  }
  return written;
}

bool servicePinsFindI2c(const Port* ports, uint8_t count, const BoardInfo* board,
                        uint8_t& sda, uint8_t& scl) {
  sda = 0;
  scl = 0;
  if (!ports || !board || !board->i2cSupported) return false;

  int8_t foundSda = -1;
  int8_t foundScl = -1;
  for (uint8_t i = 0; i < count; i++) {
    const Port& port = ports[i];
    if (!isI2cRole(port.role)) continue;
    if (port.owner != PORT_OWNER_I2C || port.channel != PORT_CHANNEL_I2C) return false;
    if (!pinHasRoleCapability(board, port.gpio, port.role)) return false;
    if (port.role == PORT_ROLE_I2C_SDA) {
      if (foundSda >= 0) return false;
      foundSda = (int8_t)port.gpio;
    } else {
      if (foundScl >= 0) return false;
      foundScl = (int8_t)port.gpio;
    }
  }
  if (foundSda < 0 || foundScl < 0 || foundSda == foundScl) return false;
  sda = (uint8_t)foundSda;
  scl = (uint8_t)foundScl;
  return true;
}
