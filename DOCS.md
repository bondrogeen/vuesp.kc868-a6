# KC868-A6 — 6 входов, 6 реле, RTC

![Плата KC868-A6](github/images/kc868-a6/board.svg)

**Коротко:** `vuesp.kc868-a6` — прошивка Vuesp **7.2.0** (шаблон **7.2.0**) для платы **KinCony KC868-A6** на ESP32. Шесть оптоизолированных входов и шесть реле подключены через PCF8574 по I2C, часы реального времени DS3231 хранят дату и время, плюс 4 ADC и 2 DAC на свободных GPIO. Web UI — **7.2.0** на шаблоне **7.2.0** (`vuesp-components@7.1.4`). RS485 используется для Modbus RTU slave/master.

## Что это за устройство

KC868-A6 — компактная плата автоматизации:

- ESP32 с Wi-Fi 2.4 ГГц;
- 6 входов через PCF8574 `0x22`;
- 6 реле через PCF8574 `0x24`;
- RTC **DS3231** `0x68` с резервной батареей;
- 4 аналоговых входа (`GPIO36`, `39`, `34`, `35`);
- 2 ЦАП (`GPIO26` — DAC1, `GPIO25` — DAC2);
- клеммы для OneWire-датчика (`GPIO32`) и сухого контакта (`GPIO33`);
- **RS485** на MAX13487EESA: RX `GPIO14`, TX `GPIO27`, автоматическое направление;
- **RS232** на SP3232EEN: RX `GPIO16`, TX `GPIO17`;
- SPI-интерфейс для **LoRa SX1278** / **nRF24L01**: CS5, SCK18, MISO19, MOSI23, LoRa RST21/DIO0 2, nRF CE22;
- расширение UART на `GPIO13` (RXD) / `GPIO12` (TXD).

Входы читаются раз в 10 секунд и дополнительно по прерыванию `GPIO13`. Реле пишутся сразу после изменения.

## Характеристики

| Параметр | Значение |
| --- | --- |
| Микроконтроллер | ESP32 (Xtensa LX6, 240 МГц) |
| Входы | 6, PCF8574 `0x22` |
| Выходы | 6 реле, PCF8574 `0x24` |
| RTC | DS3231, адрес `0x68` |
| I2C | SDA GPIO4, SCL GPIO15 |
| ADC | GPIO36, 39, 34, 35 |
| DAC | GPIO26 (DAC1), GPIO25 (DAC2) |
| RS485 | MAX13487EESA, RX14/TX27, автонаправление |
| RS232 | SP3232EEN, RX16/TX17 |
| SPI | LoRa SX1278 / nRF24L01, CS5/SCK18/MISO19/MOSI23 |
| Wi-Fi | 802.11 b/g/n, 2.4 ГГц |
| Среда | PlatformIO + Arduino |

## Распиновка

### Основные линии

| Сигнал | GPIO | Примечание |
| --- | --- | --- |
| SDA | 4 | I2C |
| SCL | 15 | I2C |
| RTC SDA/SCL | 4 / 15 | DS3231 `0x68` |
| Входы IN1–IN6 | — | PCF8574 `0x22`, биты 0–5 |
| Реле OUT1–OUT6 | — | PCF8574 `0x24`, биты 0–5 |

### GPIO и интерфейсы

| GPIO | Назначение | Примечание |
| --- | --- | --- |
| 4 / 15 | I2C SDA / SCL | PCF8574 и DS3231 |
| 36, 39, 34, 35 | ADC1–ADC4 | аналоговые входы |
| 26 | DAC1 | аналоговый выход 1 |
| 25 | DAC2 | аналоговый выход 2 |
| 32 | OneWire | HT1, DS18B20/DHT |
| 33 | вход/OneWire | HT2, сухой контакт |

### Dallas в скриптах

- `ds('28ff641e0b1601')` — температура по адресу;
- `ds(0)` — по глобальному индексу среди температурных датчиков;
- `dsCount()` — сколько датчиков найдено на всех шинах;
- несколько GPIO с режимом `ONEWIRE` создают несколько шин; лимит задаётся `hardware.oneWireBuses` (по умолчанию 2);
- нет ответа/датчика — `-127`.

