#include "./gpioInternal.h"

#include "../generated/gpioConfig.h"
#include "../tasks/tasks.h"
#include "../utils/log.h"
#include "./servicePins.h"
#if VUESP_MODBUS
#include "../generated/modbusMapConfig.h"
#endif

#if defined(ESP8266)
// Usable pins from config/boards/esp8266.yaml; fixed system pins are listed
// disabled (mode=PORT_NONE, list=role=channel=owner=0) and cannot be edited.
Port ports[] = {
    {KEY_PORT, 4, 0, PORT_INPUT_PULLUP, GPIO_INTERRUPT_CHANGE, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF, GPIO_EVENT_ON},
    {KEY_PORT, 5, 0, PORT_INPUT_PULLUP, GPIO_INTERRUPT_CHANGE, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF, GPIO_EVENT_ON},
    {KEY_PORT, 12, 0, PORT_OUTPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 13, 255, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 14, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 17, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_ON},
    {KEY_PORT, 0, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 2, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 15, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    // Fixed system pins: UART0 TX, UART0 RX, RTC.
    {KEY_PORT, 1, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 3, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 16, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
};
#elif defined(ARDUINO_ESP32C3_DEV)
// Usable pins from config/boards/esp32-c3.yaml; fixed system pins are listed
// disabled (mode=PORT_NONE, list=role=channel=owner=0) and cannot be edited.
Port ports[] = {
    {KEY_PORT, 0, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 1, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 2, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 3, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 4, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_ON},
    {KEY_PORT, 5, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 6, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 7, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 8, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 9, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 10, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    // Fixed system pins: USB D-/D+, UART0 RX, UART0 TX.
    {KEY_PORT, 18, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 19, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 20, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 21, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
};
#elif defined(ARDUINO_ESP32S3_DEV)
// Usable pins from config/boards/esp32-s3.yaml; strapping, flash and PSRAM
// pins are omitted and fixed system pins are listed disabled. No DAC on S3;
// GPIO21/47 have no ADC either.
Port ports[] = {
    {KEY_PORT, 13, 0, PORT_INPUT_PULLUP, GPIO_INTERRUPT_CHANGE, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF, GPIO_EVENT_ON},
    {KEY_PORT, 14, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 6, 0, PORT_OUTPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 18, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 21, 0, PORT_PWM, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 47, 0, PORT_ONEWIRE, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 1, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 2, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 4, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 5, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 0, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 3, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 7, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 8, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 9, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 10, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 11, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 12, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 15, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 16, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 17, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 38, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 39, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 40, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 41, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 42, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 45, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 46, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 48, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    // Fixed system pins: USB D-/D+, UART0 TX, UART0 RX.
    {KEY_PORT, 19, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 20, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 43, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 44, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
};
#elif defined(ESP32)
// Usable pins from config/boards/esp32.yaml; fixed system pins are listed
// disabled (mode=PORT_NONE, list=role=channel=owner=0) and cannot be edited.
Port ports[] = {
    {KEY_PORT, 13, 0, PORT_INPUT_PULLUP, GPIO_INTERRUPT_CHANGE, PORT_INPUT_PULLUP, GPIO_DISABLED_ON},
    {KEY_PORT, 12, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 25, 0, PORT_DAC, GPIO_INTERRUPT_OFF, PORT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 26, 0, PORT_DAC, GPIO_INTERRUPT_OFF, PORT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 32, 0, PORT_ONEWIRE, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 33, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 34, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 35, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 36, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 39, 0, PORT_ADC, GPIO_INTERRUPT_OFF, PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 0, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 2, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 4, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 5, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 14, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 15, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 16, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 17, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 18, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 19, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 20, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 21, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 22, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 23, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC_AND_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 27, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_ALL_NOT_DAC, GPIO_DISABLED_OFF},
    {KEY_PORT, 37, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_INPUT | PORT_ADC, GPIO_DISABLED_OFF},
    {KEY_PORT, 38, 0, PORT_INPUT, GPIO_INTERRUPT_OFF, PORT_INPUT | PORT_ADC, GPIO_DISABLED_OFF},
    // Fixed system pins: UART0 TX, UART0 RX.
    {KEY_PORT, 1, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
    {KEY_PORT, 3, 0, PORT_NONE, GPIO_INTERRUPT_OFF, 0, GPIO_DISABLED_ON},
};
#endif

Fade fade;

static_assert(sizeof(ports) / sizeof(ports[0]) == PORTS_MAX && PORTS_MAX <= 64,
              "GPIO table must match runtime storage and interrupt masks");
int ports_len = PORTS_MAX;

// Pending configuration: CMD.CHANGE edits this draft instead of the active
// table; hardware is reconfigured only after CMD.SAVE persists it and the
// scheduled reboot. rebootAfterSave is set on a successful durable write.
static Port draft[PORTS_MAX];
static uint64_t edited = 0;
static bool rebootAfterSave = false;

// Sends the pending draft for edited pins or the active port otherwise. When
// the draft mode/role still matches the hardware, the live value is copied in
// and button gesture fields are mirrored (or cleared for non-buttons) so
// background updates do not clobber or contradict pending edits.
void sendPortState(uint8_t i) {
  if (edited & (UINT64_C(1) << i)) {
    if (draft[i].mode == ports[i].mode && draft[i].role == ports[i].role) {
      draft[i].value = ports[i].value;
      if (draft[i].isButton) {
        draft[i].isPressed = ports[i].isPressed;
        draft[i].count = ports[i].count;
        draft[i].pressStart = ports[i].pressStart;
        draft[i].valueOld = ports[i].valueOld;
      } else {
        draft[i].isPressed = 0;
        draft[i].count = 0;
        draft[i].pressStart = 0;
        draft[i].valueOld = 0;
      }
    }
    wsSendAll((uint8_t*)&draft[i], sizeof(draft[i]));
  } else {
    wsSendAll((uint8_t*)&ports[i], sizeof(ports[i]));
  }
}

void sanitizePort(uint8_t i) {
  Port& port = ports[i];
  port.command = 0;
  port.isPressed = 0;
  port.count = 0;
  port.valueOld = 0;
  port.pressStart = 0;
  clearPortRuntimeState(i);
}

void normalizeFixedPort(uint8_t i) {
  Port& port = ports[i];
  sanitizePort(i);
  port.value = 0;
  port.mode = PORT_NONE;
  port.interrupt = GPIO_INTERRUPT_OFF;
  port.list = 0;
  port.disabled = GPIO_DISABLED_ON;
  port.isButton = 0;
  const BoardInfo* board = servicePinsCurrentBoard();
  if (servicePinsPinIsFixedI2c(board, port.gpio)) {
    if (servicePinsPinSupportsRole(board, port.gpio, PORT_ROLE_I2C_SDA)) {
      port.role = PORT_ROLE_I2C_SDA;
      port.owner = PORT_OWNER_I2C;
    } else if (servicePinsPinSupportsRole(board, port.gpio, PORT_ROLE_I2C_SCL)) {
      port.role = PORT_ROLE_I2C_SCL;
      port.owner = PORT_OWNER_I2C;
    } else {
      port.role = PORT_ROLE_GPIO;
      port.owner = PORT_OWNER_FREE;
    }
    port.channel = PORT_CHANNEL_I2C;
    return;
  }
  port.role = PORT_ROLE_GPIO;
  port.channel = 0;
  port.owner = PORT_OWNER_FREE;
}

static int findPortIndex(uint8_t gpio) {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio == gpio) return i;
  }
  return -1;
}

Port* findPortByGpio(uint8_t gpio) {
  const int i = findPortIndex(gpio);
  return i < 0 ? nullptr : &ports[i];
}

bool isFixedGpio(uint8_t gpio) {
  return servicePinsPinIsFixed(servicePinsCurrentBoard(), gpio);
}

static bool setPortService(uint8_t gpio, uint8_t role, uint8_t channel, uint8_t owner,
                           bool force) {
  Port* portPtr = findPortByGpio(gpio);
  if (!portPtr) return false;
  if (isFixedGpio(gpio)) {
    const BoardInfo* board = servicePinsCurrentBoard();
    if (!force || !servicePinsPinIsFixedI2c(board, gpio) ||
        (role != PORT_ROLE_I2C_SDA && role != PORT_ROLE_I2C_SCL) ||
        !servicePinsPinSupportsRole(board, gpio, role)) {
      return false;
    }
  }
  if (!force && servicePinIsService(*portPtr)) return false;
  portPtr->role = role;
  portPtr->channel = channel;
  portPtr->owner = owner;
  servicePinNormalize(*portPtr);
  return true;
}

static bool uartChannelFree(uint8_t channel) {
  for (int i = 0; i < ports_len; i++) {
    const Port& p = ports[i];
    if (!servicePinIsService(p)) continue;
    if (p.channel == channel) return false;
  }
  return true;
}

#if VUESP_I2C
static void clearI2cRoles(uint8_t keepSda, uint8_t keepScl) {
  for (int i = 0; i < ports_len; i++) {
    Port& p = ports[i];
    if (p.gpio == keepSda || p.gpio == keepScl) continue;
    if (p.role != PORT_ROLE_I2C_SDA && p.role != PORT_ROLE_I2C_SCL) continue;
    p.role = PORT_ROLE_GPIO;
    p.channel = 0;
    p.owner = PORT_OWNER_FREE;
    if (p.mode == PORT_NONE) p.mode = PORT_INPUT;
    p.disabled = GPIO_DISABLED_OFF;
  }
}

static bool assignDefaultI2c(uint8_t sda, uint8_t scl, bool force = false) {
  const BoardInfo* board = servicePinsCurrentBoard();
  if (!board || !board->i2cSupported) return false;
  if (sda == scl) return false;
  if (!servicePinsPinSupportsRole(board, sda, PORT_ROLE_I2C_SDA)) return false;
  if (!servicePinsPinSupportsRole(board, scl, PORT_ROLE_I2C_SCL)) return false;
  Port* sdaPort = findPortByGpio(sda);
  Port* sclPort = findPortByGpio(scl);
  if (!sdaPort || !sclPort) return false;
  if (!force && (servicePinIsService(*sdaPort) || servicePinIsService(*sclPort))) {
    return false;
  }
  clearI2cRoles(sda, scl);
  if (!setPortService(sda, PORT_ROLE_I2C_SDA, PORT_CHANNEL_I2C, PORT_OWNER_I2C, true)) {
    return false;
  }
  if (!setPortService(scl, PORT_ROLE_I2C_SCL, PORT_CHANNEL_I2C, PORT_OWNER_I2C, true)) {
    return false;
  }
  return true;
}
#endif

static bool assignDefaultUart(uint8_t channel, uint8_t rxPin, uint8_t txPin,
                              int8_t dePin) {
  const BoardInfo* board = servicePinsCurrentBoard();
  if (!board) return false;
  if (rxPin == txPin) return false;
  if (dePin >= 0 && (dePin == rxPin || dePin == txPin)) return false;
  if (!servicePinsPinSupportsRole(board, rxPin, PORT_ROLE_UART_RX)) return false;
  if (!servicePinsPinSupportsRole(board, txPin, PORT_ROLE_UART_TX)) return false;
  if (dePin >= 0 && !servicePinsPinSupportsRole(board, (uint8_t)dePin, PORT_ROLE_UART_DE)) {
    return false;
  }

  const BoardUart* uart = nullptr;
  for (uint8_t i = 0; i < board->uartCount; i++) {
    if (board->uarts[i].id == channel) {
      uart = &board->uarts[i];
      break;
    }
  }
  if (!uart || uart->system || uart->txOnly || !uart->rx || !uart->tx) return false;

  Port* rxPort = findPortByGpio(rxPin);
  Port* txPort = findPortByGpio(txPin);
  Port* dePort = dePin >= 0 ? findPortByGpio((uint8_t)dePin) : nullptr;
  if (!rxPort || !txPort) return false;
  if (dePin >= 0 && !dePort) return false;
  if (servicePinIsService(*rxPort) || servicePinIsService(*txPort) ||
      (dePort && servicePinIsService(*dePort))) {
    return false;
  }
  if (!uartChannelFree(channel)) return false;

  setPortService(rxPin, PORT_ROLE_UART_RX, channel, PORT_OWNER_FREE, true);
  setPortService(txPin, PORT_ROLE_UART_TX, channel, PORT_OWNER_FREE, true);
  if (dePort) setPortService((uint8_t)dePin, PORT_ROLE_UART_DE, channel, PORT_OWNER_FREE, true);
  return true;
}

static void markUsbBridgePins() {
#if VUESP_USB
  setPortService(VUESP_USB_UART_RX, PORT_ROLE_UART_RX, 1, PORT_OWNER_USB_BRIDGE, true);
  setPortService(VUESP_USB_UART_TX, PORT_ROLE_UART_TX, 1, PORT_OWNER_USB_BRIDGE, true);
  setPortService(VUESP_USB_UART_EN, PORT_ROLE_GPIO, 1, PORT_OWNER_USB_BRIDGE, true);
  setPortService(VUESP_USB_UART_BOOT, PORT_ROLE_GPIO, 1, PORT_OWNER_USB_BRIDGE, true);
#endif
}

#if VUESP_MODBUS
static bool assignModbusUart(uint8_t rxPin, uint8_t txPin, int8_t dePin) {
  const BoardInfo* board = servicePinsCurrentBoard();
  if (!board) return false;
  if (assignDefaultUart(1, rxPin, txPin, dePin)) return true;
  for (uint8_t i = 0; i < board->uartCount; i++) {
    const BoardUart& uart = board->uarts[i];
    if (uart.id == 0 || uart.id == 1 || uart.system || uart.txOnly || !uart.rx ||
        !uart.tx) {
      continue;
    }
    if (assignDefaultUart(uart.id, rxPin, txPin, dePin)) return true;
  }
  return false;
}
#endif

static void applyDefaultServicePins() {
#if VUESP_SERIAL && defined(SERIAL_RX_PIN) && defined(SERIAL_TX_PIN)
  assignDefaultUart(2, SERIAL_RX_PIN, SERIAL_TX_PIN, -1);
#endif
#if VUESP_MODBUS
  const uint8_t rxPin = MODBUS_MAP_DEFAULT_RX;
  const uint8_t txPin = MODBUS_MAP_DEFAULT_TX;
  const int8_t dePin = (int8_t)MODBUS_MAP_DEFAULT_DE;
  if (!assignModbusUart(rxPin, txPin, dePin)) {
#if VUESP_LOG_LEVEL >= 1
    VUESP_LOG(1, "[ports] modbus uart not assigned (rx %u, tx %u, de %d)\n",
              (unsigned)rxPin, (unsigned)txPin, (int)dePin);
#endif
  }
#endif
#if VUESP_I2C
  // KC868-A6 board I2C: PCF8574 inputs/outputs (0x22/0x24) and DS3231 RTC.
  assignDefaultI2c(4, 15);
#endif
}

void gpioReservePin(uint8_t gpio) {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio != gpio) continue;
    const uint8_t mode = ports[i].mode;
    const uint8_t interrupt = ports[i].interrupt;
    if ((mode == PORT_INPUT || mode == PORT_INPUT_PULLUP) && interrupt != GPIO_INTERRUPT_OFF) {
      detachInterrupt(digitalPinToInterrupt(gpio));
    }
    sanitizePort(i);
    ports[i].mode = PORT_NONE;
    ports[i].disabled = GPIO_DISABLED_ON;
    ports[i].interrupt = GPIO_INTERRUPT_OFF;
    ports[i].isButton = 0;
    return;
  }
}

uint32_t lastLoopInterrupt = 0;
uint32_t lastTimeADC = 0;
uint32_t isADC = 0;

uint8_t pinModeOf(uint8_t mode) {
  switch (mode) {
    case PORT_OUTPUT:
      return OUTPUT;
    case PORT_INPUT_PULLUP:
      return INPUT_PULLUP;
    case PORT_OUTPUT_OPEN_DRAIN:
      return OUTPUT_OPEN_DRAIN;
    default:
      return INPUT;
  }
}

bool isInputMode(const Port& port) {
  return port.mode == PORT_INPUT || port.mode == PORT_INPUT_PULLUP;
}

bool isInterruptInput(const Port& port) {
  return isInputMode(port) && port.interrupt != GPIO_INTERRUPT_OFF;
}

void initGPIO() {
  clearOneWireBuses();
  gpioInterruptReset();
  edited = 0;

  for (uint8_t i = 0; i < ports_len; i++) {
    if (servicePinIsService(ports[i]) || isFixedGpio(ports[i].gpio)) continue;
    if (ports[i].mode == PORT_NONE) continue;
    if (ports[i].mode == PORT_ONEWIRE) {
      if (!addOneWireBus(ports[i].gpio)) {
#if VUESP_LOG_LEVEL >= 1
        VUESP_LOG(1, "[onewire] too many buses, skip gpio %u\n", (unsigned)ports[i].gpio);
#endif
      }
      continue;
    }
    if (ports[i].mode == PORT_PWM) {
      pinMode(ports[i].gpio, OUTPUT);
      analogWrite(ports[i].gpio, ports[i].value);
    } else if (ports[i].mode == PORT_ADC) {
      pinMode(ports[i].gpio, INPUT);
      ports[i].value = analogRead(ports[i].gpio);
      isADC = 1;
    } else if (ports[i].mode == PORT_DAC) {
#if defined(ESP32) && !defined(ARDUINO_ESP32C3_DEV) && !defined(ARDUINO_ESP32S3_DEV)
      dacWrite(ports[i].gpio, ports[i].value);
#endif
    } else {
      if (isInputMode(ports[i]) && ports[i].isButton) {
        ports[i].interrupt = GPIO_INTERRUPT_CHANGE;
      }
      if (isInterruptInput(ports[i])) {
        setupInterruptInput(i);
      } else {
        pinMode(ports[i].gpio, pinModeOf(ports[i].mode));
        if (ports[i].mode == PORT_OUTPUT || ports[i].mode == PORT_OUTPUT_OPEN_DRAIN) {
          digitalWrite(ports[i].gpio, ports[i].value);
        }
        ports[i].value = digitalRead(ports[i].gpio);
        ports[i].valueOld = ports[i].value;
      }
    }
  }
}

bool usesChangeInterrupt(const Port& input) {
  return isInputMode(input) && input.interrupt == GPIO_INTERRUPT_CHANGE;
}

void getAll() {
  for (int i = 0; i < ports_len; i++) {
    if (isFixedGpio(ports[i].gpio) || ports[i].mode == PORT_NONE || usesChangeInterrupt(ports[i])) {
      sendPortState(i);
      continue;
    }
    if (ports[i].mode == PORT_PWM || ports[i].mode == PORT_ONEWIRE || ports[i].mode == PORT_DAC) {
    } else if (ports[i].mode == PORT_ADC) {
      ports[i].value = analogRead(ports[i].gpio);
    } else {
      ports[i].value = digitalRead(ports[i].gpio);
    }
    sendPortState(i);
  }
}

void getADC() {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].mode == PORT_ADC) {
      ports[i].value = analogRead(ports[i].gpio);
      sendPortState(i);
    }
  }
}

