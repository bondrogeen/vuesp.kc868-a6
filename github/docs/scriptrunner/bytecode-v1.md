# ScriptRunner Bytecode v1 (контейнер VBC3)

Версия: 7.2.0
Обновлено: 2026-12-29

Единственный движок ScriptRunner: исходник компилируется в байткод в вебе,
МК исполняет проверенный контейнер. Текстовый раннер удалён. Контейнер —
VBC3 (magic `VBC3`, `version = 3`); контейнеры с неподдерживаемой версией
отклоняются без обратной совместимости.

## Быстрый старт

```bash
# 1. Прошивка
cd ~/github/pets/vuesp-projects/vuesp
~/.platformio/penv/bin/pio run -e esp8266 -t upload --upload-port /dev/ttyUSB0

# 2. Web UI + LittleFS (страница /script/)
cd vue && npm run build-web
cd ..
~/.platformio/penv/bin/pio run -e esp8266 -t buildfs
~/.platformio/penv/bin/pio run -e esp8266 -t uploadfs --upload-port /dev/ttyUSB0
```

Открыть `http://<device>/script/`. Авторизация — та же, что у остальных
страниц устройства. Движок включён во всех сборках.

## Язык

Синтаксис похож на JavaScript, но переменные — фиксированные слоты:

```js
$u0 = 0;
$s0 = 'ready';

while ($u0 < 5) {
  $u0 = $u0 + 1;
  if ($u0 == 3) {
    continue;
  }
  log('step', $u0);
  wait(100);
}

$info.date = $u0;            // data provider
$p13 = $u0 > 3 ? 255 : 0;     // порт

on('btn_c', (gpio, value, count) => {
  log('gpio', gpio, 'value', value, 'count', count);
  if (value == 1) {
    $p13 = 255;
  } else {
    $p13 = 0;
  }
});
```

Поддерживается:

- `$uN`, `$iN`, `$fN`, `$sN`, `$aN`, `$pN`, `$cN`; внутренние слоты
  `$e0…$e3` для параметров события;
- `$name` через `DataProvider` (в прошивке — `$info`/`$device`/`$vars`);
- глобальные `$vars.uN/iN/fN/sN` (RAM, общие для скриптов и панели,
  `KEY_VARS`);
- арифметика, битовые операции, сравнения, `&&`, `||`, тернарный `?:`,
  скобки, стандартный приоритет операторов;
- `if/else`, `while`, `break`, `continue`;
- `log`, `wait`, `call`, `set`, `get`, `len`, `chr`, `ord`;
- внешние функции (`fade`, `udp`, `getData`, `emit`, `unsubscribe`, `ds`,
  `dsCount`, при включённых модулях — `mbRead`/`mbWrite`/`mbWritable`/`mbQuality`,
  `i2cScan`/`i2cRead`/`i2cWrite`, `usbType`/`usbKey`/`usbMouseMove`/`usbMouseClick`
  и платовые); ручной вызов `subscribe` запрещён (см. «Удалённые события»);
- обработчики `on('event', (args) => { ... })`,
  top-level `subscribe(<peerId>, 'event', (type, size) => { ... })`, `return`;
  ручные вызовы `subscribe(peer, 'event')` / `subscribe(peer, 'event', filter)`
  удалены из API;
- строки в одинарных/двойных кавычках, экранирование;
- массивы `[1, 2, 3]` и индексация `$a0[0]`;
- комментарии `//` и `/* */`.

`wait()` принимает миллисекунды по умолчанию (`wait(1000)`) или значение и
строковую единицу (`wait(2, 's')`, `wait(500, 'ms')`, `wait(5, 'm')`,
`wait(1, 'h')`). Значение — целое `0..0xffffffff`, канонический вывод —
`wait(1000)`; старый синтаксис с суффиксом единицы без кавычек не
поддерживается.
`&&`/`||` в v1 вычисляют оба операнда (без short-circuit).
`http()` удалена в 6.1.0.