В будущем вместо температурного `ds()` можно добавить driver registry по family code:
DS2438 (влажность/напряжение), DS2408/DS2413 (PIO), DS2450 (АЦП).
Планируемый API: `ow(id, field)` / `owSet(id, field, value)`; `ds()` останется
сахаром для температуры. Пока это только заметка на будущее.
| 13 / 12 | расширение UART: RXD / TXD | на плате также используется как вход с прерыванием |
| 14 / 27 | RS485: RXD / TXD | MAX13487EESA, автоматическое направление |
| 16 / 17 | RS232: RXD / TXD | SP3232EEN |
| 5 | SPI CS | LoRa SX1278 / nRF24L01 |
| 18 | SPI SCK | LoRa / nRF24L01 |
| 19 | SPI MISO | LoRa / nRF24L01 |
| 23 | SPI MOSI | LoRa / nRF24L01 |
| 21 | LoRa RST | SX1278 |
| 2 | LoRa DIO0 | SX1278 |
| 22 | nRF24 CE | nRF24L01 |

## Схема подключения

| Клемма | Назначение |
| --- | --- |
| IN1…IN6 + COM | сухие контакты, кнопки, датчики |
| OUT1…OUT6 | реле, нагрузка через внешнее питание |
| HT1 | DS18B20 (данные + питание + GND) |
| HT2 | сухой контакт |
| AI1…AI4 | аналоговые датчики 0–3.3 В |
| 12/24 В | питание платы |

> **Важно.** Выходы реле **активны низким уровнем**: в dashboard бит `1` означает «выключено», поэтому формулы инвертированы. Учитывайте это в ScriptRunner.

## Как устроен проект

![Структура проекта](github/images/kc868-a6/system.svg)

- `src/config/ConfigStore.*`, `src/config/ConfigFormat.*` — атомарное хранение настроек устройства и портов в `/tmp/config.bin`, состояние хранилища и чистый формат/CRC для тестов;
- `src/system/RestartService.*` — неблокирующая перезагрузка с ожиданием сброса `ConfigStore` и синхронным hook перед `ESP.restart()`;
- `src/main.cpp`, `src/generated/moduleLifecycle.h` — единый цикл загрузки и вызовы lifecycle включённых модулей (`first`, `setup`, `loop`, `time`), сгенерированные из `vuesp.config.yaml` и `config/modules/*.yaml`;
- `src/diag/` — лог загрузки и loop-метрики, единый `src/utils/log.h` (`VUESP_LOG*`);
- `src/device/device.cpp`, `src/device/input.h` — PCF8574, DS3231, обработчики ScriptRunner `input`/`output`, опрос входов и жесты кнопок;
- `src/device/modbusBoard.cpp` — платовые hooks Modbus: PCF8574, реле, DAC;
- `src/gpio/` — порты ESP32 разбиты по файлам: `gpio.cpp` (lifecycle, Fade, команды), `gpioPorts.cpp` (таблица портов и черновик настроек), `gpioAssign.cpp` (служебные I2C/UART пины), `gpioValues.cpp` (ввод-вывод и ADC), `gpioInterrupt.cpp`, `gpioButton.cpp`, `gpioConfig.cpp`, `gpioDallas.cpp` (OneWire/Dallas);
- `src/const/protocol.h` — глобальный протокол и `Device` с `input`, `output`, `inputButtons`, `now`; структуры модулей лежат в `src/modbus/protocol.h`, `src/runner/protocol.h`, `src/serial/protocol.h` и `src/discovery/protocol/structs.h`, а `src/generated/protocol.modules.h` подключает только включённые модули;
- `src/const/protocol.generated.h`, `vue/src/generated/protocol.ts` — генерируются из `protocol.h` и заголовков включённых модулей;
- `src/modbus/` — Modbus RTU slave/master, профиль устройств, raw-тест, запись в точки, события и скриптовые хендлеры (`modbus_script.cpp` для `mbRead`/`mbWrite`); код разбит на `modbus_slave.cpp`, `modbus_map.cpp`, `modbus_transport.cpp`, `modbus_events.cpp`; платовые особенности подключаются через weak-hooks `src/modbus/board.h`;
- `config/modbus/map.yaml` — карта slave/system, из неё генерируются `modbusMap.h` и `modbusMap.json`;
- `src/files/`, `src/storage/` — LittleFS, HTTP API `/api/fs` и `/api/copy`, опциональный менеджер SD-карты (`storage.sd`, `/api/sd/*`);
- `src/webserver/`, `src/runner/bytecode/BytecodeHttp.*`, `src/runner/bytecode/ScriptFiles.*` — HTTP/WebSocket API, `/api/vm/*`, пофайловое хранение скриптов `/scripts/<name>.bc` (VSF3/VBC3) и OTA `/api/update`;
- `src/serial/` — UART2 и веб-терминал;
- `vue/json/dashboard.json` — плитки 6 входов, 6 реле, ADC/DAC, RTC и переменная `vars.relay1`;
- `vue/src/pages/widgets.vue` — страница `/widgets/` с общими виджетами из `vuesp-components/widgets`.