void updatePort() {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio != port.gpio) continue;
    Port& target = ports[i];
    if (isFixedGpio(target.gpio)) {
      sendPortState(i);
      return;
    }
    // First touch: the draft starts as a copy of the active port, then the
    // request patches its config fields. Nothing is applied to hardware —
    // the change takes effect after CMD.SAVE persists it and the reboot.
    if (!(edited & (UINT64_C(1) << i))) {
      draft[i] = ports[i];
      edited |= UINT64_C(1) << i;
    }
    Port& d = draft[i];
    const bool wasService = servicePinIsService(d);
    // Safe default on mode/role changes: a pending output must not carry a
    // stale level (e.g. pulled-up input or ADC count) onto the pin.
    if (d.mode != port.mode || d.role != port.role) d.value = 0;
    d.role = port.role;
    d.channel = port.channel;
    d.owner = port.owner;
    d.mode = port.mode;
    d.interrupt = port.interrupt;
    d.isButton = port.isButton;
    d.debounce = port.debounce;
    if (d.gpio == GPIO_BOARD_IRQ_PIN) d.debounce = 0;
    d.disabled = port.disabled;
    if (servicePinIsService(d)) {
      servicePinNormalize(d);
    } else if (wasService) {
      if (d.mode == PORT_NONE) d.mode = PORT_INPUT;
      d.disabled = 0;
    }
    if (!usesChangeInterrupt(d)) d.isButton = 0;
    sendPortState(i);
    return;
  }
  wsSendAll((uint8_t*)&port, sizeof(port));
}

