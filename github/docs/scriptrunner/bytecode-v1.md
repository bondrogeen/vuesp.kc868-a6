# ScriptRunner Bytecode v1 (контейнер VBC2)

Версия: 7.1.0
Обновлено: 2026-12-27

Единственный движок ScriptRunner: исходник компилируется в байткод в вебе,
МК исполняет проверенный контейнер. Текстовый раннер удалён. Контейнер —
VBC2 (magic `VBC1`, `version = 2`); контейнеры VBC1 (`version = 1`)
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
- внешние функции (`fade`, `udp`, `udpData`, `unsubscribe`, `ds`,
  `dsCount`, при включённых модулях — `mbRead`/`mbWrite`/`mbWritable`/`mbQuality`,
  `i2cScan`/`i2cRead`/`i2cWrite`, `usbType`/`usbKey`/`usbMouseMove`/`usbMouseClick`
  и платовые); ручной вызов `subscribe` запрещён (см. «Удалённые события»);
- обработчики `on('event', (args) => { ... })`,
  top-level `subscribe(<peerId>, 'event', (args...) => { ... })`, `return`;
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
- цель загружается из пакета лениво;
- рекурсия запрещена, глубина вызовов — `VBC_MAX_CALL_DEPTH` (default 4);
- при нехватке слотов кэша — ошибка `NO_CACHE`.

## Компиляция и декомпиляция

В вебе:

- **Compile** — исходник → `.vbc`, diagnostics, disassembly, hex, размер и
  глубина стека;
- **Upload & Run** — сохранить в LittleFS и запустить;
- **Load from device** — скачать `.vbc` и декомпилировать в канонический
  исходник;
- **Import** — загрузить `.js`, `.txt` или `.vjs` в редактор;
- **Download** — сохранить текущий исходник как `.js`.

CLI:

```bash
node scripts/compile-script.mjs source.js out.vbc
```

Канонический кодогенератор детерминирован: одинаковый исходник и capability
profile дают одинаковый контейнер. Декомпилятор восстанавливает управляющие
блоки по block table, а выражения — симуляцией стека.

## Контейнер VBC2

Magic остался `"VBC1"`, версия контейнера — `version = 2`. Контейнеры с
`version = 1` (VBC1) отклоняются (`ParseError::VERSION`); обратной
совместимости нет.

```
0   4  "VBC1"
4   1  version = 2
5   1  flags
6   2  header_size
8   2  code_len
10  2  const_count
12  2  block_count
14  2  handler_count
16  2  entry_offset
18  2  stack_max
20  4  source_hash
24  4  crc32
28  ... const pool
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

v1: единый `/www/scripts.bc`.

```text
Header 14 байт:
  magic "VSP1" | version | count | flags | reserved | tocSize | tocCrc

TOC: count × 25 байт:
  name[16] | flags | codeOff u16 | codeLen u16 | codeCrc u32

Code blobs
```

- имена lowercase, 1–15 символов, уникальные;
- `boot` ищется по точному имени; если его нет — автозапуска нет;
- запись идёт через `scripts.bc.tmp` → `rename`, с `.bak` для отката;
- TOC и каждый code blob защищены CRC;
- старые `/www/scripts/<id>.vbc` не мигрируются и не используются;
- `/www/scripts.txt` больше не используется.

В RAM держатся TOC, карта `name → внутренний id` и кэш контейнеров
(`VBC_CACHE_SLOTS`, default 6). Неактивные скрипты вытесняются.

## HTTP API

Все маршруты требуют ту же авторизацию, что и остальные страницы. Через HTTP
идут только редкие операции; команды и статус — по WebSocket.

| Метод | Путь | Назначение |
|---|---|---|
| GET | `/api/vm/capabilities` | JSON: VM, лимиты, слоты, функции, события |
| GET | `/api/vm/list` | JSON: `[{"name":"boot","state":10}]` |
| GET | `/api/vm/bytecode?name=boot` | скачать контейнер (потоково) |
| POST | `/api/vm/bytecode?name=boot&request=1&run=1` | загрузить контейнер (тело запроса) |
| GET | `/api/peer/rpc?peer=<id>&cmd=events.list[&page=]` | локальный прокси read-only TEXT RPC к пиру (по требованию, таймаут 400 мс) |

Загрузка возвращает `202 Accepted` и `requestId`; результат сохранения
приходит сообщением `KEY_SCRIPTSTATUS`. Тело запроса пишется сразу во временный
файл, без 1-КБ буфера в RAM; проверка контейнера выполняется в `loop()`.

Пример:

```bash
curl -u admin:admin \
  -H 'Content-Type: application/octet-stream' \
  --data-binary @out.vbc \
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
  `STATUS`, `RUN`, `STOP`, `STOP_ALL`, `REMOVE`, `SAVE`
  (`SCRIPTACT_SAVE = 5`, используется HTTP-загрузкой);
  поля `action`, `flags`, `requestId`, `name[16]` (до 15 символов + NUL).