Логика команд устройства:

| `command` | Действие |
| --- | --- |
| `1` | записать `device.now` в DS3231 |
| `2` | записать `device.output` в PCF8574 |
| `4` или `CMD_SAVE` | сохранить конфигурацию устройства в `ConfigStore` |
| `CMD_INPUTS` | сохранить маску режима «Кнопка» (`inputButtons`) и применить её к входам |
| другое | перечитать входы, выходы и время |

Настройки портов в разделе **GPIO** (`src/gpio/gpioPorts.cpp`, `src/gpio/gpioConfig.cpp`) хранятся в `ConfigStore` (`CONFIG_PORTS_VERSION = 5`): режим, прерывание, кнопка и антидребезг (`debounce`). Изменения порта применяются после сохранения и перезагрузки — устройство перезагружается само после успешной записи настроек. Переключатель «Кнопка» у входов PCF8574 (IN1–IN6) применяется сразу через `CMD.INPUTS` и сохраняется в записи `device` (`CONFIG_DEVICE_VERSION = 2`).

## ScriptRunner

Прошивка использует байткод-движок VBC3: скрипты создаются в студии `/script/`, компилируются в браузере и сохраняются на устройстве файлами VSF3 `/scripts/<name>.bc` (байткод + исходник до 2048 байт). Студия умеет импортировать `.js`, `.txt`, `.vjs` и экспортировать текущий исходник в `.js`.

Прошивка регистрирует функции:

| Функция | Аргументы | Назначение |
| --- | --- | --- |
| `input(pin)` | `1…6` | прочитать вход: `0` — активен, `1` — нет |
| `output(pin, value)` | `0…5`, `0/1` | записать бит реле: `1` — выключено, `0` — включено |
| `output(-1, value)` | `-1`, `0/1` | включить/выключить все 6 реле сразу; `output(-1)` читает маску |
| `mbRead(address, type, count?)` | адрес банка/системного регистра, `DEF_MB_*` | прочитать банк или системный регистр |
| `mbWrite(address, type, value, count?)` | адрес, `DEF_MB_*`, значение | записать банк; в master-режиме поставить запись в очередь |
| `mbWritable(start, count, enabled?)` | адрес, количество, флаг | маска внешних записей slave или writable-флаги точек master |
| `mbQuality(address)` | адрес точки | качество точки: `0` — OK, иначе ошибка/нет данных |
| `fade(gpio, value, time)` | gpio, целевое значение, время | плавно изменить выход |
| `udp(peer, value)` | id получателя и значение | отправить UDP-пакет |
| `getData(type)` | `0…4` | типизированные данные текущего события (UDP или remote): `0` текст, `1` int, `2` uint, `3` float, `4` массив байт |
| `emit(name, value)` | имя события и значение | опубликовать типизированное значение подписчикам `subscribe(...)`; возвращает число доставок |
| `ds(id)` | 16-hex адрес или глобальный индекс | температура Dallas |
| `dsCount()` | — | число найденных датчиков Dallas |

Пример:

```js
$u0 = input(1);
if ($u0 == 0) {
  output(0, 0);
} else {
  output(0, 1);
}
```

Помните про инверсию: активный вход даёт `0`, а для включения реле нужно записать `0` в бит выхода. В dashboard это уже учтено формулами `(v & bit ? 0 : 1)`.

### UDP-данные и getData

`getData(type)` читает типизированный payload текущего события (UDP или remote). `peer`, `type` и `size`
приходят аргументами события, поэтому дублировать их не нужно:

```js
on('udp', (peer, type, size) => {
  log(peer, type, size, getData(type));
});
```

Для читаемости используйте константы `DEF_UDP_*` из `vue/json/constants.json`:

```js
if (type == DEF_UDP_FLOAT) log(getData(DEF_UDP_FLOAT));
if (type == DEF_UDP_BYTES) {
  $a0 = getData(DEF_UDP_BYTES);
  log(len($a0), $a0[0]);
}
```