Вызов другого скрипта — по имени:

```js
call('blink');
call('display', 1, 2);
```

- имя — строковый литерал, lowercase, 1–15 символов;
- до 4 аргументов, они попадают в `$c0…$c3` целевого скрипта;
- возврата нет, `call` — statement;
- вызывающий продолжает работу;
- цель загружается из VSF3-файла `/scripts/<name>.bc` лениво;
- рекурсия запрещена, глубина вызовов — `VBC_MAX_CALL_DEPTH` (default 4);
- при нехватке слотов кэша — ошибка `NO_CACHE`.

## Компиляция и декомпиляция

В вебе:

- **Compile** — исходник → `.bc` (VSF3), diagnostics, disassembly, hex, размер и
  глубина стека;
- **Upload & Run** — сохранить в LittleFS и запустить;
- **Load from device** — скачать `.bc` и показать сохранённый исходник
  (UTF-8 из VSF3, без декомпиляции);
- **Import** — загрузить `.js`, `.txt` или `.vjs` в редактор;
- **Download** — сохранить текущий исходник как `.js`.

CLI (на выходе файл VSF3):

```bash
node scripts/compile-script.mjs source.js out.bc
```

Канонический кодогенератор детерминирован: одинаковый исходник и capability
profile дают одинаковый контейнер. Декомпилятор восстанавливает управляющие
блоки по block table, а выражения — симуляцией стека.

## Контейнер VBC3

Magic — `"VBC3"`, версия контейнера — `version = 3`, заголовок — 24 байта.
Контейнеры с неподдерживаемой версией отклоняются (`ParseError::VERSION`);
обратной совместимости нет.

```
0   4  "VBC3"
4   1  version = 3
5   1  flags
6   2  header_size
8   2  code_len
10  2  const_count
12  2  block_count
14  2  handler_count
16  2  entry_offset
18  2  stack_max
20  4  crc32
24  ... const pool
...     code
...     block table (kind, start, middle, end) — 7 байт
...     handler table — 11 байт на запись:
          event_id  u8
          name_const u16 LE
          entry     u16 LE
          end       u16 LE
          peerId    u32 LE
```

- Запись handler table выросла с 7 до 11 байт: добавлено поле `peerId u32 LE`.
  У локальных обработчиков `on(...)` `peerId = 0`; у удалённых обработчиков
  `subscribe(peerId, 'event', ...)` — `event_id = remote` (30),
  `name_const = имя события`, `peerId` — id пира (`1..0xFFFFFFFE`,
  `0xFFFFFFFF` запрещён).
- CRC32 считается по всему контейнеру с обнулённым полем CRC.
- Константы: `INT32`, `UINT32`, `FLOAT32`, `STRING`, `NAME`, `ARRAY`.
- Инструкции: 1 байт opcode, little-endian операнды, absolute u16 jump.
- Верификатор проверяет CRC, границы, jump-цели, стек, переменные, константы,
  функции и события до исполнения; для `remote` требует валидное имя и
  ненулевой `peerId`, для локальных событий — `peerId == 0`.

Полный список опкодов — `src/runner/bytecode/opcodes.yaml`. `scripts/generators/opcodes.mjs`
генерирует C++-таблицу `src/runner/bytecode/Opcode.h`; TypeScript-таблица
приходит из пакета `vuesp-components/script/core`.

## Хранение

v3: по одному файлу VSF3 на скрипт — `/scripts/<name>.bc` (включая `boot`).

```text
Header 12 байт:
  magic "VSF3" | codeSize u16le | sourceSize u16le | sourceCrc u32le

VBC3-контейнер (codeSize байт, собственный CRC)
UTF-8 исходник (sourceSize байт, <= 2048, без нормализации)
```

- имена lowercase, 1–15 символов, уникальные;
- `boot` ищется по точному имени; если его нет — автозапуска нет;
- загрузка идёт через `/tmp/upload.bc` → `rename`; перед переименованием
  проверяются заголовок, CRC исходника (блоками по 64 байта) и контейнер;