void updatePort(uint8_t gpio, uint16_t value) {
  const int i = findPortIndex(gpio);
  if (i < 0) return;
  if (servicePinIsService(ports[i]) || isFixedGpio(gpio)) return;
  ports[i].value = value;
  sendPortState((uint8_t)i);
}

// Writes a level to the pin according to its mode; inputs, ADC and OneWire
// pins are never written. Returns false for modes with no writable output.
static bool writePortValue(uint8_t gpio, uint16_t value, uint8_t mode) {
  switch (mode) {
    case PORT_PWM:
      analogWrite(gpio, value);
      return true;
    case PORT_OUTPUT:
    case PORT_OUTPUT_OPEN_DRAIN:
      digitalWrite(gpio, value);
      return true;
    case PORT_DAC:
#if defined(ESP32) && !defined(ARDUINO_ESP32C3_DEV) && !defined(ARDUINO_ESP32S3_DEV)
      dacWrite(gpio, value);
#endif
      return true;
    default:
      return false;
  }
}

void setValue(uint8_t gpio, uint16_t value, uint8_t mode) {
  Port* target = findPortByGpio(gpio);
  if (!target || servicePinIsService(*target) || isFixedGpio(gpio)) return;
  writePortValue(gpio, value, mode);
}

void setValue(uint8_t gpio, uint16_t value) {
  Port* target = findPortByGpio(gpio);
  if (!target || servicePinIsService(*target) || isFixedGpio(gpio)) return;
  writePortValue(gpio, value, target->mode);
}

