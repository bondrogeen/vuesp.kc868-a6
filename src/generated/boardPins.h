#ifndef VUESP_GENERATED_BOARD_PINS_H
#define VUESP_GENERATED_BOARD_PINS_H

// AUTO-GENERATED from config/boards/*.yaml — do not edit by hand.
// Run: node scripts/generators/board-pins.mjs

#include <stdint.h>

// Only the active board map is compiled into firmware builds; host builds
// (without ESP platform macros) keep all boards for tests.
#if defined(ESP8266) && !defined(ESP32)
#define VUESP_BOARD_MAP_ACTIVE_ESP8266 1
#elif defined(ESP32) && !defined(ARDUINO_ESP32C3_DEV) && !defined(ARDUINO_ESP32S3_DEV)
#define VUESP_BOARD_MAP_ACTIVE_ESP32 1
#elif defined(ARDUINO_ESP32C3_DEV)
#define VUESP_BOARD_MAP_ACTIVE_ESP32_C3 1
#elif defined(ARDUINO_ESP32S3_DEV)
#define VUESP_BOARD_MAP_ACTIVE_ESP32_S3 1
#else
#define VUESP_BOARD_MAP_ACTIVE_ALL 1
#endif

enum BoardMapId : uint8_t {
  BOARD_MAP_ESP8266 = 0,
  BOARD_MAP_ESP32 = 1,
  BOARD_MAP_ESP32_C3 = 2,
  BOARD_MAP_ESP32_S3 = 3,
  BOARD_MAP_COUNT = 4,
};

enum BoardCapability : uint16_t {
  BOARD_CAP_INPUT = 1u << 0,
  BOARD_CAP_OUTPUT = 1u << 1,
  BOARD_CAP_BIDIRECTIONAL = 1u << 2,
  BOARD_CAP_ADC = 1u << 3,
  BOARD_CAP_DAC = 1u << 4,
  BOARD_CAP_PWM = 1u << 5,
  BOARD_CAP_ONEWIRE = 1u << 6,
  BOARD_CAP_INTERRUPT = 1u << 7,
  BOARD_CAP_UART_RX = 1u << 8,
  BOARD_CAP_UART_TX = 1u << 9,
  BOARD_CAP_I2C_SDA = 1u << 10,
  BOARD_CAP_I2C_SCL = 1u << 11,
};

struct BoardOccupied {
  uint8_t gpio;
  const char* reason;
};

struct BoardPin {
  uint8_t gpio;
  uint16_t caps;
  bool reserved;
  const char* reason;  // nullptr when not reserved
  const char* note;
};

struct BoardUart {
  uint8_t id;
  const char* name;
  bool system;
  bool tx;
  bool rx;
  bool txOnly;
  const char* note;
};

struct BoardInfo {
  BoardMapId id;
  const char* name;
  const char* const* boards;
  uint8_t boardCount;
  const char* note;
  bool i2cSupported;
  const uint32_t* i2cFrequencies;
  uint8_t i2cFrequencyCount;
  const char* i2cNote;
  int8_t i2cDefaultSda;
  int8_t i2cDefaultScl;
  const BoardUart* uarts;
  uint8_t uartCount;
  const BoardOccupied* occupied;
  uint8_t occupiedCount;
  const BoardPin* pins;
  uint8_t pinCount;
};

#if defined(VUESP_BOARD_MAP_ACTIVE_ESP8266) || defined(VUESP_BOARD_MAP_ACTIVE_ALL)
static const char* const kEsp8266Boards[] = {
    "esp8266",
};

static const uint32_t kEsp8266I2cFrequencies[] = {
    100000u,
    400000u,
};

static const BoardUart kEsp8266Uarts[] = {
    {0, "UART0", true, true, true, false, "System boot/console UART; default TX GPIO1 / RX GPIO3. Pins can be swapped to TX GPIO15 / RX GPIO13."},
    {1, "UART1", false, true, false, true, "TX-only on GPIO2. UART1 RX is not usable on ESP-12 flash modules."},
};

