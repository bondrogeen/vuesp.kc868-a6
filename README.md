# vuesp.kc868-a6

KC868-A6: 6 входов и 6 выходов.

Проект собран на базе [Vuesp](https://github.com/bondrogeen/vuesp) (шаблон **7.2.0**): прошивка **7.2.0** PlatformIO + web UI **7.2.0** на Vue 3 и `vuesp-components@7.1.4`.

## Документация

Подробное описание платы, распиновка, схема, ScriptRunner и ограничения — в [DOCS.md](./DOCS.md).

## Особенности

- 6 входов и 6 реле через PCF8574 по I2C (`0x22`, `0x24`).
- RTC DS3231 (`0x68`), 4 ADC и 2 DAC, RS485 (MAX13487EESA), RS232 (SP3232EEN) с веб-терминалом, SPI-интерфейс LoRa SX1278/nRF24L01.
- Структуры протокола разделены по модулям (`src/modbus/protocol.h`, `src/runner/protocol.h`, `src/serial/protocol.h`, `src/discovery/protocol/structs.h`), генерируемый манифест — `src/generated/protocol.modules.h`.
- HTTP API вынесено под `/api` (`/api/fs`, `/api/update`, `/api/vm/*`, `/api/sd/*`).
- Функции ScriptRunner `input(pin)`, `output(pin, value)`, `emit`, `getData`, `mbRead`, `mbWrite`, `mbWritable`, `mbQuality`, `ds`, `dsCount`, события `port`/`port_c`/`port_l`/`port_r` и `modbus_read`/`modbus_write`/`modbus_error`, примеры в студии скриптов.
- Modbus RTU slave/master на RS485 (MAX13487EESA, TX27/RX14, без DE); карта — `config/modbus/map.yaml`, платовые hooks — `src/device/modbusBoard.cpp`.
- Универсальный slave-банк `100–227` для скриптов: `mbRead`, `mbWrite`, `mbWritable`, `mbQuality`, события `modbus_read` / `modbus_write` / `modbus_error`.
- Настройки устройства и портов — в `ConfigStore` (`/tmp/config.bin`), протокол — `src/const/protocol.h`.
- Дефолтные скрипты — `scripts/defaults/*.js`; `npm run default-scripts` компилирует их в `/scripts/<name>.bc` в `data/scripts` (образ LittleFS) и обновляет `scripts/defaults/files.generated.json`.
- Диагностика загрузки и loop-метрик; `RestartService` с ожиданием сброса `ConfigStore`; lifecycle модулей из `vuesp.config.yaml` (`moduleLifecycle.h`).
- Файловый менеджер LittleFS (`/device/storage/`) и страница виджетов (`/widgets/`).

## Плата и окружение

- PlatformIO env: `esp32`
- Прошивка: `platformio.ini`
- Web UI: `vue/`
- Файловая система: LittleFS, веб-сборка попадает в `data/www`

## Сборка

```bash
cd vue
npm ci
npm run protocol
npm run build-web
```

Полная сборка (web + прошивка):

```bash
cd vue
npm run build
```

Либо отдельно:

```bash
~/.platformio/penv/bin/pio run
~/.platformio/penv/bin/pio run -t buildfs
```

## Возможности

- локальный веб-интерфейс без облака;
- настройка Wi-Fi, безопасности, GPIO и файловой системы;
- базовый файловый менеджер LittleFS (`/device/storage/`) и опциональная SD-карта (`storage.sd`);
- dashboard с плитками устройств и страница виджетов `/widgets/`;
- сценарии и автоматизация;
- обновление прошивки и файловой системы через веб-интерфейс.

## CI

GitHub Actions собирает web UI, прошивку и LittleFS для `esp32`, запускает проверки генераторов, тесты ScriptRunner и байткода и публикует артефакты в релиз при пуше тега.

## Репозиторий

<https://github.com/bondrogeen/vuesp.kc868-a6>