uint16_t getValue(uint8_t gpio, uint16_t& value) {
  for (int i = 0; i < ports_len; i++) {
    if (ports[i].gpio == gpio) {
      if (servicePinIsService(ports[i]) || isFixedGpio(gpio)) return false;
      if (isInterruptInput(ports[i]) && ports[i].interrupt != GPIO_INTERRUPT_CHANGE) {
        // One-sided edges are delivered as events; report the actual level.
        value = digitalRead(ports[i].gpio);
      } else {
        value = ports[i].value;
      }
      return true;
    }
  }
  return false;
}

void setValueUpdate() {
  const int i = findPortIndex(port.gpio);
  if (i < 0 || isFixedGpio(port.gpio) || servicePinIsService(port)) {
    if (i >= 0) sendPortState((uint8_t)i);
    return;
  }
  Port* target = &ports[i];
  if ((edited & (UINT64_C(1) << i)) &&
      (draft[i].mode != target->mode || draft[i].role != target->role)) {
    // Edited mode/role differs from what runs on hardware: only stage the
    // proposed value for output-capable nonservice drafts; applied after
    // save + reboot.
    if (!servicePinIsService(draft[i]) &&
        (draft[i].mode == PORT_OUTPUT || draft[i].mode == PORT_OUTPUT_OPEN_DRAIN ||
         draft[i].mode == PORT_PWM || draft[i].mode == PORT_DAC)) {
      draft[i].value = port.value;
    }
    sendPortState((uint8_t)i);
    return;
  }
  if (servicePinIsService(*target)) {
    sendPortState((uint8_t)i);
    return;
  }
  writePortValue(target->gpio, port.value, target->mode);
  // Value-only request: update the stored level for writable/readable modes,
  // never overwrite interrupt input state or mode/config fields.
  switch (target->mode) {
    case PORT_ADC:
      target->value = analogRead(target->gpio);
      break;
    case PORT_PWM:
    case PORT_DAC:
      target->value = port.value;
      break;
    case PORT_OUTPUT:
    case PORT_OUTPUT_OPEN_DRAIN:
      target->value = digitalRead(target->gpio);
      break;
    default:
      break;
  }
  sendPortState(i);
}