`DEF_UDP_BYTES` возвращает массив до 64 байт.

Отправка — одна функция, тип выбирается по значению:

```js
udp(0x00C49279, 'hello');    // текст
udp(0x00C49279, 42);         // int
udp(0x00C49279, 23.5);       // float
udp(0x00C49279, [1, 2, 3]);  // байты
```

Все реле сразу:

```js
output(-1, 0); // включить все
output(-1, 1); // выключить все
log(output(-1)); // маска 0…63
```

Подсказки функций и событий для редактора лежат в `vue/json/suggestions.json`. Константы описаны в `vue/json/constants.json` и автоматически попадают в `default.json`; в редакторе они доступны по префиксу `DEF_`. Общие подсказки `fade`/`btn*` приходят из `vuesp-components`, функции и события Modbus (`mbRead`, `mbWrite`, `modbus_*`) — из `config/modules/modbus/suggestions.json`; в файле проекта остаются `input`, `output`, `udp`/`getData`/`emit`, `ds`/`dsCount` и события `port/port_c/port_l/port_r`.

### События

```js
on('port', (pin, value) => {
  log('state', pin, value);
});

on('port_c', (pin, value, count) => {
  log('click', pin, value, count);
});
```

| Событие | Аргументы | Назначение |
| --- | --- | --- |
| `port` | `pin`, `value` | вход изменил состояние |
| `port_c` | `pin`, `value`, `count` | клик по входу IN1–IN6 |
| `port_l` | `pin`, `value` | длинное нажатие |
| `port_r` | `pin`, `value` | повтор при удержании |
| `modbus_read` | `address`, `count`, `fc` | slave: внешнее чтение; master: обновилось значение/качество точки |
| `modbus_write` | `address`, `count`, `fc` | slave: внешняя запись; master: подтверждена запись точки |
| `modbus_error` | `address`, `error` | master: ошибка опроса/записи |

`port/port_c/port_l/port_r` используют индекс входа `0…5`, а не номер GPIO. В dashboard входы отображаются как `input.1…input.6`. В `port_c` аргумент `count` — число нажатий входа в серии: следующее нажатие должно начаться в пределах 1000 мс (`CLICK_WINDOW`) после отпускания предыдущего, тогда `count` накапливается; после паузы больше 1000 мс событие приходит с накопленным `count` и счётчик сбрасывается. При одиночном нажатии `count` равен 1.

### Режим входа: кнопка или выключатель

На странице **GPIO** у каждого входа есть переключатель «Кнопка»:

- включён — вход работает как кнопка: `port_c`, `port_l`, `port_r`;
- выключен — вход работает как выключатель: только `port` при изменении состояния.

По умолчанию все входы работают как выключатели. Режим применяется сразу и сохраняется в конфигурации устройства.

### Примеры

Скрипты хранятся на устройстве пофайлово в `/scripts/<name>.bc`. Примеры можно создать в студии или импортировать:

| Имя | Что делает | Что менять |
| --- | --- | --- |
| `boot` | запускает `master_scenario` и пишет сообщение в лог | текст сообщения |
| `master_scenario` | по `time` синхронизирует банк через `mbRead`/`mbWrite`, по `port` переключает реле 1 при активном входе 0 | адреса банка, `pin`, `value` |
| `relay_events` | событие `port` логирует состояние; события `port_c/port_l/port_r` управляют реле (требуется режим «Кнопка») | имена событий, `pin` |
| `relay_demo` | три раза мигает реле 1, включает реле 2, выключает реле 3, затем включает и выключает все реле | индексы `0…5`, задержки `wait(...)` |
| `slave_a6` | пример slave: публикует значения в банк через `mbWrite`, разрешает запись `mbWritable`, реагирует на `modbus_write`/`modbus_read` | адреса банка, логика реле |

`boot` запускается автоматически и вызывает `master_scenario`. `relay_events` показывает событие `port` и примеры кнопочных событий. `relay_demo` запускается вручную из `/script/`. Модульный пример `slave_bank` из `config/modules/modbus/examples/` также попадает в стартовый пакет при включённом Modbus.


### Скрипты по умолчанию

Исходники лежат в `scripts/defaults/*.js`. Пакет для прошивки собирается командой:

```bash
cd vue
npm run default-scripts
```