- VM читает только заголовок и байткод, исходник при выполнении не трогается;
- Файлы с неподдерживаемой версией отклоняются. Перед обновлением
  экспортируйте исходники; образ LittleFS заменяет пользовательские файлы.

В RAM держатся имена, карта `name → внутренний id` и кэш контейнеров
(`VBC_CACHE_SLOTS`, default 6). Неактивные скрипты вытесняются.

## HTTP API

Все маршруты требуют ту же авторизацию, что и остальные страницы. Через HTTP
идут только редкие операции; команды и статус — по WebSocket.

| Метод | Путь | Назначение |
|---|---|---|
| GET | `/api/vm/capabilities` | JSON: VM, лимиты, слоты, функции, события |
| GET | `/api/vm/list` | JSON: `[{"name":"boot","state":10}]` |
| GET | `/api/vm/bytecode?name=boot` | скачать файл VSF3 целиком |
| POST | `/api/vm/bytecode?name=boot&request=1&run=1` | загрузить файл VSF3 (тело запроса) |
| GET | `/api/peer/rpc?peer=<id>&cmd=events.list[&page=]` | локальный прокси read-only TEXT RPC к пиру (по требованию, таймаут 400 мс) |

Загрузка возвращает `202 Accepted` и `requestId`; результат сохранения
приходит сообщением `KEY_SCRIPTSTATUS`. Тело запроса пишется сразу во временный
файл, без буфера на весь файл в RAM; проверка VSF3 и контейнера выполняется в `loop()`.
Максимальный размер файла — 12 + codeSize + sourceSize (по умолчанию
12 + 512 + 2048 = 2572 байта).

Пример:

```bash
curl -u admin:admin \
  -H 'Content-Type: application/octet-stream' \
  --data-binary @out.bc \
  'http://<device>/api/vm/bytecode?name=boot&request=1&run=1'
```

`/api/peer/rpc` — минимальный read-only TEXT RPC поверх UDP discovery:
запрос `@<reqId> <cmd> [page] [args]`, ответ `!<reqId> ok end <payload>`,
`!<reqId> ok more <nextPage> <payload>` или `!<reqId> err <code> <text>`.
Единственная команда — `events.list [page]`; страницы берутся из
`src/generated/scriptEventsText.h` (строки `+name:args`, до 480 байт, без
`udp`/`remote`). Запрос уходит только по требованию (не на boot, не
периодически, не broadcast), таймаут 400 мс обрабатывается в `loop()` без
блокировки; до 2 запросов/с на отправителя, буфер запроса 128 байт, ответы
только unicast известному пиру. Подписки и доставка событий работают без
`events.list`.

## WebSocket

Тот же бинарный канал `/esp`:

- `KEY_SCRIPTCMD` (`ScriptCmd`) — команды:
  `STATUS`, `RUN`, `STOP`, `STOP_ALL`, `REMOVE`;
  поля `key`, `action`, `requestId`, `name[16]` (до 15 символов + NUL).
  Сохранение файла идёт через HTTP `POST /api/vm/bytecode`, а не
  WebSocket-командой.
- `KEY_SCRIPTSTATUS` (`ScriptStatus`, 24 байта) — результат и состояние:
  `key`, `result`, `state` (active/loaded/error/boot), `requestId`,
  `error`, `errorPc`, `name[16]` (до 15 символов + NUL).
- `KEY_VARS` (`Vars`) — глобальные переменные `$vars` для всех скриптов и
  панели: чтение кадром с ключом, запись — полным кадром с `command = CMD.SET`;
  изменения из скриптов рассылаются клиентам с троттлингом 100 мс.

Статус приходит после каждой команды и после завершения HTTP-загрузки;
`requestId` связывает ответ с загрузкой. Отдельного `/api/vm/status` нет.