void stateChangeProvider(uint8_t gpio, uint16_t value) {
  updatePort(gpio, value);
}

bool portProvider(uint8_t gpio, uint8_t action, uint16_t& value) {
  switch (action) {
    case PORT_READ:
      return getValue(gpio, value);
    case PORT_WRITE: {
      Port* target = findPortByGpio(gpio);
      if (!target || servicePinIsService(*target) || isFixedGpio(gpio)) return false;
      return writePortValue(gpio, value, target->mode);
    }
  }
  return false;
}

#if VUESP_SCRIPT
bool fadeHandler(uint8_t paramCount, const Value* params, Value& result, void* userData) {
  if (paramCount < 3) return false;
  const uint32_t port = params[0].uintVal;
  const uint32_t value = params[1].uintVal;
  const uint32_t time = params[2].uintVal;
  result.type = VAL_INT;
  result.intVal = fade.start(port, value, time);
  return true;
}
#endif

void setupGPIO() {
#if VUESP_SCRIPT
  bytecodeService.vm().setStateChangeProvider(stateChangeProvider);
  bytecodeService.vm().setPortProvider(portProvider);
  bytecodeService.vm().registerFunction(1, fadeHandler);
  bytecodeService.vm().registerFunction(14, dsHandler);
  bytecodeService.vm().registerFunction(15, dsCountHandler);
#endif

  fade.init(5, 3);
  fade.setDataProvider(portProvider);
  fade.setStateChangeProvider(stateChangeProvider);
}