Генератор компилирует исходники в VSF3-файлы `/scripts/<name>.bc` в `data/scripts/` и пишет манифест `scripts/defaults/files.generated.json`; файлы попадают в образ LittleFS (`pio run -t buildfs`). В прошивку дефолтные скрипты больше не встраиваются (старый `defaultScripts.h` удалён), поэтому обновление только прошивки не затирает пользовательские скрипты в LittleFS.

## Modbus RTU

RS485: **TX GPIO27**, **RX GPIO14**, MAX13487EESA с автоматическим направлением — отдельный DE не нужен. По умолчанию включён **slave**, адрес `1`, `9600 8N1`. Настройки и статус — на странице **`/device/modbus/`**; параметры связи хранятся в `ConfigStore`.
При подключении к другой плате проверяйте полярность **A/B** и общий **GND**. На тестовой KC868-A6 с relay-платой обмен пошёл после перестановки A/B.


### Slave: фиксированная карта

| Тип | Адрес | Значение |
| --- | --- | --- |
| Coil | `0–5` | реле 1–6, `1` — включено |
| Discrete input | `0–5` | входы 1–6, `1` — активен |
| Holding / Input | `0` | маска входов |
| Holding / Input | `1` | маска реле |
| Holding / Input | `2–5` | ADC1–ADC4 |
| Holding / Input | `6–7` | DAC1–DAC2 |
| Holding / Input | `8–10` | версия прошивки major/minor/patch |
| Holding / Input | `11–12` | uptime, младшее/старшее слово |
| Holding / Input | `13` | Modbus-адрес |
| Holding / Input | `14` | индекс скорости: 0 — 4800, 1 — 9600, 2 — 19200 |
| Holding / Input | `15` | роль: 0 — off, 1 — slave, 2 — master |
| Holding / Input | `16` | последняя ошибка |
| Holding / Input | `17–18` | requests/errors |
| Holding / Input | `19–20` | Unix time RTC, младшее/старшее слово |
| Holding / Input | `21` | сырые входы PCF8574 |
| Holding / Input | `22` | сырые выходы PCF8574 |
| Holding / Input | `100–227` | универсальный банк сырых регистров для скрипта |

Функции: `01`, `02`, `03`, `04`, `05`, `06`, `0F`, `10`. Coils пишут реле; holding `6–7` пишут DAC (FC `06`/`10`). Broadcast-адрес `0`: запись применяется, ответа нет.

### Банк `100–227`

В `config/modbus/map.yaml` задаются только границы банка:

```yaml
bank:
  start: 100
  count: 128
```

В памяти лежат сырые 16-битные регистры. Тип значения выбирает скрипт (`DEF_MB_*`) или master-точка; клиент Modbus должен знать, как он читает эти регистры.

По умолчанию весь банк **read-only** для внешнего Modbus. Запись включается скриптом:

```js
mbWritable(116, 16);        // разрешить запись 116–131
mbWritable(120, 4, false);  // запретить обратно
```

Скрипт пишет в банк независимо от маски; маска ограничивает только внешние Modbus-записи.

Функции:

```js
mbRead(address, type, count?)
mbWrite(address, type, value, count?)
mbWritable(start, count, enabled?)
mbQuality(address)
```

- `mbRead` — читает банк; адреса ниже `bank.start` отдают system-регистры;
- `mbWrite` — пишет банк; в master-режиме для адреса точки ставит запись в очередь;
- `mbWritable` — маска внешних записей (slave) или флаги writable точек (master);
- `mbQuality` — OK в slave, качество точки в master.

Типы задаются числами через `DEF_MB_*`:

- `DEF_MB_U16`, `DEF_MB_S16` — 1 регистр;
- `DEF_MB_U32`, `DEF_MB_S32`, `DEF_MB_F32` — 2 регистра;
- `DEF_MB_BOOL` — 1 регистр;
- `DEF_MB_STR`, `DEF_MB_RAW` — явный `count`.

Пример:

```js
mbWritable(116, 16);

$u0 = 0;
on('time', () => {
  $u0 = $u0 + 1;
  mbWrite(100, DEF_MB_U16, $u0);
  log('modbus bank', 100, $u0);
});

on('modbus_read', (address, count, fc) => {
  log('modbus read', address, count, fc);
});

on('modbus_write', (address, count, fc) => {
  log('modbus write', address, count, fc);
});

on('modbus_error', (address, error) => {
  log('modbus error', address, error);
});
```