## Аргументы событий

Обработчики объявляются стрелочной функцией с именованными параметрами:

```js
on('btn_c', (gpio, value, count) => {
  log('click', gpio, value, count);
});
```

- параметры хранятся во внутренних слотах `$e0…$e3`;
- видны только внутри этого обработчика;
- только чтение;
- у каждого вызова свои значения (они хранятся в контексте);
- `call()` не наследует аргументы обработчика.

| Событие | Параметры |
|---|---|
| `btn` | `gpio, value` |
| `btn_c` | `gpio, value, count` |
| `btn_l` | `gpio, value` |
| `btn_r` | `gpio, value` |
| `time` | `hours, minutes` |
| `udp` (id 10) | `peer, type, size`; значение — `getData(type)` |
| `modbus_read` (id 20) | `address, count, fc` |
| `modbus_write` (id 21) | `address, count, fc` |
| `modbus_error` (id 22) | `address, error` |
| `remote` (id 30) | внутреннее событие подписок: обработчик `subscribe(peerId, 'event', (type, size) => ...)`, значение — `getData(type)` |

`getData(type)` (id 8, `ret: any`) читает типизированное значение текущего
события — и для UDP (`on('udp', (peer, type, size) => ...)`), и для удалённых
событий. Типы общие: `0` text (до 31 символа), `1` int32, `2` uint32, `3`
float32, `4` bytes (до 64 элементов); константы — `DEF_UDP_TEXT/INT/UINT/FLOAT/BYTES`.
При несовпадении типа возвращается ноль/пустое значение. Данные доступны
только внутри активного обработчика; приём UDP приостанавливается на время
его работы (один общий guard).

Тайминги кнопочных событий: `btn_c`, `btn_l`, `btn_r` требуют input с `isButton` (нормализуется к `CHANGE`, антидребезг 20 мс); `btn_c` приходит после отпускания и паузы больше 1000 мс с накопленным `count`, `btn_l` — при отпускании при удержании больше 1000 мс и не больше 2000 мс (при удержании больше 2000 мс не приходит), `btn_r` — повтор каждые 100 мс при удержании больше 2000 мс.

`on(...)` всегда использует стрелочную функцию с именованными параметрами.
`MAX_EVENT_PARAMS = 4` — до 4 аргументов локального события; параметры
хранятся во внутренних слотах `$e0…$e3`.
Переменные `$u/$i/$f/$s/$a` локальны для загруженного
скрипта: одинаковые имена в разных скриптах — разные переменные. `$p`
остаются общими, потому что порт один на всех. `$vars` (`u0..u9`, `i0..i9`,
`f0..f4`, `s0..s1`) — общие для всех скриптов и панели, живут в RAM и не
сохраняются между перезагрузками.

## Удалённые события

Событие `remote` (id 30, `dynamicArgs: true`) обслуживает подписки между
устройствами по Vuesp Discovery. Подписка объявляется одной top-level
конструкцией; имя события — это ключ данных, по которому издатель публикует
значение через `emit(name, value)`:

```js
// издатель
emit('temperature', $f0);       // float32
emit('mode', 'auto');           // text
emit('levels', [1, 2, 3]);      // bytes

// подписчик
subscribe(12882553, 'temperature', (type, size) => {
  if (type == DEF_UDP_FLOAT) log(getData(type));
});
subscribe(12882553, 'levels', (type, size) => {
  if (type == DEF_UDP_BYTES) {
    $a0 = getData(type);
    log(len($a0));
  }
});

unsubscribe(12882553, 'temperature');   // 1–2 аргумента, возвращает 1/0
```

- `subscribe(peerId, 'event', (type, size) => { ... })` — только top-level
  (не внутри `if`/`while`/`on`/`subscribe`). `peerId` — десятичный литерал
  `1..4294967294`. Имя события — lowercase, 1–16 символов,
  `[a-z_][a-z0-9_-]*`. Имена динамические: новое событие не нужно объявлять
  в манифесте.