- `KEY_SCRIPTSTATUS` (`ScriptStatus`) — результат и состояние:
  `result`, `state` (active/loaded/error/boot), `packError`, `error`,
  `errorPc`, `name[16]` (до 15 символов + NUL).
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
| `udp` (id 10) | `peer, type, size` |
| `modbus_read` (id 20) | `address, count, fc` |
| `modbus_write` (id 21) | `address, count, fc` |
| `modbus_error` (id 22) | `address, error` |
| `remote` (id 30) | внутреннее событие подписок: аргументы из `subscribe(...)`, до 4, без `peer` |

Тайминги кнопочных событий: `btn_c`, `btn_l`, `btn_r` требуют input с `isButton` (нормализуется к `CHANGE`, антидребезг 20 мс); `btn_c` приходит после отпускания и паузы больше 1000 мс с накопленным `count`, `btn_l` — при отпускании при удержании больше 1000 мс и не больше 2000 мс (при удержании больше 2000 мс не приходит), `btn_r` — повтор каждые 100 мс при удержании больше 2000 мс.

`on(...)` всегда использует стрелочную функцию с именованными параметрами.
`MAX_EVENT_PARAMS = 4` теперь означает все аргументы события (без слота
`peer`); параметры хранятся во внутренних слотах `$e0…$e3` (до 4 аргументов).
Переменные `$u/$i/$f/$s/$a` локальны для загруженного
скрипта: одинаковые имена в разных скриптах — разные переменные. `$p`
остаются общими, потому что порт один на всех. `$vars` (`u0..u9`, `i0..i9`,
`f0..f4`, `s0..s1`) — общие для всех скриптов и панели, живут в RAM и не
сохраняются между перезагрузками.

## Удалённые события

Событие `remote` (id 30, `dynamicArgs: true`) обслуживает подписки между
устройствами по Vuesp Discovery. Подписка объявляется одной top-level
конструкцией:

```js
subscribe(12882553, 'port', (input, value) => {
  if (input == 13) {
    log(input, value);
  }
});

unsubscribe(12882553, 'port');   // 1–2 аргумента, возвращает 1/0
```

- `peerId` — десятичный литерал `1..4294967294`; параметры стрелки — только
  аргументы события (без `peer`), позиционные. Арность: для известного
  локального события или события из кэша `events.list` — точное число
  аргументов, иначе `0..4` (`MAX_EVENT_PARAMS = 4` — все аргументы события,
  без слота `peer`). Имя события — lowercase, 1–16 символов,
  `[a-z_][a-z0-9_-]*`.
- Только верхний уровень скрипта: внутри `if`/`while`/`on`/`subscribe`
  запрещено. Дубликат `(peerId, eventName)` запрещён; разные пиры на одно имя
  разрешены.
- Фильтр — условием в теле обработчика; аргумент-filter у `subscribe` удалён.
  Старые `on('remote', ...)` и ручные `subscribe(peer, 'event')` /
  `subscribe(peer, 'event', filter)` удалены из API и отклоняются компилятором.