События общие для обеих ролей:

- `modbus_read` — slave: после внешнего чтения; master: при изменении значения/качества точки;
- `modbus_write` — slave: после внешней записи; master: после подтверждения записи;
- `modbus_error` — master: после retries.

Значение точки имеет смысл только при `mbQuality(address) === 0` (OK). До первого опроса — `0` + STALE.

### Master

Master опрашивает внешние RTU-устройства по профилю: до 8 устройств и 64 точек. Поддерживаются `U16/S16/U32/S32/U64/S64/Float32/Float64/Bool/String/Bit/Enum/BCD`, запись в writable-точки и проверка точки из диалога. Профиль хранится в `/tmp/modbus.bin`. Каждая точка имеет `local` — адрес в банке, куда master кладёт последнее значение; dashboard и скрипты читают банк, а web декодирует значения по профилю.

#### Пример: кнопка на KC управляет реле другого устройства

- relay-x2: режим **Slave**, адрес `1`, `9600 8N1`;
- KC: режим **Master**, профиль:
  - устройство `relayx2`, адрес `1`;
  - точка `relay1`, `FC 01`, адрес `0`, `Bool`, флаг `Writable`, `local = 100`.

Скрипт в студии `/script/` (`/scripts/<name>.bc`):

```js
on('port_c', (gpio, value, count) => {
  if (gpio === 3) {
    const current = mbRead(100, DEF_MB_BOOL);
    mbWrite(100, DEF_MB_BOOL, current ? 0 : 1);
  }
});
```

`gpio === 3` — вход IN4 (нумерация с нуля), `port_c` — клик. `mbRead(100, DEF_MB_BOOL)` читает последнее значение точки из банка, `mbWrite(100, DEF_MB_BOOL, ...)` ставит запись в очередь master, поэтому на relay-x2 уходит `FC05` на coil `0`. В прошивке нет зашитой логики кнопки или реле: всё задаётся профилем и скриптом.

На dashboard KC плитка **`relay-x2.1`** читает значение точки из банка, а по клику отправляет `KEY.MODBUS` с `CMD.WRITE` на `point = 0`. Состояние можно менять и с плитки, и кнопкой IN4 — оба пути используют один и тот же writable-профиль.

Поля записи в `KEY.MODBUS`: `point`, `value`, `text`; результат постановки в очередь — `ok` (`1` — принято, `0` — точка не writable или не найдена).

## RS232

RS232 подключён к UART2:

- RXD — GPIO16, TXD — GPIO17, трансceiver SP3232EEN, разъём DB9;
- страница **RS232** (`/device/serial/`);
- скорость 1200–115200, по умолчанию 9600 8N1; чётность none/even/odd, стоп-биты 1/2;
- терминал — общий компонент `SerialConsole` из `vuesp-components`: ASCII/HEX-вид, время, перенос, автопрокрутка, поиск с подсветкой, пауза, кадры по строке или паузе, UTF-8/CP1251, отправка текста и HEX, история, быстрые команды, счётчики RX/TX и скорость в байт/с;
- строки, начинающиеся с `VUESP:`, плата разбирает на RS232 и отвечает в тот же порт (`PING`, `INFO`, `SCAN`, `SET`), остальные данные идут прозрачно;
- настройки сохраняются в `ConfigStore`, порт автоматически открывается при старте;
- Modbus продолжает работать на отдельном UART1 (RS485, GPIO14/27), конфликта с RS232 нет.

Протокол: `KEY_SERIALPORT` (20), структура `SerialPort` (280 байт). Команды: `CMD_GET`, `CMD_SET`, `CMD_WRITE`, `CMD_RESTORE`, `CMD_READ`.

## Файловый менеджер, виджеты и HTTP API

В Vuesp 7.2.0 файловый менеджер LittleFS — базовый: страница **`/device/storage/`** показывает LittleFS-карту (`storage.fs: true`) и позволяет загружать, скачивать, переименовывать, удалять файлы и создавать каталоги. Модуль `storage` (`features.storage: true`) теперь отвечает за дополнительную SD-карту; в A6 она отключена (`storage.sd.enabled: false`, `bus: spi`), при включении появляется вторая карточка и операции `/api/sd/*`.

Страница **`/widgets/`** демонстрирует общие виджеты `vuesp-components/widgets` (BMS, info, chart, switch, button) с демо-данными; пункт меню при необходимости добавляется в `web.menu.extra` в `vuesp.config.yaml`.