static const BoardOccupied kEsp8266Occupied[] = {
    {1, "system-uart"},
    {3, "system-uart"},
    {6, "flash"},
    {7, "flash"},
    {8, "flash"},
    {9, "flash"},
    {10, "flash"},
    {11, "flash"},
    {16, "rtc"},
};

static const BoardPin kEsp8266Pins[] = {
    {0, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: LOW at reset enters UART/flash boot mode. Software I2C only."},
    {1, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_TX), true, "system-uart", "UART0 TX (boot console); part of the system UART."},
    {2, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: must be HIGH at reset. UART1 TX-only; software I2C only."},
    {3, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX), true, "system-uart", "UART0 RX (boot console); part of the system UART."},
    {4, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Default I2C SDA (software I2C)."},
    {5, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Default I2C SCL (software I2C)."},
    {6, 0, true, "flash", "SPI flash pin (GPIO6-11); not usable."},
    {7, 0, true, "flash", "SPI flash pin (GPIO6-11); not usable."},
    {8, 0, true, "flash", "SPI flash pin (GPIO6-11); not usable."},
    {9, 0, true, "flash", "SPI flash pin (GPIO6-11); not usable."},
    {10, 0, true, "flash", "SPI flash pin (GPIO6-11); not usable."},
    {11, 0, true, "flash", "SPI flash pin (GPIO6-11); not usable."},
    {12, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "General-purpose pin; software I2C only."},
    {13, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "UART0 RX when UART0 pins are swapped (GPIO13/GPIO15); software I2C only."},
    {14, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "General-purpose pin; software I2C only."},
    {15, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: must be LOW at reset. UART0 TX when UART0 pins are swapped (GPIO13/GPIO15); software I2C only."},
    {16, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM), true, "rtc", "RTC wake/deep-sleep pin; no edge interrupts and no internal pull-up; reserved for RTC use."},
    {17, (uint16_t)(BOARD_CAP_ADC), false, nullptr, "A0 ADC input (Arduino pin 17); not a digital GPIO."},
};

static const BoardInfo kEsp8266Info = {
    BOARD_MAP_ESP8266,
    "ESP8266",
    kEsp8266Boards,
    1,
    "ESP8266 (ESP-12E/WROOM-02 class modules). GPIO0/2/15 are boot strapping pins; GPIO6-11 are SPI flash; GPIO16 is RTC/deep-sleep; A0 is exposed as Arduino pin 17 for ADC only. UART0 is the system console, UART1 is TX-only, there is no UART2.",
    true,
    kEsp8266I2cFrequencies,
    2,
    "Software (bit-banged) I2C; default SDA GPIO4 / SCL GPIO5. No dedicated hardware I2C peripheral.",
    4,
    5,
    kEsp8266Uarts,
    2,
    kEsp8266Occupied,
    9,
    kEsp8266Pins,
    18,
};
#endif

#if defined(VUESP_BOARD_MAP_ACTIVE_ESP32) || defined(VUESP_BOARD_MAP_ACTIVE_ALL)
static const char* const kEsp32Boards[] = {
    "esp32",
    "pico32",
};

static const uint32_t kEsp32I2cFrequencies[] = {
    100000u,
    400000u,
};

static const BoardUart kEsp32Uarts[] = {
    {0, "UART0", true, true, true, false, "Boot/console UART; default TX GPIO1 / RX GPIO3; remappable via the GPIO matrix."},
    {1, "UART1", false, true, true, false, "Default TX GPIO10 / RX GPIO9 are flash pins; remap via the GPIO matrix."},
    {2, "UART2", false, true, true, false, "Default TX GPIO17 / RX GPIO16; remappable via the GPIO matrix."},
};

static const BoardOccupied kEsp32Occupied[] = {
    {1, "system-uart"},
    {3, "system-uart"},
    {4, "board-i2c"},
    {6, "flash"},
    {7, "flash"},
    {8, "flash"},
    {9, "flash"},
    {10, "flash"},
    {11, "flash"},
    {15, "board-i2c"},
    {24, "unavailable"},
    {28, "unavailable"},
    {29, "unavailable"},
    {30, "unavailable"},
    {31, "unavailable"},
};

static const BoardPin kEsp32Pins[] = {
    {0, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: boot mode. ADC2 unavailable while Wi-Fi is active."},
    {1, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "system-uart", "UART0 TX (boot console)."},
    {2, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: must be HIGH at reset. ADC2 unavailable while Wi-Fi is active."},
    {3, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "system-uart", "UART0 RX (boot console)."},
    {4, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_I2C_SDA), true, "board-i2c", "Fixed I2C SDA (PCF8574 inputs/outputs and RTC); cannot be reassigned."},
    {5, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: sampled at reset. ADC2 unavailable while Wi-Fi is active."},
    {6, 0, true, "flash", "SPI flash (GPIO6-11); not usable."},
    {7, 0, true, "flash", "SPI flash (GPIO6-11); not usable."},
    {8, 0, true, "flash", "SPI flash (GPIO6-11); not usable."},
    {9, 0, true, "flash", "SPI flash (GPIO6-11); UART1 default RX (remap via GPIO matrix)."},
    {10, 0, true, "flash", "SPI flash (GPIO6-11); UART1 default TX (remap via GPIO matrix)."},
    {11, 0, true, "flash", "SPI flash (GPIO6-11); not usable."},
    {12, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping (MTDI): flash voltage selection; must be LOW at reset. ADC2 unavailable while Wi-Fi is active."},
    {13, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2 unavailable while Wi-Fi is active."},
    {14, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2 unavailable while Wi-Fi is active."},
    {15, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_I2C_SCL), true, "board-i2c", "Fixed I2C SCL (PCF8574 inputs/outputs and RTC); cannot be reassigned."},
    {16, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "UART2 default RX; may be used by PSRAM on WROVER modules."},
    {17, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "UART2 default TX; may be used by PSRAM on WROVER modules."},
    {18, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "VSPI SCK (common default)."},
    {19, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "VSPI MISO (common default)."},
    {20, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Valid on ESP32-PICO-D4; not exposed on common ESP32-WROOM-32 modules."},
    {21, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Default I2C SDA."},
    {22, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Default I2C SCL."},
    {23, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "VSPI MOSI (common default)."},
    {24, 0, true, "unavailable", "Not a valid GPIO on ESP32."},
    {25, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_DAC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2 / DAC1; ADC2 unavailable while Wi-Fi is active."},
    {26, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_DAC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2 / DAC2; ADC2 unavailable while Wi-Fi is active."},
    {27, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2 unavailable while Wi-Fi is active."},
    {28, 0, true, "unavailable", "Not a valid GPIO on ESP32."},
    {29, 0, true, "unavailable", "Not a valid GPIO on ESP32."},
    {30, 0, true, "unavailable", "Not a valid GPIO on ESP32."},
    {31, 0, true, "unavailable", "Not a valid GPIO on ESP32."},
    {32, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {33, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {34, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_ADC | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX), false, nullptr, "Input-only: no output, no internal pull-up/pull-down; ADC1."},
    {35, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_ADC | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX), false, nullptr, "Input-only: no output, no internal pull-up/pull-down; ADC1."},
    {36, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_ADC | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX), false, nullptr, "Input-only: no output, no internal pull-up/pull-down; ADC1."},
    {37, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_ADC | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX), false, nullptr, "Input-only: no output, no internal pull-up/pull-down; ADC1."},
    {38, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_ADC | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX), false, nullptr, "Input-only: no output, no internal pull-up/pull-down; ADC1."},
    {39, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_ADC | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX), false, nullptr, "Input-only: no output, no internal pull-up/pull-down; ADC1."},
};

static const BoardInfo kEsp32Info = {
    BOARD_MAP_ESP32,
    "ESP32",
    kEsp32Boards,
    2,
    "ESP32 and ESP32-PICO-D4 (pico32). GPIO6-11 are SPI flash; GPIO24 and GPIO28-31 are not valid GPIOs. GPIO34-39 are input-only. ADC2 pins cannot be used while Wi-Fi is active. UART0/1/2 are available; DAC is on GPIO25/26.",
    true,
    kEsp32I2cFrequencies,
    2,
    "Two hardware I2C controllers; KC868-A6 uses fixed SDA GPIO4 / SCL GPIO15 for the PCF8574 expanders and RTC.",
    4,
    15,
    kEsp32Uarts,
    3,
    kEsp32Occupied,
    15,
    kEsp32Pins,
    40,
};
#endif

#if defined(VUESP_BOARD_MAP_ACTIVE_ESP32_C3) || defined(VUESP_BOARD_MAP_ACTIVE_ALL)
static const char* const kEsp32C3Boards[] = {
    "esp32-c3-devkitm-1",
};

static const uint32_t kEsp32C3I2cFrequencies[] = {
    100000u,
    400000u,
};

static const BoardUart kEsp32C3Uarts[] = {
    {0, "UART0", true, true, true, false, "Boot/console UART; default TX GPIO21 / RX GPIO20; remappable via the GPIO matrix."},
    {1, "UART1", false, true, true, false, "Remappable via the GPIO matrix; no dedicated default pins."},
};

static const BoardOccupied kEsp32C3Occupied[] = {
    {11, "unavailable"},
    {12, "flash"},
    {13, "flash"},
    {14, "flash"},
    {15, "flash"},
    {16, "flash"},
    {17, "flash"},
    {18, "usb"},
    {19, "usb"},
    {20, "system-uart"},
    {21, "system-uart"},
};

static const BoardPin kEsp32C3Pins[] = {
    {0, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {1, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {2, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: sampled at reset. ADC1."},
    {3, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {4, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1; default SPI SCK."},
    {5, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; default SPI MISO."},
    {6, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Default SPI MOSI."},
    {7, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Default SPI SS."},
    {8, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: sampled at reset. Default I2C SDA; onboard RGB LED on ESP32-C3-DevKitM-1."},
    {9, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping/boot button: LOW at reset enters download mode. Default I2C SCL."},
    {10, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "General-purpose pin."},
    {11, 0, true, "unavailable", "GPIO11/VDD_SPI is not exposed on common ESP32-C3 modules."},
    {12, 0, true, "flash", "SPI flash (GPIO12-17); not usable."},
    {13, 0, true, "flash", "SPI flash (GPIO12-17); not usable."},
    {14, 0, true, "flash", "SPI flash (GPIO12-17); not usable."},
    {15, 0, true, "flash", "SPI flash (GPIO12-17); not usable."},
    {16, 0, true, "flash", "SPI flash (GPIO12-17); not usable."},
    {17, 0, true, "flash", "SPI flash (GPIO12-17); not usable."},
    {18, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "usb", "USB Serial/JTAG D- (GPIO18); reserved for USB CDC console/upload."},
    {19, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "usb", "USB Serial/JTAG D+ (GPIO19); reserved for USB CDC console/upload."},
    {20, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "system-uart", "UART0 RX (system console); default RX GPIO20."},
    {21, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "system-uart", "UART0 TX (system console); default TX GPIO21."},
};

static const BoardInfo kEsp32C3Info = {
    BOARD_MAP_ESP32_C3,
    "ESP32-C3",
    kEsp32C3Boards,
    1,
    "ESP32-C3 (esp32-c3-devkitm-1). GPIO12-17 are SPI flash; GPIO18/19 are USB Serial/JTAG; GPIO20/21 are UART0; GPIO11 (VDD_SPI) is not exposed on common modules. ADC on GPIO0-5; no DAC. GPIO2/8/9 are strapping pins.",
    true,
    kEsp32C3I2cFrequencies,
    2,
    "One hardware I2C controller; default SDA GPIO8 / SCL GPIO9; pins are routable via the GPIO matrix.",
    8,
    9,
    kEsp32C3Uarts,
    2,
    kEsp32C3Occupied,
    11,
    kEsp32C3Pins,
    22,
};
#endif

#if defined(VUESP_BOARD_MAP_ACTIVE_ESP32_S3) || defined(VUESP_BOARD_MAP_ACTIVE_ALL)
static const char* const kEsp32S3Boards[] = {
    "esp32-s3",
};

static const uint32_t kEsp32S3I2cFrequencies[] = {
    100000u,
    400000u,
};

static const BoardUart kEsp32S3Uarts[] = {
    {0, "UART0", true, true, true, false, "Boot/console UART; default TX GPIO43 / RX GPIO44; remappable via the GPIO matrix."},
    {1, "UART1", false, true, true, false, "Remappable via the GPIO matrix."},
    {2, "UART2", false, true, true, false, "Remappable via the GPIO matrix."},
};

static const BoardOccupied kEsp32S3Occupied[] = {
    {19, "usb"},
    {20, "usb"},
    {22, "unavailable"},
    {23, "unavailable"},
    {24, "unavailable"},
    {25, "unavailable"},
    {26, "flash"},
    {27, "flash"},
    {28, "flash"},
    {29, "flash"},
    {30, "flash"},
    {31, "flash"},
    {32, "flash"},
    {33, "psram"},
    {34, "psram"},
    {35, "psram"},
    {36, "psram"},
    {37, "psram"},
    {43, "system-uart"},
    {44, "system-uart"},
};

static const BoardPin kEsp32S3Pins[] = {
    {0, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: boot mode."},
    {1, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {2, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {3, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: JTAG signal source select; ADC1."},
    {4, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {5, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {6, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {7, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {8, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1; default I2C SDA."},
    {9, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1; default I2C SCL."},
    {10, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC1."},
    {11, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; use ADC1 when Wi-Fi is active."},
    {12, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; use ADC1 when Wi-Fi is active."},
    {13, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; use ADC1 when Wi-Fi is active."},
    {14, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; use ADC1 when Wi-Fi is active."},
    {15, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; use ADC1 when Wi-Fi is active."},
    {16, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; use ADC1 when Wi-Fi is active."},
    {17, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; use ADC1 when Wi-Fi is active."},
    {18, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "ADC2; use ADC1 when Wi-Fi is active."},
    {19, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "usb", "Native USB D- (GPIO19); reserved for USB OTG/CDC. ADC2."},
    {20, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_ADC | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "usb", "Native USB D+ (GPIO20); reserved for USB OTG/CDC. ADC2."},
    {21, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "No ADC on GPIO21."},
    {22, 0, true, "unavailable", "GPIO22-25 are not available on ESP32-S3."},
    {23, 0, true, "unavailable", "GPIO22-25 are not available on ESP32-S3."},
    {24, 0, true, "unavailable", "GPIO22-25 are not available on ESP32-S3."},
    {25, 0, true, "unavailable", "GPIO22-25 are not available on ESP32-S3."},
    {26, 0, true, "flash", "SPI flash (GPIO26-32) on ESP32-S3; not usable."},
    {27, 0, true, "flash", "SPI flash (GPIO26-32) on ESP32-S3; not usable."},
    {28, 0, true, "flash", "SPI flash (GPIO26-32) on ESP32-S3; not usable."},
    {29, 0, true, "flash", "SPI flash (GPIO26-32) on ESP32-S3; not usable."},
    {30, 0, true, "flash", "SPI flash (GPIO26-32) on ESP32-S3; not usable."},
    {31, 0, true, "flash", "SPI flash (GPIO26-32) on ESP32-S3; not usable."},
    {32, 0, true, "flash", "SPI flash (GPIO26-32) on ESP32-S3; not usable."},
    {33, 0, true, "psram", "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."},
    {34, 0, true, "psram", "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."},
    {35, 0, true, "psram", "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."},
    {36, 0, true, "psram", "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."},
    {37, 0, true, "psram", "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."},
    {38, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "No ADC."},
    {39, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "No ADC."},
    {40, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "No ADC."},
    {41, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "No ADC."},
    {42, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "No ADC."},
    {43, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "system-uart", "UART0 TX (boot console); default TX GPIO43."},
    {44, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), true, "system-uart", "UART0 RX (boot console); default RX GPIO44."},
    {45, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: VDD_SPI voltage selection; sampled at reset."},
    {46, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Strapping: sampled at reset."},
    {47, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "General-purpose pin."},
    {48, (uint16_t)(BOARD_CAP_INPUT | BOARD_CAP_OUTPUT | BOARD_CAP_BIDIRECTIONAL | BOARD_CAP_PWM | BOARD_CAP_ONEWIRE | BOARD_CAP_INTERRUPT | BOARD_CAP_UART_RX | BOARD_CAP_UART_TX | BOARD_CAP_I2C_SDA | BOARD_CAP_I2C_SCL), false, nullptr, "Onboard RGB LED on ESP32-S3-DevKitC-1."},
};

static const BoardInfo kEsp32S3Info = {
    BOARD_MAP_ESP32_S3,
    "ESP32-S3",
    kEsp32S3Boards,
    1,
    "ESP32-S3 (esp32-s3). GPIO19/20 are native USB; GPIO22-25 are not available; GPIO26-37 are flash/PSRAM; GPIO43/44 are UART0. ADC on GPIO1-20; no DAC. GPIO0/3/45/46 are strapping pins.",
    true,
    kEsp32S3I2cFrequencies,
    2,
    "Two hardware I2C controllers; default SDA GPIO8 / SCL GPIO9; pins are routable via the GPIO matrix.",
    8,
    9,
    kEsp32S3Uarts,
    3,
    kEsp32S3Occupied,
    20,
    kEsp32S3Pins,
    49,
};
#endif

#if defined(VUESP_BOARD_MAP_ACTIVE_ESP8266)
static const BoardInfo* const kBoardMaps[BOARD_MAP_COUNT] = {
    &kEsp8266Info,
    nullptr,
    nullptr,
    nullptr,
};

#elif defined(VUESP_BOARD_MAP_ACTIVE_ESP32)
static const BoardInfo* const kBoardMaps[BOARD_MAP_COUNT] = {
    nullptr,
    &kEsp32Info,
    nullptr,
    nullptr,
};

#elif defined(VUESP_BOARD_MAP_ACTIVE_ESP32_C3)
static const BoardInfo* const kBoardMaps[BOARD_MAP_COUNT] = {
    nullptr,
    nullptr,
    &kEsp32C3Info,
    nullptr,
};

#elif defined(VUESP_BOARD_MAP_ACTIVE_ESP32_S3)
static const BoardInfo* const kBoardMaps[BOARD_MAP_COUNT] = {
    nullptr,
    nullptr,
    nullptr,
    &kEsp32S3Info,
};

#else
static const BoardInfo* const kBoardMaps[BOARD_MAP_COUNT] = {
    &kEsp8266Info,
    &kEsp32Info,
    &kEsp32C3Info,
    &kEsp32S3Info,
};

#endif

static inline const BoardInfo* boardMapGet(BoardMapId id) {
  const uint8_t index = (uint8_t)id;
  return index < (uint8_t)BOARD_MAP_COUNT ? kBoardMaps[index] : nullptr;
}

static inline const BoardPin* boardMapFindPin(const BoardInfo& board, uint8_t gpio) {
  for (uint8_t i = 0; i < board.pinCount; i++) {
    if (board.pins[i].gpio == gpio) return &board.pins[i];
  }
  return nullptr;
}

static inline bool boardMapPinHasCapability(const BoardPin* pin, uint16_t capability) {
  return pin != nullptr && (pin->caps & capability) != 0;
}

#undef VUESP_BOARD_MAP_ACTIVE_ESP8266
#undef VUESP_BOARD_MAP_ACTIVE_ESP32
#undef VUESP_BOARD_MAP_ACTIVE_ESP32_C3
#undef VUESP_BOARD_MAP_ACTIVE_ESP32_S3
#undef VUESP_BOARD_MAP_ACTIVE_ALL

#endif