- `unsubscribe(peerId[, 'event'])` остаётся внешней функцией (1–2 аргумента):
  снимает одну или все подписки на устройство, возвращает `1`/`0`.
- В контейнере VBC2 запись handler table (11 байт) хранит `event_id = remote`
  (30), `name_const = "<event>"` и `peerId u32 LE`; локальные `on(...)`
  пишут `peerId = 0`. Контейнеры VBC1 (`version = 1`) отклоняются.
- Компилятор кладёт в основной код (до `HALT`) сгенерированный runtime-вызов
  `subscribe(peerId, 'event')` (2 аргумента, результат отбрасывается), чтобы
  зарегистрировать подписку при запуске скрипта; после ребута подписки не
  сохраняются — скрипт с `subscribe(...)` должен запуститься снова (обычно
  `boot`).
- VM: локальный `emitEvent` не вызывает remote-обработчики, а
  `emitRemoteEvent(peerId, name, count, params)` вызывает только обработчики с
  `event_id == remote`, тем же `peerId` и тем же `name_const`; локальный
  обработчик с тем же именем не запускается. Максимум аргументов события — 4
  (без `peer`). Именованные события, эмитнутые через VM, публикуются
  подписчикам по observer-хуку, кроме `udp` и `remote`.
- Декомпилятор выводит combined-форму
  `subscribe(peerId, 'event', (args...) => { ... })`, скрывая сгенерированный
  runtime-вызов `subscribe(peerId, 'event')` из основного кода; имена
  аргументов берутся из локального манифеста/кэша `events.list`, при
  отсутствии схемы — позиционные `param0`, `param1`, .... Пользовательские
  имена параметров в байткоде не хранятся.
- Редактор понимает `subscribe(peerId, 'event', (args...) => ...)`: подсказка
  `subscribe(` показывает известные discovered-устройства как
  `12882553 (192.168.11.46)` и вставляет десятичный id; имена событий и
  параметры берутся из кэша `events.list` и локального манифеста.
- Подписки: входящая таблица пира до 16 записей, исходящая до 8 (на ESP8266 —
  4/4), lease 30 с с продлением примерно каждые 10 с; в RAM, без сохранения
  во flash.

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
- контейнер VBC2 (magic `VBC1`, `version = 2`); VBC1-контейнеры отклоняются;
- удалённые события: `MAX_EVENT_PARAMS = 4` (все аргументы события, без
  `peer`), подписки 16/8 (на ESP8266 — 4/4), lease 30 с с продлением ~10 с.

## Добавление события, функции или лимита

События, функции и лимиты задаются в `vuesp.config.yaml`: события —
`script.events`, функции — `script.functions`, лимиты — `script.*`.
Сгенерированные файлы руками не правятся.

1. Добавьте запись в `script.events`:

   - `id` — уникальный и стабильный навсегда: он хранится в `.vbc` и
     по нему рантайм находит обработчик;
   - `name` — контракт скрипта (`on('time', (hours, minutes) => { ... })`);
   - `params` — число аргументов, до `MAX_EVENT_PARAMS`;
   - `args` — канонические имена для редактора и декомпилятора; в `.vbc`
     не сохраняются, поэтому переименование безопасно;
   - `dynamicArgs: true` — событие без фиксированного списка аргументов
     (используется для `remote`, id 30 — внутреннего события подписок; в
     скриптах объявляется через `subscribe(peerId, 'event', (args...) => ...)`,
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
  src/runner/bytecode/BytecodeVM.cpp \
  src/tests/arduino_stub.cpp
/tmp/test_bytecode

# C++ pack format
g++ -std=c++11 -I src -I src/tests -o /tmp/test_bytecode_pack \
  src/tests/test_bytecode_pack.cpp \
  src/runner/bytecode/BytecodeFormat.cpp \
  src/runner/bytecode/BytecodePack.cpp
/tmp/test_bytecode_pack
```

## Не входит в v1

- пользовательские функции с локальными переменными (v1.5);
- возврат значений из `call`;
- замыкания;
- short-circuit `&&`/`||`;
- динамический индекс порта.
