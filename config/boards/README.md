# Карта пинов плат

Здесь лежат декларативные описания доступных GPIO и периферии для каждой
поддерживаемой платы. Это **источник истины** для:

- веб-фильтрации выбора пинов (I2C/UART/ADC/PWM/OneWire и т.д.);
- валидации пинов в прошивке и генераторах;
- справочной документации [`github/docs/boards/pins.md`](../../github/docs/boards/pins.md).

Файлы плат:

| Файл | `project.board` |
| --- | --- |
| `esp8266.yaml` | `esp8266` |
| `esp32.yaml` | `esp32`, `pico32` |
| `esp32-c3.yaml` | `esp32-c3-devkitm-1` |
| `esp32-s3.yaml` | `esp32-s3` |

После правки YAML перегенерируйте артефакты:

```bash
cd vue
npm run board-pins
npm run board-pins:check
```

Генератор `scripts/generators/board-pins.mjs` создаёт:

- `src/generated/boardPins.h` — C++ структуры и таблицы для прошивки;
- `vue/src/generated/boardPins.ts` — типы, карту и хелперы фильтрации для веба;
- `github/docs/boards/pins.md` — человекочитаемую таблицу.

Сгенерированные файлы руками не редактируются.

## Формат YAML

```yaml
version: 1
id: esp32-c3                 # уникальный id карты
name: ESP32-C3
boards: [esp32-c3-devkitm-1] # значения project.board, которые покрывает карта
note: "..."                  # общее примечание по плате

i2c:
  supported: true
  frequencies: [100000, 400000] # Гц
  note: "..."

uart:
  - id: 0
    name: UART0
    system: true             # системный UART (boot/console)
    tx: true
    rx: true
    txOnly: false            # true только для TX-only контроллера
    note: "..."

occupied:                    # аппаратно-занятые/недоступные пины
  - { gpio: 12, reason: flash }

pins:
  - gpio: 0
    capabilities: [...]      # список из набора ниже
    reserved: false          # true — пин занят/недоступен
    reason: null             # обязателен при reserved: true
    note: "ADC1."            # предупреждения: strapping, boot, rtc, input-only...
```

### Capabilities

Допустимые значения:

| Capability | Смысл |
| --- | --- |
| `input` | вход |
| `output` | выход |
| `bidirectional` | двунаправленный, требует `input` и `output` |
| `adc` | аналоговый вход (ADC) |
| `dac` | аналоговый выход (DAC) |
| `pwm` | PWM |
| `onewire` | OneWire (битбанг, нужен `bidirectional`) |
| `interrupt` | внешнее прерывание (нужен `input`) |
| `uart_rx` | можно назначить RX UART (нужен `input`) |
| `uart_tx` | можно назначить TX UART (нужен `output`) |
| `i2c_sda` | можно назначить SDA I2C (нужен `bidirectional`) |
| `i2c_scl` | можно назначить SCL I2C (нужен `bidirectional`) |

### Reserved и note

- `reserved: true` + `reason` — пин нельзя использовать: SPI flash (`flash`),
  octal PSRAM (`psram`), USB (`usb`), системный UART (`system-uart`),
  отсутствует/не выведен (`unavailable`), RTC (`rtc`).
- `occupied` на уровне платы обязан совпадать со списком reserved-пинов.
- `reserved: false`, но `note` — пин доступен с оговоркой: `strapping`, `boot`,
  `input-only`, `ADC2` и конфликт с Wi-Fi, `rtc`-особенности и т.п.
- В `note` избегайте переводов строк; генератор экранирует спецсимволы.

## Правила валидации

Генератор проверяет:

- уникальность `id` плат и алиасов `boards`;
- уникальность и диапазон `gpio` (0..63);
- допустимые capability и их логическую согласованность;
- наличие `reason` у reserved-пинов и точное совпадение с `occupied`;
- уникальные UART id, не более одного `system: true`, корректность
  `txOnly` (только TX-контроллер: `tx: true`, `rx: false`);
- непустой список частот I2C при `supported: true`.

Флаг `--check` проверяет, что все три сгенерированных файла актуальны, и
используется в `npm run check` и CI.