static void applyPinOverrides() {
  for (uint8_t i = 0; i < kPinOverrideCount; i++) {
    const PinOverride& override = kPinOverrides[i];
    for (int j = 0; j < ports_len; j++) {
      if (ports[j].gpio != override.gpio) continue;
      if (isFixedGpio(ports[j].gpio)) break;
      ports[j].mode = override.mode;
      ports[j].interrupt = override.interrupt;
      ports[j].disabled = override.disabled;
      ports[j].isButton = override.isButton;
      if (override.hasValue) ports[j].value = override.value;
      break;
    }
  }
}

void setupFirstGPIO() {
  applyPinOverrides();
  for (int i = 0; i < ports_len; i++) {
    ports[i].debounce = (ports[i].gpio == GPIO_BOARD_IRQ_PIN) ? 0 : 1;
  }
  TConfigStatus status = TConfigStatus::NotFound;
  const bool savedApplied = loadSavedPorts(status);
  const bool applyDefaults = !savedApplied;
  if (applyDefaults) {
#if VUESP_LOG_LEVEL >= 1
    if (status != TConfigStatus::NotFound) {
      VUESP_LOG(1, "[config] ports read: %d\n", (int)status);
    }
#endif
  }

  markUsbBridgePins();
  if (applyDefaults) applyDefaultServicePins();

  for (int i = 0; i < ports_len; i++) {
    if (isFixedGpio(ports[i].gpio)) {
      normalizeFixedPort(i);
    } else if (servicePinIsService(ports[i])) {
      servicePinNormalize(ports[i]);
    }
  }

  const char* error = nullptr;
  if (!servicePinsValidate(ports, (uint8_t)ports_len, servicePinsCurrentBoard(), &error)) {
#if VUESP_LOG_LEVEL >= 1
    VUESP_LOG(1, "[ports] invalid config: %s\n", error ? error : "unknown");
#endif
  }
  initGPIO();
}