- Контракт обработчика — `(type, size)`; значение читается через `getData(type)`.
  Типы общие с UDP: `0` text (до 31 символа), `1` int32, `2` uint32, `3`
  float32, `4` bytes (до 64 элементов), константы
  `DEF_UDP_TEXT/INT/UINT/FLOAT/BYTES`. При несовпадении типа `getData`
  возвращает ноль/пустое значение. Payload доступен только внутри активного
  обработчика; приём UDP приостанавливается на время работы обработчика
  (единый guard для UDP и удалённых событий).
- `emit(name, value)` — внешняя функция: публикует типизированное значение
  подписчикам события `name` и возвращает число доставок (`0`, если подписчиков
  нет или значение/имя недопустимы). Поддерживаются text (до 31), int32,
  uint32, float32 и массив байт (до 64). Доставка только unicast устройствам с
  активной подпиской `SUBSCRIBE`, без broadcast. Имена `udp`/`remote` не
  публикуются: `emit` их отклоняет.
- Только верхний уровень скрипта: внутри `if`/`while`/`on`/`subscribe`
  запрещено. Дубликат `(peerId, eventName)` запрещён; разные пиры на одно имя
  разрешены.
- Фильтр — условием в теле обработчика; аргумент-filter у `subscribe` удалён.
  Старые `on('remote', ...)` и ручные `subscribe(peer, 'event')` /
  `subscribe(peer, 'event', filter)` удалены из API и отклоняются компилятором.
- `unsubscribe(peerId[, 'event'])` остаётся внешней функцией (1–2 аргумента):
  снимает одну или все подписки на устройство, возвращает `1`/`0`.
- В контейнере VBC3 запись handler table (11 байт) хранит `event_id = remote`
  (30), `name_const = "<event>"` и `peerId u32 LE`; локальные `on(...)`
  пишут `peerId = 0`. Контейнеры с неподдерживаемой версией отклоняются.
- Компилятор кладёт в основной код (до `HALT`) сгенерированный runtime-вызов
  `subscribe(peerId, 'event')` (2 аргумента, результат отбрасывается), чтобы
  зарегистрировать подписку при запуске скрипта; после ребута подписки не
  сохраняются — скрипт с `subscribe(...)` должен снова запуститься (обычно
  `boot`).
- VM: локальный `emitEvent` не вызывает remote-обработчики, а
  `emitRemoteEvent(peerId, name, count, params)` вызывает только обработчики с
  `event_id == remote`, тем же `peerId` и тем же `name_const`; локальный
  обработчик с тем же именем не запускается. Именованные события, эмитнутые
  через VM, публикуются подписчикам по observer-хуку, кроме `udp` и `remote`.
- Декомпилятор выводит combined-форму
  `subscribe(peerId, 'event', (type, size) => { ... })`, скрывая сгенерированный
  runtime-вызов `subscribe(peerId, 'event')` из основного кода. Пользовательские
  имена параметров в байткоде не хранятся.
- Редактор понимает `subscribe(peerId, 'event', (type, size) => ...)`: подсказка
  `subscribe(` показывает известные discovered-устройства как
  `12882553 (192.168.11.46)` и вставляет десятичный id; имена событий и
  параметры берутся из кэша `events.list` и локального манифеста.
- Подписки: входящая таблица пира до 16 записей, исходящая до 8 (на ESP8266 —
  4/4), lease 30 с с продлением примерно каждые 10 с; общий лимит отправки —
  10 событий/с на пира, лишнее отбрасывается; в RAM, без сохранения во flash.

### Протокол EVENT (0x0A) v2

События между устройствами передаются в событийном пакете `EVENT` (`0x0A`)
вместе с общим заголовком и `targetId LE`. Протокол обновлён до v2 без
обратной совместимости; отдельного пакета `DATA` нет. Раскладка кадра:

```text
common header: type u8 (0x0A) | sourceId u32 BE        (5 байт)
targetId u32 LE | nameLen u8 | name[nameLen] | kind u8
kind 0: count u8 | count * int32 LE                    (старые int-аргументы)
kind 1: valueType u8 | payload
        0 text   (<= 31 символ)
        1 int32  (ровно 4 байта LE)
        2 uint32 (ровно 4 байта LE)
        3 float32 (ровно 4 байта LE)
        4 bytes  (<= 64 байта)
```

- `nameLen` — 1..16, имя lowercase `[a-z_][a-z0-9_-]*`; `udp`/`remote` не
  публикуются (`emit` их отклоняет). Получатель проверяет `targetId == _myId`
  и отбрасывает некорректные кадры.
- Максимальный кадр `EVENT` v2 — 92 байта:
  `5 + 4 + 1 + 16 + 1 + 1 + 64 = 92`.
- Для `kind 0` `count` — 0..4 (до 4 `int32`-аргументов). Для `kind 1`
  `valueType` — 0..4, числовые значения строго 4 байта, text до 31 символа,
  bytes до 64 байт.
- Старый `EVENT` v1 не поддерживается; устройства с несовместимой версией
  отбрасывают кадр.

UDP-отправка (`udp(peer, value)`) остаётся fire-and-forget прямыми пакетами
`USER_*` и использует общий с `emit` типизированный payload/`getData`/коды
`DEF_UDP_*`.

## Лимиты v1

Все лимиты движка собраны в `vuesp.config.yaml` и попадают в прошивку через
`src/generated/vuespConfig.h` и `src/generated/scriptManifest.h`. Профили кэша
задаются через `build_flags` и переопределяют значения из манифеста:

- до 15 сохранённых скриптов; 6 в RAM-кэше по умолчанию
  (`VBC_CACHE_SLOTS`, переопределяется при сборке);
- до 512 байт контейнера на скрипт по умолчанию
  (`VBC_MAX_CODE_BYTES`, профили 256/512/1024);
- профили кэша: `basic` 256×12, `standard` 512×6, `pro` 1024×3
  (произведение слотов на размер не больше 12 КБ);
- слоты: `$u0..$u9`, `$i0..$i9`, `$f0..$f4`, `$s0..$s1`, `$a0..$a4`,
  `$p0..$p39`, `$e0..$e3` (внутренние слоты события), `$c0..$c3`; `$pN` — номер
  GPIO, для `N > 15` компилятор использует wide-опкоды `LOAD_PORT`/`STORE_PORT`;
- стек до 64 значений;
- пул локальных переменных `VBC_VAR_POOL_BYTES` (по умолчанию 3072 B,
  минимум 2048 B) делится между загруженными скриптами;
- до 4 аргументов у `call('name', ...)`, без возврата;
- глубина вызовов до 4 (`VBC_MAX_CALL_DEPTH`);
- рекурсия запрещена;
- 32 инструкции или 300 µs на контекст за проход, 3 ms общий бюджет;
- `wait` не блокирует loop;
- ошибка останавливает только свой контекст и попадает в `KEY_SCRIPTSTATUS`;
- контейнер VBC3 (magic `VBC3`, `version = 3`); контейнеры с неподдерживаемой версией отклоняются;
- `MAX_EVENT_PARAMS = 4` — аргументы локальных событий (и `EVENT` kind 0);
  удалённый typed-обработчик получает `(type, size)` и значение через
  `getData(type)`; подписки 16/8 (на ESP8266 — 4/4), lease 30 с с
  продлением ~10 с.

## Добавление события, функции или лимита

События, функции и лимиты задаются в `vuesp.config.yaml`: события —
`script.events`, функции — `script.functions`, лимиты — `script.*`.
Сгенерированные файлы руками не правятся.

