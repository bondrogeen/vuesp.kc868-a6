// AUTO-GENERATED from config/boards/*.yaml — do not edit by hand.
// Run: node scripts/generators/board-pins.mjs

export const BOARD_CAPABILITIES = [
  'input',
  'output',
  'bidirectional',
  'adc',
  'dac',
  'pwm',
  'onewire',
  'interrupt',
  'uart_rx',
  'uart_tx',
  'i2c_sda',
  'i2c_scl',
] as const;

export type TBoardCapability = (typeof BOARD_CAPABILITIES)[number];
export type TBoardMapId = 'esp8266' | 'esp32' | 'esp32-c3' | 'esp32-s3';

export interface IBoardUart {
  readonly id: number;
  readonly name: string;
  readonly system: boolean;
  readonly tx: boolean;
  readonly rx: boolean;
  readonly txOnly: boolean;
  readonly note: string;
}

export interface IBoardI2c {
  readonly supported: boolean;
  readonly frequencies: readonly number[];
  readonly sda: number | null;
  readonly scl: number | null;
  readonly note: string;
}

export interface IBoardOccupied {
  readonly gpio: number;
  readonly reason: string;
}

export interface IBoardPin {
  readonly gpio: number;
  readonly capabilities: readonly TBoardCapability[];
  readonly reserved: boolean;
  readonly reason: string | null;
  readonly note: string;
}

export interface IBoardMap {
  readonly id: TBoardMapId;
  readonly name: string;
  readonly boards: readonly string[];
  readonly note: string;
  readonly i2c: IBoardI2c;
  readonly uarts: readonly IBoardUart[];
  readonly occupied: readonly IBoardOccupied[];
  readonly pins: readonly IBoardPin[];
}

export interface IBoardPinFilterOptions {
  readonly includeReserved?: boolean;
}

export const BOARD_ALIASES: Readonly<Record<string, TBoardMapId>> = {
  'esp8266': 'esp8266',
  'esp32': 'esp32',
  'pico32': 'esp32',
  'esp32-c3-devkitm-1': 'esp32-c3',
  'esp32-s3': 'esp32-s3',
};

