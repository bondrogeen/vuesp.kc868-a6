// JSON Schema renderer for vuesp.config.yaml.

import {
  BOARDS,
  DASHBOARD_CARDS,
  ETHERNET_CLOCK_MODES,
  ETHERNET_PHY_TYPES,
  EVENT_REQUIRES,
  FUNCTION_REQUIRES,
  FUNCTION_RETURNS,
  PAGES,
  PROFILES,
} from '../constants.mjs';

export const renderSchema = (model) => {
  const { modules, moduleIds, localeNames } = model;

  const featureProperties = Object.fromEntries(
    moduleIds.map((id) => {
      const module = modules[id];
      return [
        id,
        {
          type: 'boolean',
          default: module.default === true,
          title: module.label?.ru ?? id,
          description: module.description?.ru ?? '',
          'x-vuesp': {
            category: module.category,
            removable: module.removable !== false,
            requires: module.requires ?? {},
            conflicts: module.conflicts ?? {},
          },
        },
      ];
    }),
  );

  const pageProperties = Object.fromEntries(
    PAGES.map((id) => [id, { type: 'boolean', default: true, title: id }]),
  );

  const schema = {
    $schema: 'http://json-schema.org/draft-07/schema#',
    title: 'Vuesp project configuration',
    description: 'Единый файл настроек проекта Vuesp.',
    type: 'object',
    required: ['version'],
    properties: {
      version: { const: 1, description: 'Версия формата конфигурации.' },
      project: {
        type: 'object',
        title: 'Проект',
        required: ['firmwareVersion'],
        properties: {
          name: { type: 'string', default: 'vuesp.' },
          board: {
            enum: Object.keys(BOARDS),
            default: 'esp8266',
            enumDescriptions: Object.values(BOARDS).map((item) => item.label),
            description: 'Выбирает default_envs PlatformIO; pio run -e <env> переопределяет.',
          },
          buildProfile: {
            enum: Object.keys(PROFILES),
            default: 'standard',
            enumDescriptions: ['256 байт × 12 слотов', '512 байт × 6 слотов', '1024 байта × 3 слота'],
          },
          firmwareVersion: { type: 'string', pattern: '^\\d+\\.\\d+\\.\\d+$' },
          deviceName: { type: 'string' },
        },
        additionalProperties: true,
      },
      features: {
        type: 'object',
        title: 'Модули',
        description: 'Включение модулей прошивки и веб-части.',
        properties: featureProperties,
        additionalProperties: false,
      },
      usb: {
        type: 'object',
        title: 'USB OTG',
        properties: {
          uartBridge: {
            type: 'object',
            title: 'UART-мост',
            properties: {
              tx: { type: 'integer', minimum: 0, maximum: 48, default: 17, title: 'TX GPIO' },
              rx: { type: 'integer', minimum: 0, maximum: 48, default: 18, title: 'RX GPIO' },
              en: { type: 'integer', minimum: 0, maximum: 48, default: 4, title: 'EN GPIO' },
              boot: { type: 'integer', minimum: 0, maximum: 48, default: 5, title: 'BOOT GPIO' },
            },
            additionalProperties: false,
          },
        },
        additionalProperties: false,
      },
      hardware: {
        type: 'object',
        title: 'Железо',
        properties: {
          oneWireBuses: { type: 'integer', minimum: 1, maximum: 8, default: 2 },
          ethernet: {
            type: 'object',
            title: 'Ethernet PHY',
            properties: {
              phy: { enum: Object.keys(ETHERNET_PHY_TYPES), default: 'LAN8720' },
              addr: { type: 'integer', minimum: 0, maximum: 31, default: 0 },
              mdc: { type: 'integer', minimum: 0, maximum: 48 },
              mdio: { type: 'integer', minimum: 0, maximum: 48 },
              power: { type: 'integer', minimum: -1, maximum: 48, default: -1 },
              clock: { enum: Object.keys(ETHERNET_CLOCK_MODES), default: 'gpio17_out' },
            },
            additionalProperties: true,
          },
          serial: {
            type: 'object',
            title: 'Serial console UART',
            properties: {
              rx: { type: 'integer', minimum: 0, maximum: 48 },
              tx: { type: 'integer', minimum: 0, maximum: 48 },
            },
            additionalProperties: true,
          },
          pins: {
            type: 'array',
            items: {
              type: 'object',
              properties: {
                id: { type: 'string' },
                gpio: { type: 'integer', minimum: 0, maximum: 48 },
                mode: {
                  enum: ['input', 'input_pullup', 'output', 'output_open_drain', 'pwm', 'onewire', 'adc', 'dac'],
                },
                value: { type: 'integer', minimum: 0, maximum: 65535 },
                interrupt: { enum: ['off', 'rising', 'falling', 'change'] },
                disabled: { type: 'boolean', default: false },
                button: { type: 'boolean', default: false },
              },
              required: ['id', 'gpio', 'mode'],
              additionalProperties: true,
            },
          },
          buses: { type: 'object', additionalProperties: true },
        },
        additionalProperties: true,
      },
      storage: {
        type: 'object',
        title: 'Файловый менеджер',
        properties: {
          fs: {
            type: 'boolean',
            default: true,
            title: 'Внутренняя память',
            description: 'Показывать карточку LittleFS в файловом менеджере.',
          },
          sd: {
            type: 'object',
            title: 'SD-карта',
            properties: {
              enabled: { type: 'boolean', default: false, title: 'SD-карта' },
              bus: {
                enum: ['spi', 'mmc'],
                default: 'spi',
                enumDescriptions: ['SPI (CS + общая SPI-шина)', 'SD_MMC 1-bit (CLK/CMD/D0, только ESP32)'],
                title: 'Шина карты',
              },
              cs: { type: 'integer', minimum: 0, maximum: 48, title: 'CS GPIO (SPI)' },
              clk: { type: 'integer', minimum: 0, maximum: 48, title: 'CLK GPIO (SD_MMC)' },
              cmd: { type: 'integer', minimum: 0, maximum: 48, title: 'CMD GPIO (SD_MMC)' },
              d0: { type: 'integer', minimum: 0, maximum: 48, title: 'D0 GPIO (SD_MMC)' },
              frequency: { type: 'integer', minimum: 400, maximum: 40000, default: 4000, title: 'Частота, кГц' },
            },
            additionalProperties: false,
          },
        },
        additionalProperties: false,
      },
      network: {
        type: 'object',
        title: 'Сеть',
        properties: {
          wifi: {
            type: 'object',
            properties: {
              dhcp: { type: 'boolean', default: true },
              ip: { type: 'string', default: '192.168.1.12' },
              subnet: { type: 'string', default: '255.255.255.0' },
              gateway: { type: 'string', default: '192.168.1.1' },
              dns: { type: 'string', default: '8.8.8.8' },
              ssid: { type: 'string', default: '' },
              password: { type: 'string', default: '' },
            },
            additionalProperties: true,
          },
          auth: {
            type: 'object',
            properties: {
              enabled: { type: 'boolean', default: true },
              login: { type: 'string', default: 'admin' },
              password: { type: 'string', default: 'admin' },
            },
            additionalProperties: true,
          },
          discovery: {
            type: 'object',
            properties: {
              enabled: { type: 'boolean', default: true },
              interval: { type: 'integer', minimum: 1, maximum: 255, default: 5 },
              port: { type: 'integer', minimum: 1, maximum: 65535, default: 12345 },
            },
            additionalProperties: true,
          },
          ethernet: {
            type: 'object',
            title: 'Ethernet',
            properties: {
              enabled: { type: 'boolean', default: true },
              dhcp: { type: 'boolean', default: true },
              ip: { type: 'string', default: '192.168.1.13' },
              subnet: { type: 'string', default: '255.255.255.0' },
              gateway: { type: 'string', default: '192.168.1.1' },
              dns: { type: 'string', default: '8.8.8.8' },
            },
            additionalProperties: true,
          },
        },
        additionalProperties: true,
      },
      logging: {
        type: 'object',
        title: 'Логи',
        properties: {
          level: {
            enum: [0, 1, 2, 3],
            default: 3,
            enumDescriptions: ['0 — тихо', '1 — ошибки и boot', '2 — события и жизненный цикл', '3 — подробно'],
          },
        },
        additionalProperties: true,
      },
      script: {
        type: 'object',
        title: 'ScriptRunner',
        properties: {
          maxCodeBytes: { enum: [256, 512, 1024], default: 512 },
          cacheSlots: { type: 'integer', minimum: 1, maximum: 15, default: 6 },
          maxSavedScripts: { type: 'integer', minimum: 1, maximum: 255, default: 15 },
          maxScripts: { type: 'integer', minimum: 1, maximum: 255, default: 15 },
          maxContexts: { type: 'integer', minimum: 1, maximum: 255, default: 15 },
          stackSize: { type: 'integer', minimum: 1, maximum: 65535, default: 64 },
          scratchBytes: { type: 'integer', minimum: 1, maximum: 65535, default: 256 },
          maxCallDepth: { type: 'integer', minimum: 1, maximum: 15, default: 4 },
          vars: {
            type: 'object',
            properties: {
              u: { type: 'integer', minimum: 0, maximum: 40, default: 10 },
              i: { type: 'integer', minimum: 0, maximum: 40, default: 10 },
              f: { type: 'integer', minimum: 0, maximum: 40, default: 5 },
              s: { type: 'integer', minimum: 0, maximum: 40, default: 2 },
              a: { type: 'integer', minimum: 0, maximum: 40, default: 5 },
              p: { type: 'integer', minimum: 1, maximum: 64, default: 40 },
              e: { type: 'integer', minimum: 0, maximum: 40, default: 4 },
              c: { type: 'integer', minimum: 0, maximum: 40, default: 4 },
            },
            additionalProperties: false,
          },
          maxStringLen: { type: 'integer', minimum: 1, maximum: 255, default: 32 },
          maxArrayLen: { type: 'integer', minimum: 1, maximum: 255, default: 64 },
          maxPwmValue: { type: 'integer', minimum: 1, maximum: 65535, default: 255 },
          maxExternalFunctions: { type: 'integer', minimum: 1, maximum: 255, default: 16 },
          maxFunctionParams: { type: 'integer', minimum: 1, maximum: 15, default: 5 },
          maxCallParams: { type: 'integer', minimum: 0, maximum: 15, default: 4 },
          maxEventParams: { type: 'integer', minimum: 0, maximum: 4, default: 4 },
          varPoolBytes: { type: 'integer', minimum: 2048, maximum: 8192, default: 3072 },
          instrPerTick: { type: 'integer', minimum: 1, maximum: 65535, default: 32 },
          usPerTick: { type: 'integer', minimum: 1, maximum: 65535, default: 300 },
          updateBudgetUs: { type: 'integer', minimum: 1, maximum: 65535, default: 3000 },
          events: {
            type: 'array',
            items: {
              type: 'object',
              properties: {
                id: { type: 'integer', minimum: 1, maximum: 255 },
                name: { type: 'string' },
                args: { type: 'array', items: { type: 'string' } },
                dynamicArgs: { type: 'boolean', default: false },
                description: { type: 'string' },
                requires: { enum: EVENT_REQUIRES },
              },
              required: ['id', 'name'],
              additionalProperties: true,
            },
          },
          functions: {
            type: 'array',
            items: {
              type: 'object',
              properties: {
                id: { type: 'integer', minimum: 1, maximum: 255 },
                name: { type: 'string' },
                minArgs: { type: 'integer', minimum: 0, maximum: 15 },
                maxArgs: { type: 'integer', minimum: 0, maximum: 15 },
                ret: { enum: FUNCTION_RETURNS },
                description: { type: 'string' },
                requires: { enum: FUNCTION_REQUIRES },
              },
              required: ['id', 'name'],
              additionalProperties: true,
            },
          },
        },
        additionalProperties: true,
      },
      web: {
        type: 'object',
        title: 'Веб-часть',
        properties: {
          menu: {
            type: 'object',
            properties: {
              auto: { type: 'boolean', default: true },
              extra: {
                type: 'array',
                items: {
                  type: 'object',
                  properties: {
                    name: { type: 'string' },
                    icon: { type: 'string' },
                    path: { type: 'string', pattern: '^/' },
                  },
                  required: ['name', 'path'],
                  additionalProperties: true,
                },
              },
            },
            additionalProperties: true,
          },
          pages: {
            type: 'object',
            title: 'Базовые страницы',
            properties: pageProperties,
            additionalProperties: false,
          },
          dashboard: {
            type: 'object',
            properties: {
              cards: {
                type: 'array',
                items: { enum: DASHBOARD_CARDS },
                uniqueItems: true,
              },
            },
            additionalProperties: true,
          },
          locales: {
            type: 'array',
            items: { enum: localeNames },
            uniqueItems: true,
          },
        },
        additionalProperties: true,
      },
    },
    additionalProperties: false,
  };
  return `${JSON.stringify(schema, null, 2)}\n`;
};