1. Добавьте запись в `script.events`:

   - `id` — уникальный и стабильный навсегда: он хранится в VBC3-контейнере и
     по нему рантайм находит обработчик;
   - `name` — контракт скрипта (`on('time', (hours, minutes) => { ... })`);
   - `params` — число аргументов, до `MAX_EVENT_PARAMS`;
   - `args` — канонические имена для редактора и декомпилятора; в контейнере
     не сохраняются, поэтому переименование безопасно;
   - `dynamicArgs: true` — событие без фиксированного списка аргументов
     (используется для `remote`, id 30 — внутреннего события подписок; в
     скриптах объявляется через `subscribe(peerId, 'event', (type, size) => ...)`,
     `on('remote', ...)` удалён; вместе с `args` не комбинируется).
   - `subscribe`/`unsubscribe` остаются в `script.functions`: сгенерированный
     runtime-вызов `subscribe(peerId, 'event')` использует id функции, ручные
     вызовы `subscribe(...)` компилятор отклоняет; `unsubscribe(...)` доступен
     как обычная функция.

   Из `script.events` и событий включённых модулей также генерируется
   `src/generated/scriptEventsText.h` для `events.list`: строки
   `+name:arg1,arg2,...` без `udp` и `remote`, страницы до 480 байт.

2. Сгенерируйте манифесты:

   ```bash
   cd vue && npm run config     # C++-манифесты (включая scriptEventsText.h)
   npm run manifest             # TS-манифест для редактора
   ```

   `src/generated/scriptManifest.h` и `src/generated/scriptEventsText.h` —
   generated, руками не править. `npm run build-web` запускает генерацию
   автоматически.

3. При необходимости вызовите событие из `loop()` (не из ISR):

   ```cpp
   bytecodeService.vm().emitEvent("time", 2, hours, minutes);
   ```

   Именованный вызов уведомляет observer удалённых подписок (кроме `udp` и
   `remote`) и запускает локальные обработчики.

4. Проверьте, что сгенерированные файлы не устарели:

   ```bash
   cd vue && npm run manifest:check && npm run config:check
   ```

Функции и лимиты добавляются так же — в `script.functions` и `script.*`.
Реализацию эмиттера события или внешней функции всё равно нужно написать
руками: манифест описывает контракт, а не поведение.

Функции и события модулей попадают в манифест только при включённом модуле;
на конкретном устройстве авторитетен ответ `/api/vm/capabilities`.

Заполнение RAM/flash — см. актуальный отчёт сборки.

## Тесты

```bash
# TS compiler/decompiler
cd vue && npm run test:script

# C++ reader/verifier/VM
cd ..
g++ -std=c++11 -I src -I src/tests -o /tmp/test_bytecode \
  src/tests/test_bytecode.cpp \
  src/runner/bytecode/BytecodeFormat.cpp \
  src/runner/bytecode/BytecodeInstruction.cpp \
  src/runner/bytecode/BytecodeVerifier.cpp \
  src/runner/bytecode/VariablePool.cpp \
  src/runner/bytecode/OpMath.cpp \
  src/runner/bytecode/BytecodeVM.cpp \
  src/runner/bytecode/BytecodeVMValues.cpp \
  src/runner/bytecode/BytecodeVMVariables.cpp \
  src/runner/bytecode/BytecodeVMCalls.cpp \
  src/runner/bytecode/BytecodeVMEvents.cpp \
  src/discovery/RemoteEvents.cpp \
  src/discovery/RemoteEventsPublisher.cpp \
  src/discovery/RemoteEventsSubscriber.cpp \
  src/discovery/RemoteEventsScript.cpp \
  src/tests/arduino_stub.cpp
/tmp/test_bytecode

# C++ хранилище скриптов (VSF3 + ScriptFiles + сервис)
make -C src/tests test_script_files
src/tests/test_script_files
```

## Не входит в v1

- пользовательские функции с локальными переменными (v1.5);
- возврат значений из `call`;
- замыкания;
- short-circuit `&&`/`||`;
- динамический индекс порта.