export const BOARD_MAPS: Readonly<Record<TBoardMapId, IBoardMap>> = {
  "esp8266": {
    "id": "esp8266",
    "name": "ESP8266",
    "boards": [
      "esp8266"
    ],
    "note": "ESP8266 (ESP-12E/WROOM-02 class modules). GPIO0/2/15 are boot strapping pins; GPIO6-11 are SPI flash; GPIO16 is RTC/deep-sleep; A0 is exposed as Arduino pin 17 for ADC only. UART0 is the system console, UART1 is TX-only, there is no UART2.",
    "i2c": {
      "supported": true,
      "frequencies": [
        100000,
        400000
      ],
      "sda": 4,
      "scl": 5,
      "note": "Software (bit-banged) I2C; default SDA GPIO4 / SCL GPIO5. No dedicated hardware I2C peripheral."
    },
    "uarts": [
      {
        "id": 0,
        "name": "UART0",
        "system": true,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "System boot/console UART; default TX GPIO1 / RX GPIO3. Pins can be swapped to TX GPIO15 / RX GPIO13."
      },
      {
        "id": 1,
        "name": "UART1",
        "system": false,
        "tx": true,
        "rx": false,
        "txOnly": true,
        "note": "TX-only on GPIO2. UART1 RX is not usable on ESP-12 flash modules."
      }
    ],
    "occupied": [
      {
        "gpio": 1,
        "reason": "system-uart"
      },
      {
        "gpio": 3,
        "reason": "system-uart"
      },
      {
        "gpio": 6,
        "reason": "flash"
      },
      {
        "gpio": 7,
        "reason": "flash"
      },
      {
        "gpio": 8,
        "reason": "flash"
      },
      {
        "gpio": 9,
        "reason": "flash"
      },
      {
        "gpio": 10,
        "reason": "flash"
      },
      {
        "gpio": 11,
        "reason": "flash"
      },
      {
        "gpio": 16,
        "reason": "rtc"
      }
    ],
    "pins": [
      {
        "gpio": 0,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: LOW at reset enters UART/flash boot mode. Software I2C only."
      },
      {
        "gpio": 1,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_tx"
        ],
        "reserved": true,
        "reason": "system-uart",
        "note": "UART0 TX (boot console); part of the system UART."
      },
      {
        "gpio": 2,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: must be HIGH at reset. UART1 TX-only; software I2C only."
      },
      {
        "gpio": 3,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx"
        ],
        "reserved": true,
        "reason": "system-uart",
        "note": "UART0 RX (boot console); part of the system UART."
      },
      {
        "gpio": 4,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Default I2C SDA (software I2C)."
      },
      {
        "gpio": 5,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Default I2C SCL (software I2C)."
      },
      {
        "gpio": 6,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash pin (GPIO6-11); not usable."
      },
      {
        "gpio": 7,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash pin (GPIO6-11); not usable."
      },
      {
        "gpio": 8,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash pin (GPIO6-11); not usable."
      },
      {
        "gpio": 9,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash pin (GPIO6-11); not usable."
      },
      {
        "gpio": 10,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash pin (GPIO6-11); not usable."
      },
      {
        "gpio": 11,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash pin (GPIO6-11); not usable."
      },
      {
        "gpio": 12,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "General-purpose pin; software I2C only."
      },
      {
        "gpio": 13,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "UART0 RX when UART0 pins are swapped (GPIO13/GPIO15); software I2C only."
      },
      {
        "gpio": 14,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "General-purpose pin; software I2C only."
      },
      {
        "gpio": 15,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: must be LOW at reset. UART0 TX when UART0 pins are swapped (GPIO13/GPIO15); software I2C only."
      },
      {
        "gpio": 16,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm"
        ],
        "reserved": true,
        "reason": "rtc",
        "note": "RTC wake/deep-sleep pin; no edge interrupts and no internal pull-up; reserved for RTC use."
      },
      {
        "gpio": 17,
        "capabilities": [
          "adc"
        ],
        "reserved": false,
        "reason": null,
        "note": "A0 ADC input (Arduino pin 17); not a digital GPIO."
      }
    ]
  },
  "esp32": {
    "id": "esp32",
    "name": "ESP32",
    "boards": [
      "esp32",
      "pico32"
    ],
    "note": "ESP32 and ESP32-PICO-D4 (pico32). GPIO6-11 are SPI flash; GPIO24 and GPIO28-31 are not valid GPIOs. GPIO34-39 are input-only. ADC2 pins cannot be used while Wi-Fi is active. UART0/1/2 are available; DAC is on GPIO25/26.",
    "i2c": {
      "supported": true,
      "frequencies": [
        100000,
        400000
      ],
      "sda": 4,
      "scl": 15,
      "note": "Two hardware I2C controllers; KC868-A6 uses fixed SDA GPIO4 / SCL GPIO15 for the PCF8574 expanders and RTC."
    },
    "uarts": [
      {
        "id": 0,
        "name": "UART0",
        "system": true,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "Boot/console UART; default TX GPIO1 / RX GPIO3; remappable via the GPIO matrix."
      },
      {
        "id": 1,
        "name": "UART1",
        "system": false,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "Default TX GPIO10 / RX GPIO9 are flash pins; remap via the GPIO matrix."
      },
      {
        "id": 2,
        "name": "UART2",
        "system": false,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "Default TX GPIO17 / RX GPIO16; remappable via the GPIO matrix."
      }
    ],
    "occupied": [
      {
        "gpio": 1,
        "reason": "system-uart"
      },
      {
        "gpio": 3,
        "reason": "system-uart"
      },
      {
        "gpio": 4,
        "reason": "board-i2c"
      },
      {
        "gpio": 6,
        "reason": "flash"
      },
      {
        "gpio": 7,
        "reason": "flash"
      },
      {
        "gpio": 8,
        "reason": "flash"
      },
      {
        "gpio": 9,
        "reason": "flash"
      },
      {
        "gpio": 10,
        "reason": "flash"
      },
      {
        "gpio": 11,
        "reason": "flash"
      },
      {
        "gpio": 15,
        "reason": "board-i2c"
      },
      {
        "gpio": 24,
        "reason": "unavailable"
      },
      {
        "gpio": 28,
        "reason": "unavailable"
      },
      {
        "gpio": 29,
        "reason": "unavailable"
      },
      {
        "gpio": 30,
        "reason": "unavailable"
      },
      {
        "gpio": 31,
        "reason": "unavailable"
      }
    ],
    "pins": [
      {
        "gpio": 0,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: boot mode. ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 1,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "system-uart",
        "note": "UART0 TX (boot console)."
      },
      {
        "gpio": 2,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: must be HIGH at reset. ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 3,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "system-uart",
        "note": "UART0 RX (boot console)."
      },
      {
        "gpio": 4,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "i2c_sda"
        ],
        "reserved": true,
        "reason": "board-i2c",
        "note": "Fixed I2C SDA (PCF8574 inputs/outputs and RTC); cannot be reassigned."
      },
      {
        "gpio": 5,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: sampled at reset. ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 6,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO6-11); not usable."
      },
      {
        "gpio": 7,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO6-11); not usable."
      },
      {
        "gpio": 8,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO6-11); not usable."
      },
      {
        "gpio": 9,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO6-11); UART1 default RX (remap via GPIO matrix)."
      },
      {
        "gpio": 10,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO6-11); UART1 default TX (remap via GPIO matrix)."
      },
      {
        "gpio": 11,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO6-11); not usable."
      },
      {
        "gpio": 12,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping (MTDI): flash voltage selection; must be LOW at reset. ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 13,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 14,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 15,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "board-i2c",
        "note": "Fixed I2C SCL (PCF8574 inputs/outputs and RTC); cannot be reassigned."
      },
      {
        "gpio": 16,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "UART2 default RX; may be used by PSRAM on WROVER modules."
      },
      {
        "gpio": 17,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "UART2 default TX; may be used by PSRAM on WROVER modules."
      },
      {
        "gpio": 18,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "VSPI SCK (common default)."
      },
      {
        "gpio": 19,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "VSPI MISO (common default)."
      },
      {
        "gpio": 20,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Valid on ESP32-PICO-D4; not exposed on common ESP32-WROOM-32 modules."
      },
      {
        "gpio": 21,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Default I2C SDA."
      },
      {
        "gpio": 22,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Default I2C SCL."
      },
      {
        "gpio": 23,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "VSPI MOSI (common default)."
      },
      {
        "gpio": 24,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "Not a valid GPIO on ESP32."
      },
      {
        "gpio": 25,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "dac",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2 / DAC1; ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 26,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "dac",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2 / DAC2; ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 27,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2 unavailable while Wi-Fi is active."
      },
      {
        "gpio": 28,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "Not a valid GPIO on ESP32."
      },
      {
        "gpio": 29,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "Not a valid GPIO on ESP32."
      },
      {
        "gpio": 30,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "Not a valid GPIO on ESP32."
      },
      {
        "gpio": 31,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "Not a valid GPIO on ESP32."
      },
      {
        "gpio": 32,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 33,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 34,
        "capabilities": [
          "input",
          "adc",
          "interrupt",
          "uart_rx"
        ],
        "reserved": false,
        "reason": null,
        "note": "Input-only: no output, no internal pull-up/pull-down; ADC1."
      },
      {
        "gpio": 35,
        "capabilities": [
          "input",
          "adc",
          "interrupt",
          "uart_rx"
        ],
        "reserved": false,
        "reason": null,
        "note": "Input-only: no output, no internal pull-up/pull-down; ADC1."
      },
      {
        "gpio": 36,
        "capabilities": [
          "input",
          "adc",
          "interrupt",
          "uart_rx"
        ],
        "reserved": false,
        "reason": null,
        "note": "Input-only: no output, no internal pull-up/pull-down; ADC1."
      },
      {
        "gpio": 37,
        "capabilities": [
          "input",
          "adc",
          "interrupt",
          "uart_rx"
        ],
        "reserved": false,
        "reason": null,
        "note": "Input-only: no output, no internal pull-up/pull-down; ADC1."
      },
      {
        "gpio": 38,
        "capabilities": [
          "input",
          "adc",
          "interrupt",
          "uart_rx"
        ],
        "reserved": false,
        "reason": null,
        "note": "Input-only: no output, no internal pull-up/pull-down; ADC1."
      },
      {
        "gpio": 39,
        "capabilities": [
          "input",
          "adc",
          "interrupt",
          "uart_rx"
        ],
        "reserved": false,
        "reason": null,
        "note": "Input-only: no output, no internal pull-up/pull-down; ADC1."
      }
    ]
  },
  "esp32-c3": {
    "id": "esp32-c3",
    "name": "ESP32-C3",
    "boards": [
      "esp32-c3-devkitm-1"
    ],
    "note": "ESP32-C3 (esp32-c3-devkitm-1). GPIO12-17 are SPI flash; GPIO18/19 are USB Serial/JTAG; GPIO20/21 are UART0; GPIO11 (VDD_SPI) is not exposed on common modules. ADC on GPIO0-5; no DAC. GPIO2/8/9 are strapping pins.",
    "i2c": {
      "supported": true,
      "frequencies": [
        100000,
        400000
      ],
      "sda": 8,
      "scl": 9,
      "note": "One hardware I2C controller; default SDA GPIO8 / SCL GPIO9; pins are routable via the GPIO matrix."
    },
    "uarts": [
      {
        "id": 0,
        "name": "UART0",
        "system": true,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "Boot/console UART; default TX GPIO21 / RX GPIO20; remappable via the GPIO matrix."
      },
      {
        "id": 1,
        "name": "UART1",
        "system": false,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "Remappable via the GPIO matrix; no dedicated default pins."
      }
    ],
    "occupied": [
      {
        "gpio": 11,
        "reason": "unavailable"
      },
      {
        "gpio": 12,
        "reason": "flash"
      },
      {
        "gpio": 13,
        "reason": "flash"
      },
      {
        "gpio": 14,
        "reason": "flash"
      },
      {
        "gpio": 15,
        "reason": "flash"
      },
      {
        "gpio": 16,
        "reason": "flash"
      },
      {
        "gpio": 17,
        "reason": "flash"
      },
      {
        "gpio": 18,
        "reason": "usb"
      },
      {
        "gpio": 19,
        "reason": "usb"
      },
      {
        "gpio": 20,
        "reason": "system-uart"
      },
      {
        "gpio": 21,
        "reason": "system-uart"
      }
    ],
    "pins": [
      {
        "gpio": 0,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 1,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 2,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: sampled at reset. ADC1."
      },
      {
        "gpio": 3,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 4,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1; default SPI SCK."
      },
      {
        "gpio": 5,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; default SPI MISO."
      },
      {
        "gpio": 6,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Default SPI MOSI."
      },
      {
        "gpio": 7,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Default SPI SS."
      },
      {
        "gpio": 8,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: sampled at reset. Default I2C SDA; onboard RGB LED on ESP32-C3-DevKitM-1."
      },
      {
        "gpio": 9,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping/boot button: LOW at reset enters download mode. Default I2C SCL."
      },
      {
        "gpio": 10,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "General-purpose pin."
      },
      {
        "gpio": 11,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "GPIO11/VDD_SPI is not exposed on common ESP32-C3 modules."
      },
      {
        "gpio": 12,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO12-17); not usable."
      },
      {
        "gpio": 13,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO12-17); not usable."
      },
      {
        "gpio": 14,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO12-17); not usable."
      },
      {
        "gpio": 15,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO12-17); not usable."
      },
      {
        "gpio": 16,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO12-17); not usable."
      },
      {
        "gpio": 17,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO12-17); not usable."
      },
      {
        "gpio": 18,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "usb",
        "note": "USB Serial/JTAG D- (GPIO18); reserved for USB CDC console/upload."
      },
      {
        "gpio": 19,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "usb",
        "note": "USB Serial/JTAG D+ (GPIO19); reserved for USB CDC console/upload."
      },
      {
        "gpio": 20,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "system-uart",
        "note": "UART0 RX (system console); default RX GPIO20."
      },
      {
        "gpio": 21,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "system-uart",
        "note": "UART0 TX (system console); default TX GPIO21."
      }
    ]
  },
  "esp32-s3": {
    "id": "esp32-s3",
    "name": "ESP32-S3",
    "boards": [
      "esp32-s3"
    ],
    "note": "ESP32-S3 (esp32-s3). GPIO19/20 are native USB; GPIO22-25 are not available; GPIO26-37 are flash/PSRAM; GPIO43/44 are UART0. ADC on GPIO1-20; no DAC. GPIO0/3/45/46 are strapping pins.",
    "i2c": {
      "supported": true,
      "frequencies": [
        100000,
        400000
      ],
      "sda": 8,
      "scl": 9,
      "note": "Two hardware I2C controllers; default SDA GPIO8 / SCL GPIO9; pins are routable via the GPIO matrix."
    },
    "uarts": [
      {
        "id": 0,
        "name": "UART0",
        "system": true,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "Boot/console UART; default TX GPIO43 / RX GPIO44; remappable via the GPIO matrix."
      },
      {
        "id": 1,
        "name": "UART1",
        "system": false,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "Remappable via the GPIO matrix."
      },
      {
        "id": 2,
        "name": "UART2",
        "system": false,
        "tx": true,
        "rx": true,
        "txOnly": false,
        "note": "Remappable via the GPIO matrix."
      }
    ],
    "occupied": [
      {
        "gpio": 19,
        "reason": "usb"
      },
      {
        "gpio": 20,
        "reason": "usb"
      },
      {
        "gpio": 22,
        "reason": "unavailable"
      },
      {
        "gpio": 23,
        "reason": "unavailable"
      },
      {
        "gpio": 24,
        "reason": "unavailable"
      },
      {
        "gpio": 25,
        "reason": "unavailable"
      },
      {
        "gpio": 26,
        "reason": "flash"
      },
      {
        "gpio": 27,
        "reason": "flash"
      },
      {
        "gpio": 28,
        "reason": "flash"
      },
      {
        "gpio": 29,
        "reason": "flash"
      },
      {
        "gpio": 30,
        "reason": "flash"
      },
      {
        "gpio": 31,
        "reason": "flash"
      },
      {
        "gpio": 32,
        "reason": "flash"
      },
      {
        "gpio": 33,
        "reason": "psram"
      },
      {
        "gpio": 34,
        "reason": "psram"
      },
      {
        "gpio": 35,
        "reason": "psram"
      },
      {
        "gpio": 36,
        "reason": "psram"
      },
      {
        "gpio": 37,
        "reason": "psram"
      },
      {
        "gpio": 43,
        "reason": "system-uart"
      },
      {
        "gpio": 44,
        "reason": "system-uart"
      }
    ],
    "pins": [
      {
        "gpio": 0,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: boot mode."
      },
      {
        "gpio": 1,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 2,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 3,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: JTAG signal source select; ADC1."
      },
      {
        "gpio": 4,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 5,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 6,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 7,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 8,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1; default I2C SDA."
      },
      {
        "gpio": 9,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1; default I2C SCL."
      },
      {
        "gpio": 10,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC1."
      },
      {
        "gpio": 11,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; use ADC1 when Wi-Fi is active."
      },
      {
        "gpio": 12,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; use ADC1 when Wi-Fi is active."
      },
      {
        "gpio": 13,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; use ADC1 when Wi-Fi is active."
      },
      {
        "gpio": 14,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; use ADC1 when Wi-Fi is active."
      },
      {
        "gpio": 15,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; use ADC1 when Wi-Fi is active."
      },
      {
        "gpio": 16,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; use ADC1 when Wi-Fi is active."
      },
      {
        "gpio": 17,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; use ADC1 when Wi-Fi is active."
      },
      {
        "gpio": 18,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "ADC2; use ADC1 when Wi-Fi is active."
      },
      {
        "gpio": 19,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "usb",
        "note": "Native USB D- (GPIO19); reserved for USB OTG/CDC. ADC2."
      },
      {
        "gpio": 20,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "adc",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "usb",
        "note": "Native USB D+ (GPIO20); reserved for USB OTG/CDC. ADC2."
      },
      {
        "gpio": 21,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "No ADC on GPIO21."
      },
      {
        "gpio": 22,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "GPIO22-25 are not available on ESP32-S3."
      },
      {
        "gpio": 23,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "GPIO22-25 are not available on ESP32-S3."
      },
      {
        "gpio": 24,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "GPIO22-25 are not available on ESP32-S3."
      },
      {
        "gpio": 25,
        "capabilities": [],
        "reserved": true,
        "reason": "unavailable",
        "note": "GPIO22-25 are not available on ESP32-S3."
      },
      {
        "gpio": 26,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO26-32) on ESP32-S3; not usable."
      },
      {
        "gpio": 27,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO26-32) on ESP32-S3; not usable."
      },
      {
        "gpio": 28,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO26-32) on ESP32-S3; not usable."
      },
      {
        "gpio": 29,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO26-32) on ESP32-S3; not usable."
      },
      {
        "gpio": 30,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO26-32) on ESP32-S3; not usable."
      },
      {
        "gpio": 31,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO26-32) on ESP32-S3; not usable."
      },
      {
        "gpio": 32,
        "capabilities": [],
        "reserved": true,
        "reason": "flash",
        "note": "SPI flash (GPIO26-32) on ESP32-S3; not usable."
      },
      {
        "gpio": 33,
        "capabilities": [],
        "reserved": true,
        "reason": "psram",
        "note": "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."
      },
      {
        "gpio": 34,
        "capabilities": [],
        "reserved": true,
        "reason": "psram",
        "note": "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."
      },
      {
        "gpio": 35,
        "capabilities": [],
        "reserved": true,
        "reason": "psram",
        "note": "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."
      },
      {
        "gpio": 36,
        "capabilities": [],
        "reserved": true,
        "reason": "psram",
        "note": "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."
      },
      {
        "gpio": 37,
        "capabilities": [],
        "reserved": true,
        "reason": "psram",
        "note": "Octal PSRAM (GPIO33-37) on modules with PSRAM; not usable."
      },
      {
        "gpio": 38,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "No ADC."
      },
      {
        "gpio": 39,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "No ADC."
      },
      {
        "gpio": 40,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "No ADC."
      },
      {
        "gpio": 41,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "No ADC."
      },
      {
        "gpio": 42,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "No ADC."
      },
      {
        "gpio": 43,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "system-uart",
        "note": "UART0 TX (boot console); default TX GPIO43."
      },
      {
        "gpio": 44,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": true,
        "reason": "system-uart",
        "note": "UART0 RX (boot console); default RX GPIO44."
      },
      {
        "gpio": 45,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: VDD_SPI voltage selection; sampled at reset."
      },
      {
        "gpio": 46,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Strapping: sampled at reset."
      },
      {
        "gpio": 47,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "General-purpose pin."
      },
      {
        "gpio": 48,
        "capabilities": [
          "input",
          "output",
          "bidirectional",
          "pwm",
          "onewire",
          "interrupt",
          "uart_rx",
          "uart_tx",
          "i2c_sda",
          "i2c_scl"
        ],
        "reserved": false,
        "reason": null,
        "note": "Onboard RGB LED on ESP32-S3-DevKitC-1."
      }
    ]
  }
};

