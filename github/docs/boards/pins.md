<!-- AUTO-GENERATED from config/boards/*.yaml — do not edit by hand. -->
<!-- Run: node scripts/generators/board-pins.mjs -->

# Карта пинов плат

Единая карта доступных GPIO и периферии для всех поддерживаемых плат.
`config/boards/*.yaml` — источник истины для веб-фильтрации выбора пинов
(I2C/UART/ADC/PWM/OneWire и т.д.) и для валидации в прошивке.

- Исходные описания и формат: [`config/boards/README.md`](../../../config/boards/README.md);
- веб: `vue/src/generated/boardPins.ts` (`BOARD_MAPS`, `filterBoardPins`, `boardHasPinCapability`);
- прошивка: `src/generated/boardPins.h` (`BoardInfo`, `BoardPin`, `BoardUart`);
- перегенерация: `cd vue && npm run board-pins`, проверка: `npm run board-pins:check`.

## Сводка

| Карта | `project.board` | UART | I2C | Занято пинов |
| --- | --- | --- | --- | --- |
| `esp8266` | `esp8266` | UART0 (system), UART1 (TX only) | 100 кГц, 400 кГц | 9 |
| `esp32` | `esp32`, `pico32` | UART0 (system), UART1, UART2 | 100 кГц, 400 кГц | 15 |
| `esp32-c3` | `esp32-c3-devkitm-1` | UART0 (system), UART1 | 100 кГц, 400 кГц | 11 |
| `esp32-s3` | `esp32-s3` | UART0 (system), UART1, UART2 | 100 кГц, 400 кГц | 20 |

## ESP8266 (`esp8266`)

Платы: `esp8266`.

ESP8266 (ESP-12E/WROOM-02 class modules). GPIO0/2/15 are boot strapping pins; GPIO6-11 are SPI flash; GPIO16 is RTC/deep-sleep; A0 is exposed as Arduino pin 17 for ADC only. UART0 is the system console, UART1 is TX-only, there is no UART2.

### UART

| ID | Контроллер | Системный | TX | RX | Только TX | Примечание |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | UART0 | да | да | да | нет | System boot/console UART; default TX GPIO1 / RX GPIO3. Pins can be swapped to TX GPIO15 / RX GPIO13. |
| 1 | UART1 | нет | да | нет | да | TX-only on GPIO2. UART1 RX is not usable on ESP-12 flash modules. |

### I2C

Поддержка: да. Допустимые частоты: 100 кГц (100000 Гц), 400 кГц (400000 Гц).

Software (bit-banged) I2C; default SDA GPIO4 / SCL GPIO5. No dedicated hardware I2C peripheral.

### Занятые пины

| GPIO | Причина | Примечание |
| --- | --- | --- |
| 1 | system-uart | UART0 TX (boot console); part of the system UART. |
| 3 | system-uart | UART0 RX (boot console); part of the system UART. |
| 6 | flash | SPI flash pin (GPIO6-11); not usable. |
| 7 | flash | SPI flash pin (GPIO6-11); not usable. |
| 8 | flash | SPI flash pin (GPIO6-11); not usable. |
| 9 | flash | SPI flash pin (GPIO6-11); not usable. |
| 10 | flash | SPI flash pin (GPIO6-11); not usable. |
| 11 | flash | SPI flash pin (GPIO6-11); not usable. |
| 16 | rtc | RTC wake/deep-sleep pin; no edge interrupts and no internal pull-up; reserved for RTC use. |

### Пины

| GPIO | Reserved | Причина | Capabilities | Примечание |
| --- | --- | --- | --- | --- |
| 0 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `i2c_sda`, `i2c_scl` | Strapping: LOW at reset enters UART/flash boot mode. Software I2C only. |
| 1 | да | system-uart | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_tx` | UART0 TX (boot console); part of the system UART. |
| 2 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: must be HIGH at reset. UART1 TX-only; software I2C only. |
| 3 | да | system-uart | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx` | UART0 RX (boot console); part of the system UART. |
| 4 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `i2c_sda`, `i2c_scl` | Default I2C SDA (software I2C). |
| 5 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `i2c_sda`, `i2c_scl` | Default I2C SCL (software I2C). |
| 6 | да | flash | — | SPI flash pin (GPIO6-11); not usable. |
| 7 | да | flash | — | SPI flash pin (GPIO6-11); not usable. |
| 8 | да | flash | — | SPI flash pin (GPIO6-11); not usable. |
| 9 | да | flash | — | SPI flash pin (GPIO6-11); not usable. |
| 10 | да | flash | — | SPI flash pin (GPIO6-11); not usable. |
| 11 | да | flash | — | SPI flash pin (GPIO6-11); not usable. |
| 12 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `i2c_sda`, `i2c_scl` | General-purpose pin; software I2C only. |
| 13 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `i2c_sda`, `i2c_scl` | UART0 RX when UART0 pins are swapped (GPIO13/GPIO15); software I2C only. |
| 14 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `i2c_sda`, `i2c_scl` | General-purpose pin; software I2C only. |
| 15 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: must be LOW at reset. UART0 TX when UART0 pins are swapped (GPIO13/GPIO15); software I2C only. |
| 16 | да | rtc | `input`, `output`, `bidirectional`, `pwm` | RTC wake/deep-sleep pin; no edge interrupts and no internal pull-up; reserved for RTC use. |
| 17 | нет | — | `adc` | A0 ADC input (Arduino pin 17); not a digital GPIO. |

## ESP32 (`esp32`)

Платы: `esp32`, `pico32`.

ESP32 and ESP32-PICO-D4 (pico32). GPIO6-11 are SPI flash; GPIO24 and GPIO28-31 are not valid GPIOs. GPIO34-39 are input-only. ADC2 pins cannot be used while Wi-Fi is active. UART0/1/2 are available; DAC is on GPIO25/26.

### UART

| ID | Контроллер | Системный | TX | RX | Только TX | Примечание |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | UART0 | да | да | да | нет | Boot/console UART; default TX GPIO1 / RX GPIO3; remappable via the GPIO matrix. |
| 1 | UART1 | нет | да | да | нет | Default TX GPIO10 / RX GPIO9 are flash pins; remap via the GPIO matrix. |
| 2 | UART2 | нет | да | да | нет | Default TX GPIO17 / RX GPIO16; remappable via the GPIO matrix. |

### I2C

Поддержка: да. Допустимые частоты: 100 кГц (100000 Гц), 400 кГц (400000 Гц).

Two hardware I2C controllers; KC868-A6 uses fixed SDA GPIO4 / SCL GPIO15 for the PCF8574 expanders and RTC.

### Занятые пины

| GPIO | Причина | Примечание |
| --- | --- | --- |
| 1 | system-uart | UART0 TX (boot console). |
| 3 | system-uart | UART0 RX (boot console). |
| 4 | board-i2c | Fixed I2C SDA (PCF8574 inputs/outputs and RTC); cannot be reassigned. |
| 6 | flash | SPI flash (GPIO6-11); not usable. |
| 7 | flash | SPI flash (GPIO6-11); not usable. |
| 8 | flash | SPI flash (GPIO6-11); not usable. |
| 9 | flash | SPI flash (GPIO6-11); UART1 default RX (remap via GPIO matrix). |
| 10 | flash | SPI flash (GPIO6-11); UART1 default TX (remap via GPIO matrix). |
| 11 | flash | SPI flash (GPIO6-11); not usable. |
| 15 | board-i2c | Fixed I2C SCL (PCF8574 inputs/outputs and RTC); cannot be reassigned. |
| 24 | unavailable | Not a valid GPIO on ESP32. |
| 28 | unavailable | Not a valid GPIO on ESP32. |
| 29 | unavailable | Not a valid GPIO on ESP32. |
| 30 | unavailable | Not a valid GPIO on ESP32. |
| 31 | unavailable | Not a valid GPIO on ESP32. |

### Пины

| GPIO | Reserved | Причина | Capabilities | Примечание |
| --- | --- | --- | --- | --- |
| 0 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: boot mode. ADC2 unavailable while Wi-Fi is active. |
| 1 | да | system-uart | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | UART0 TX (boot console). |
| 2 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: must be HIGH at reset. ADC2 unavailable while Wi-Fi is active. |
| 3 | да | system-uart | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | UART0 RX (boot console). |
| 4 | да | board-i2c | `input`, `output`, `bidirectional`, `i2c_sda` | Fixed I2C SDA (PCF8574 inputs/outputs and RTC); cannot be reassigned. |
| 5 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: sampled at reset. ADC2 unavailable while Wi-Fi is active. |
| 6 | да | flash | — | SPI flash (GPIO6-11); not usable. |
| 7 | да | flash | — | SPI flash (GPIO6-11); not usable. |
| 8 | да | flash | — | SPI flash (GPIO6-11); not usable. |
| 9 | да | flash | — | SPI flash (GPIO6-11); UART1 default RX (remap via GPIO matrix). |
| 10 | да | flash | — | SPI flash (GPIO6-11); UART1 default TX (remap via GPIO matrix). |
| 11 | да | flash | — | SPI flash (GPIO6-11); not usable. |
| 12 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping (MTDI): flash voltage selection; must be LOW at reset. ADC2 unavailable while Wi-Fi is active. |
| 13 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2 unavailable while Wi-Fi is active. |
| 14 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2 unavailable while Wi-Fi is active. |
| 15 | да | board-i2c | `input`, `output`, `bidirectional`, `i2c_scl` | Fixed I2C SCL (PCF8574 inputs/outputs and RTC); cannot be reassigned. |
| 16 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | UART2 default RX; may be used by PSRAM on WROVER modules. |
| 17 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | UART2 default TX; may be used by PSRAM on WROVER modules. |
| 18 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | VSPI SCK (common default). |
| 19 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | VSPI MISO (common default). |
| 20 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Valid on ESP32-PICO-D4; not exposed on common ESP32-WROOM-32 modules. |
| 21 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Default I2C SDA. |
| 22 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Default I2C SCL. |
| 23 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | VSPI MOSI (common default). |
| 24 | да | unavailable | — | Not a valid GPIO on ESP32. |
| 25 | нет | — | `input`, `output`, `bidirectional`, `adc`, `dac`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2 / DAC1; ADC2 unavailable while Wi-Fi is active. |
| 26 | нет | — | `input`, `output`, `bidirectional`, `adc`, `dac`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2 / DAC2; ADC2 unavailable while Wi-Fi is active. |
| 27 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2 unavailable while Wi-Fi is active. |
| 28 | да | unavailable | — | Not a valid GPIO on ESP32. |
| 29 | да | unavailable | — | Not a valid GPIO on ESP32. |
| 30 | да | unavailable | — | Not a valid GPIO on ESP32. |
| 31 | да | unavailable | — | Not a valid GPIO on ESP32. |
| 32 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 33 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 34 | нет | — | `input`, `adc`, `interrupt`, `uart_rx` | Input-only: no output, no internal pull-up/pull-down; ADC1. |
| 35 | нет | — | `input`, `adc`, `interrupt`, `uart_rx` | Input-only: no output, no internal pull-up/pull-down; ADC1. |
| 36 | нет | — | `input`, `adc`, `interrupt`, `uart_rx` | Input-only: no output, no internal pull-up/pull-down; ADC1. |
| 37 | нет | — | `input`, `adc`, `interrupt`, `uart_rx` | Input-only: no output, no internal pull-up/pull-down; ADC1. |
| 38 | нет | — | `input`, `adc`, `interrupt`, `uart_rx` | Input-only: no output, no internal pull-up/pull-down; ADC1. |
| 39 | нет | — | `input`, `adc`, `interrupt`, `uart_rx` | Input-only: no output, no internal pull-up/pull-down; ADC1. |

## ESP32-C3 (`esp32-c3`)

Платы: `esp32-c3-devkitm-1`.

ESP32-C3 (esp32-c3-devkitm-1). GPIO12-17 are SPI flash; GPIO18/19 are USB Serial/JTAG; GPIO20/21 are UART0; GPIO11 (VDD_SPI) is not exposed on common modules. ADC on GPIO0-5; no DAC. GPIO2/8/9 are strapping pins.

### UART

| ID | Контроллер | Системный | TX | RX | Только TX | Примечание |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | UART0 | да | да | да | нет | Boot/console UART; default TX GPIO21 / RX GPIO20; remappable via the GPIO matrix. |
| 1 | UART1 | нет | да | да | нет | Remappable via the GPIO matrix; no dedicated default pins. |

### I2C

Поддержка: да. Допустимые частоты: 100 кГц (100000 Гц), 400 кГц (400000 Гц).

One hardware I2C controller; default SDA GPIO8 / SCL GPIO9; pins are routable via the GPIO matrix.

### Занятые пины

| GPIO | Причина | Примечание |
| --- | --- | --- |
| 11 | unavailable | GPIO11/VDD_SPI is not exposed on common ESP32-C3 modules. |
| 12 | flash | SPI flash (GPIO12-17); not usable. |
| 13 | flash | SPI flash (GPIO12-17); not usable. |
| 14 | flash | SPI flash (GPIO12-17); not usable. |
| 15 | flash | SPI flash (GPIO12-17); not usable. |
| 16 | flash | SPI flash (GPIO12-17); not usable. |
| 17 | flash | SPI flash (GPIO12-17); not usable. |
| 18 | usb | USB Serial/JTAG D- (GPIO18); reserved for USB CDC console/upload. |
| 19 | usb | USB Serial/JTAG D+ (GPIO19); reserved for USB CDC console/upload. |
| 20 | system-uart | UART0 RX (system console); default RX GPIO20. |
| 21 | system-uart | UART0 TX (system console); default TX GPIO21. |

### Пины

| GPIO | Reserved | Причина | Capabilities | Примечание |
| --- | --- | --- | --- | --- |
| 0 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 1 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 2 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: sampled at reset. ADC1. |
| 3 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 4 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1; default SPI SCK. |
| 5 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; default SPI MISO. |
| 6 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Default SPI MOSI. |
| 7 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Default SPI SS. |
| 8 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: sampled at reset. Default I2C SDA; onboard RGB LED on ESP32-C3-DevKitM-1. |
| 9 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping/boot button: LOW at reset enters download mode. Default I2C SCL. |
| 10 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | General-purpose pin. |
| 11 | да | unavailable | — | GPIO11/VDD_SPI is not exposed on common ESP32-C3 modules. |
| 12 | да | flash | — | SPI flash (GPIO12-17); not usable. |
| 13 | да | flash | — | SPI flash (GPIO12-17); not usable. |
| 14 | да | flash | — | SPI flash (GPIO12-17); not usable. |
| 15 | да | flash | — | SPI flash (GPIO12-17); not usable. |
| 16 | да | flash | — | SPI flash (GPIO12-17); not usable. |
| 17 | да | flash | — | SPI flash (GPIO12-17); not usable. |
| 18 | да | usb | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | USB Serial/JTAG D- (GPIO18); reserved for USB CDC console/upload. |
| 19 | да | usb | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | USB Serial/JTAG D+ (GPIO19); reserved for USB CDC console/upload. |
| 20 | да | system-uart | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | UART0 RX (system console); default RX GPIO20. |
| 21 | да | system-uart | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | UART0 TX (system console); default TX GPIO21. |

## ESP32-S3 (`esp32-s3`)

Платы: `esp32-s3`.

ESP32-S3 (esp32-s3). GPIO19/20 are native USB; GPIO22-25 are not available; GPIO26-37 are flash/PSRAM; GPIO43/44 are UART0. ADC on GPIO1-20; no DAC. GPIO0/3/45/46 are strapping pins.

### UART

| ID | Контроллер | Системный | TX | RX | Только TX | Примечание |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | UART0 | да | да | да | нет | Boot/console UART; default TX GPIO43 / RX GPIO44; remappable via the GPIO matrix. |
| 1 | UART1 | нет | да | да | нет | Remappable via the GPIO matrix. |
| 2 | UART2 | нет | да | да | нет | Remappable via the GPIO matrix. |

### I2C

Поддержка: да. Допустимые частоты: 100 кГц (100000 Гц), 400 кГц (400000 Гц).

Two hardware I2C controllers; default SDA GPIO8 / SCL GPIO9; pins are routable via the GPIO matrix.

### Занятые пины

| GPIO | Причина | Примечание |
| --- | --- | --- |
| 19 | usb | Native USB D- (GPIO19); reserved for USB OTG/CDC. ADC2. |
| 20 | usb | Native USB D+ (GPIO20); reserved for USB OTG/CDC. ADC2. |
| 22 | unavailable | GPIO22-25 are not available on ESP32-S3. |
| 23 | unavailable | GPIO22-25 are not available on ESP32-S3. |
| 24 | unavailable | GPIO22-25 are not available on ESP32-S3. |
| 25 | unavailable | GPIO22-25 are not available on ESP32-S3. |
| 26 | flash | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 27 | flash | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 28 | flash | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 29 | flash | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 30 | flash | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 31 | flash | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 32 | flash | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 33 | psram | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 34 | psram | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 35 | psram | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 36 | psram | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 37 | psram | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 43 | system-uart | UART0 TX (boot console); default TX GPIO43. |
| 44 | system-uart | UART0 RX (boot console); default RX GPIO44. |

### Пины

| GPIO | Reserved | Причина | Capabilities | Примечание |
| --- | --- | --- | --- | --- |
| 0 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: boot mode. |
| 1 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 2 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 3 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: JTAG signal source select; ADC1. |
| 4 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 5 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 6 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 7 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 8 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1; default I2C SDA. |
| 9 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1; default I2C SCL. |
| 10 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC1. |
| 11 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; use ADC1 when Wi-Fi is active. |
| 12 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; use ADC1 when Wi-Fi is active. |
| 13 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; use ADC1 when Wi-Fi is active. |
| 14 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; use ADC1 when Wi-Fi is active. |
| 15 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; use ADC1 when Wi-Fi is active. |
| 16 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; use ADC1 when Wi-Fi is active. |
| 17 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; use ADC1 when Wi-Fi is active. |
| 18 | нет | — | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | ADC2; use ADC1 when Wi-Fi is active. |
| 19 | да | usb | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Native USB D- (GPIO19); reserved for USB OTG/CDC. ADC2. |
| 20 | да | usb | `input`, `output`, `bidirectional`, `adc`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Native USB D+ (GPIO20); reserved for USB OTG/CDC. ADC2. |
| 21 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | No ADC on GPIO21. |
| 22 | да | unavailable | — | GPIO22-25 are not available on ESP32-S3. |
| 23 | да | unavailable | — | GPIO22-25 are not available on ESP32-S3. |
| 24 | да | unavailable | — | GPIO22-25 are not available on ESP32-S3. |
| 25 | да | unavailable | — | GPIO22-25 are not available on ESP32-S3. |
| 26 | да | flash | — | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 27 | да | flash | — | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 28 | да | flash | — | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 29 | да | flash | — | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 30 | да | flash | — | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 31 | да | flash | — | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 32 | да | flash | — | SPI flash (GPIO26-32) on ESP32-S3; not usable. |
| 33 | да | psram | — | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 34 | да | psram | — | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 35 | да | psram | — | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 36 | да | psram | — | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 37 | да | psram | — | Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable. |
| 38 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | No ADC. |
| 39 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | No ADC. |
| 40 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | No ADC. |
| 41 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | No ADC. |
| 42 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | No ADC. |
| 43 | да | system-uart | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | UART0 TX (boot console); default TX GPIO43. |
| 44 | да | system-uart | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | UART0 RX (boot console); default RX GPIO44. |
| 45 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: VDD_SPI voltage selection; sampled at reset. |
| 46 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Strapping: sampled at reset. |
| 47 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | General-purpose pin. |
| 48 | нет | — | `input`, `output`, `bidirectional`, `pwm`, `onewire`, `interrupt`, `uart_rx`, `uart_tx`, `i2c_sda`, `i2c_scl` | Onboard RGB LED on ESP32-S3-DevKitC-1. |