HTTP endpoints прошивки:

- `/` — web UI и статика из `/www` (хешированные js/css лежат в корне `/www` и отдаются с `Cache-Control: immutable`, `index.html` и `default.json` — `no-store`);
- `/api/fs` — браузер/загрузка/удаление файлов LittleFS;
- `/api/sd/info`, `/api/sd/list`, `/api/sd/mkdir`, `/api/sd/rename`, `/api/sd/format`, `/api/sd` — операции SD-карты (доступны только при `VUESP_STORAGE_SD`);
- `/api/copy` — копирование файлов между хранилищами;
- `/api/update` — OTA-обновление прошивки и файловой системы;
- `/recovery` — страница восстановления;
- `/api/vm/bytecode`, `/api/vm/capabilities`, `/api/vm/list` — HTTP API байткод-раннера;
- неизвестные пути под `/api/*` отвечают `404` с JSON-статусом;
- WebSocket `/esp` — бинарный протокол состояния и команд (`KEY_*`).

## Сборка и прошивка

```bash
cd vue
npm ci
npm run check
npm run bytecode:check
npm run test:script
npm run tests
npm run build-web

cd ..
~/.platformio/penv/bin/pio run
~/.platformio/penv/bin/pio run -t buildfs
```

`npm run config` обновляет `vuesp.config.yaml` → `vuespConfig.h`, `moduleLifecycle.h`, `scriptManifest.h`, `scriptEventsText.h`, `protocol.modules.h`, `gpioConfig.h`, `platformio.generated.ini`, `config/project.resolved.json`, `config/modules.generated.json`, `modbusMap.*`, меню, локали и web-конфиг; `board-pins` — `boardPins.h/.ts` и `github/docs/boards/pins.md`; `protocol` генерирует `src/const/protocol.generated.h`, `vue/src/generated/protocol.ts` и `vue/public/default.json` из `src/const/protocol.h`; `manifest`, `data-schema` и `default-scripts` обновляют остальные generated-файлы (`default-scripts` — `data/scripts/*.bc` и `scripts/defaults/files.generated.json`).

Прошивка: `build/esp32/firmware.bin`, FS: `build/esp32/littlefs.bin`.

`littlefs.bin` собирается из `data/`, а `data/www` очищается Vite при каждом `build-web`, поэтому в образ попадает только текущий хешированный бандл. Сборка web кладёт хешированные js/css прямо в корень `/www` без каталога `assets`. При заливке web по файлам через `/api/fs` старые хешированные файлы на устройстве не удаляются — их нужно удалять вручную; `littlefs.bin` заменяет FS целиком.

## Ограничения

- Шесть входов и шесть реле — фиксировано; расширение только внешними модулями на свободной I2C.
- RS485 на MAX13487EESA имеет автоматическое направление (без DE) и используется Modbus RTU; в режиме master нужен внешний slave-модуль.
- RS232 (SP3232EEN) используется веб-терминалом; SPI-интерфейс LoRa/nRF24L01 в текущей прошивке не используется, GPIO21, 2, 22, 5, 18, 19, 23 остаются свободными Vuesp-портами.
- GPIO13/GPIO12 на плате также выведены как расширение UART; в Vuesp GPIO13 настроен как вход с прерыванием. Для `GPIO13` (линия прерывания PCF8574) антидребезг всегда отключён и настройкой `debounce` не включается.
- RTC требует установленной батареи CR1220/CR2032; без неё время сбрасывается при отключении питания.
- ADC ESP32 шумит и нелинейный; для точных измерений нужна калибровка.
- Выходы активны низким уровнем — легко получить инверсию при собственных сценариях.
- I2C-адреса `0x22`, `0x24`, `0x68` заняты; внешние модули должны использовать другие адреса.
- SD-карта в текущей конфигурации отключена (`storage.sd.enabled: false`); файловый менеджер работает с LittleFS. Для SD нужно включить модуль и задать SPI CS в `vuesp.config.yaml`.

## Источники

- [KinCony KC868-A6 — описание платы](https://www.kincony.com/esp32-home-automation-board-kc868-a6.html)
- [DS3231 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf)
- [PCF8574 datasheet](https://www.ti.com/lit/ds/symlink/pcf8574.pdf)
- [Документация Vuesp](https://docs.vuesp.ru)