export const getBoardMap = (board: string): IBoardMap | undefined => {
  const alias = BOARD_ALIASES[board];
  if (alias) return BOARD_MAPS[alias];
  if (board in BOARD_MAPS) return BOARD_MAPS[board as TBoardMapId];
  return undefined;
};

export const getBoardUarts = (board: string): readonly IBoardUart[] =>
  getBoardMap(board)?.uarts ?? [];

export const getBoardPin = (board: string, gpio: number): IBoardPin | undefined =>
  getBoardMap(board)?.pins.find((pin) => pin.gpio === gpio);

export const pinHasCapability = (pin: IBoardPin, capability: TBoardCapability): boolean =>
  pin.capabilities.includes(capability);

export const boardHasPinCapability = (
  board: string,
  gpio: number,
  capability: TBoardCapability,
): boolean => {
  const pin = getBoardPin(board, gpio);
  return pin ? pinHasCapability(pin, capability) : false;
};

export const filterBoardPins = (
  board: string,
  capabilities: readonly TBoardCapability[] = [],
  options: IBoardPinFilterOptions = {},
): readonly IBoardPin[] => {
  const map = getBoardMap(board);
  if (!map) return [];
  const includeReserved = options.includeReserved === true;
  return map.pins.filter(
    (pin) =>
      (includeReserved || !pin.reserved) &&
      capabilities.every((capability) => pinHasCapability(pin, capability)),
  );
};