static void handlePortCommand() {
  if (port.command == CMD_SAVE) {
    // Unedited entries mirror the active table; edited ones keep the pending
    // config but refresh the live value while the mode is unchanged.
    for (int i = 0; i < ports_len; i++) {
      if (!(edited & (UINT64_C(1) << i))) {
        draft[i] = ports[i];
      } else if (draft[i].mode == ports[i].mode) {
        draft[i].value = ports[i].value;
      }
      if (!isFixedGpio(draft[i].gpio) && servicePinIsService(draft[i])) {
        servicePinNormalize(draft[i]);
      }
    }
    const char* error = nullptr;
    if (!servicePinsValidate(draft, (uint8_t)ports_len, servicePinsCurrentBoard(),
                             &error)) {
#if VUESP_LOG_LEVEL >= 1
      VUESP_LOG(1, "[ports] save rejected: %s\n", error ? error : "unknown");
#endif
    } else {
      const TConfigStatus status = savePorts(draft);
      if (status == TConfigStatus::Ok) {
        rebootAfterSave = true;
      }
#if VUESP_LOG_LEVEL >= 1
      if (status != TConfigStatus::Ok) {
        VUESP_LOG(1, "[config] ports write: %d\n", (int)status);
      }
#endif
    }
  }
  if (port.command == CMD_SET) setValueUpdate();
  if (port.command == CMD_GET_ALL) getAll();
  if (port.command == CMD_CHANGE) updatePort();
  port.command = 0;
  tasks[KEY_PORT] = 0;
}

static void processADC(uint32_t now) {
  if (isADC && now - lastTimeADC > 5000) {
    lastTimeADC = now;
    getADC();
  }
}

void loopGPIO(uint32_t now) {
  // Reboot once the saved config is durably flushed (main.cpp retries the
  // flush); rejected saves never reach this point.
  if (rebootAfterSave && !configStore.dirty()) {
    tasks[KEY_REBOOT] = true;
    rebootAfterSave = false;
  }

  fade.loop(now);
  processInterrupts(now);

  if (now - lastLoopInterrupt > REPEAT_INTERVAL) {
    lastLoopInterrupt = now;
    loopInterrupt(now);
  }

  flushDirtyPorts(now);
  processDallas(now);
  processADC(now);

  if (tasks[KEY_PORT]) handlePortCommand();
}