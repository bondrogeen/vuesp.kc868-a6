# ScriptRunner — bytecode scripts

Version: 7.2.0
Updated: 2026-12-29

> The only engine: the source is compiled in the browser into a VBC3 container
> (magic `VBC3`, `version = 3`), the firmware verifies it and executes it. The
> text runner and `scripts.txt` are removed; containers with an unsupported
> version are rejected. Format details: [bytecode-v1.md](./bytecode-v1.md).

## Introduction

ScriptRunner controls ports, variables, events and external device functions.
Scripts are written in the `/script/` studio, compiled in the browser and stored
on the device as per-script VSF3 files `/scripts/<name>.bc`; the file keeps the
original UTF-8 source, so the editor restores it verbatim (no decompile).

Highlights:

- compilation and diagnostics run in the browser; the MC executes verified bytecode;
- up to 15 scripts; the script named `boot` starts automatically;
- `wait()` does not block `loop()`;
- an error stops only its own script and is reported by `KEY_SCRIPTSTATUS` over WebSocket;
- the studio can import a source file (`.js`, `.txt`, `.vjs`) and export the current script as `.js`;
- status is shown by the tab dot, logs open in a separate panel;
- scripts can subscribe to events published by other Vuesp Discovery devices.

## Basic Rules

- The syntax is JavaScript-like, but variables are fixed slots.
- Statements are separated by `;`; line breaks are allowed.
- Comments: `//` and `/* */`.
- Strings use single or double quotes with escapes.
- A script without `on(...)` runs top to bottom; handlers are triggered by events.

## Variables

| Slot | Meaning | Available |
|---|---|---|
| `$uN` | unsigned integer | 0–9 |
| `$iN` | signed integer | 0–9 |
| `$fN` | float | 0–4 |
| `$sN` | string (up to 31 chars) | 0–1 |
| `$aN` | array (up to 64 bytes) | 0–4 |
| `$pN` | GPIO (pin number) | 0–39 |
| `$cN` | `call()` parameters | 0–3, read-only |

`$u/$i/$f/$s/$a` are local to the loaded script: the same name in different
scripts means different variables. `$p` is shared hardware. Local variable
memory is limited by `script.varPoolBytes` (default 3072 B, minimum 2048 B).

`$name` (for example `$info.firmware`) is a device data variable. Available names and
types come from `/api/vm/capabilities` and the device suggestions. `$info.date` is
writable; the other `info` fields are read-only.

### Shared Variables `$vars`

`$vars` holds shared variables for all scripts and the web panel (the `Vars`
struct). They live in RAM, are not persisted across reboots and are readable and
writable from any script:

| Field | Type | Available |
|---|---|---|
| `$vars.uN` | unsigned integer (32-bit) | 0–9 |
| `$vars.iN` | signed integer (32-bit) | 0–9 |
| `$vars.fN` | float | 0–4 |
| `$vars.sN` | string (up to 31 chars) | 0–1 |

```js
$vars.u0 = $vars.u0 + 1;
$vars.s0 = 'ready';
```

The panel reads and updates the same values through the `KEY_VARS` WebSocket
message (`command = CMD.SET` to write).

## Working with Ports

```js
$p13 = 255;      // write (0–255 for PWM)
$u0 = $p13;      // read
```

The number is the GPIO. Input/output mode comes from the device port settings;
writing an input does not change its mode.

## Events

```js
on('btn_c', (gpio, value, count) => {
  log('gpio', gpio, 'value', value, 'count', count);
});
```

Events: `btn`, `btn_c`, `btn_l`, `btn_r`, `time`, `udp` (`peer, type, size`;
payload via `getData(type)`); when Modbus is enabled: `modbus_read`,
`modbus_write` (`address, count, fc`) and `modbus_error` (`address, error`). Arguments are declared as handler
parameters: `on('btn_c', (gpio, value, count) => { ... })`. They are local to
that handler and read-only. `on(...)` always uses an arrow function with named
parameters. `time` passes `hours, minutes` from the device uptime clock. The
`btn` event is emitted on a confirmed input level change: for the `CHANGE`
interrupt the change is confirmed after a 20 ms debounce window
(`GPIO_DEBOUNCE_MS`) that restarts on every edge; `RISING`/`FALLING` have no
debounce. Gesture button events `btn_c`, `btn_l`, `btn_r` work only for an input
with the button flag enabled (`isButton`), which is normalized to `CHANGE`. In
the `btn_c`/`port_c` events, `count` is the number of button/input presses in a
series: the next press must start within 1000 ms (`CLICK_WINDOW`) after the previous release for
`count` to accumulate; the event is emitted after release and a pause longer
than 1000 ms with the accumulated `count`, then the counter resets. A single
press gives `count` 1. `btn_l` is emitted on release when the hold is longer
than 1000 ms (`LONG_PRESS_TIME`) and at most 2000 ms (`REPEAT_START_TIME`); when
held longer than 2000 ms `btn_l` is not emitted. `btn_r` is emitted repeatedly
every 100 ms (`REPEAT_INTERVAL`) while the button is held longer than 2000 ms.

The event and function list is generated from `vuesp.config.yaml`:
`src/generated/scriptManifest.h` is C++, `vue/src/generated/scriptManifest.ts`
is for the editor; `/api/vm/capabilities` is authoritative for a running device.

## Typed Data (getData)

`getData(type)` reads the typed payload of the current event — both in a UDP
handler (`on('udp', (peer, type, size) => ...)`) and in a remote event handler
(`subscribe(peerId, 'name', (type, size) => ...)`). `type` and `size` are event
arguments, so the payload is not duplicated. Type codes are shared:

| `type` | result |
|---|---|
| `0` | string, up to 31 characters |
| `1` | int32 |
| `2` | uint32 |
| `3` | float32 |
| `4` | byte array, up to 64 items |

Constants are `DEF_UDP_TEXT/INT/UINT/FLOAT/BYTES` (0..4). On a type mismatch
`getData` returns zero or an empty value. The value is readable only while the
active handler runs; UDP receive pauses while a payload handler is active (one
shared guard for UDP and remote events).

## Remote Events (Between Devices)

Devices exchange events over the same discovery UDP socket. The event name is
the data key: it is transmitted as a string (lowercase, 1–16 characters,
`[a-z_][a-z0-9_-]*`); local event ids never leave the device. There is no
separate `DATA` packet: typed values travel in `EVENT` (`0x0A`) v2 (see "EVENT
Protocol v2"). The protocol has no backward compatibility with `EVENT` v1 —
mismatched frames are dropped.

The publisher emits a typed value to subscribers with `emit(name, value)`:

```js
emit('temperature', $f0);   // float32
emit('mode', 'auto');       // text
emit('levels', [1, 2, 3]);  // bytes (up to 64)
```

`emit` returns the number of deliveries (`0` when there are no active
subscribers or the arguments are invalid). The name is lowercase 1–16
characters, `[a-z_][a-z0-9_-]*`; `udp` and `remote` names are rejected. The
value is text (up to 31 characters), int32, uint32, float32 or a byte array (up
to 64 items). Delivery is unicast to devices with an active `SUBSCRIBE` entry
only, with no broadcast.

A subscription is declared by a single top-level `subscribe` statement with the
decimal device id, event name and an arrow function; the handler receives
`(type, size)` and reads the value via `getData(type)`:

```js
// subscribe to the 'temperature' event of device 12882553 (192.168.11.46)
subscribe(12882553, 'temperature', (type, size) => {
  if (type == DEF_UDP_FLOAT) {
    log('temperature', getData(type));
  }
});

subscribe(12882553, 'levels', (type, size) => {
  if (type == DEF_UDP_BYTES) {
    $a0 = getData(type);      // byte array, up to 64 items
    log(len($a0));
  }
});

unsubscribe(12882553, 'temperature');   // remove the subscription
```

- `subscribe(peerId, 'event', (type, size) => { ... })` — top level only (not
  inside `if`/`while`/`on`/`subscribe`). `peerId` is a decimal literal
  `1..4294967294` (`0xFFFFFFFF` is broadcast and is rejected). The editor
  suggests known devices as `12882553 (192.168.11.46)` and inserts the decimal
  id.
- Names are dynamic: no manifest declaration is needed.
- The handler receives `(type, size)`; types are shared with UDP: `0` text (up
  to 31 characters), `1` int32, `2` uint32, `3` float32, `4` bytes (up to 64
  items), constants `DEF_UDP_TEXT/INT/UINT/FLOAT/BYTES`. On a type mismatch
  `getData` returns zero or an empty value. The value is readable only inside
  the active handler; UDP receive pauses during that handler.
- A duplicate `(peerId, eventName)` handler is rejected; the same event name
  for different peers is allowed.
- There is no filter argument to `subscribe`: write the condition in the
  handler body. The old `on('remote', ...)` form and manual
  `subscribe(peer, 'event')` / `subscribe(peer, 'event', filter)` calls are
  removed from the API and rejected by the compiler with a hint for the new
  syntax.
- `unsubscribe(peerId[, 'event'])` remains an external function (1–2
  arguments), returning `1` if an entry was removed and `0` otherwise. Without
  a name it removes all subscriptions for that device. The local entry is
  removed immediately; on the publisher the entry expires with the lease
  within 30 s.
- `udp(peer, value)` and `emit(name, value)` are different channels: `udp`
  sends direct `USER_*` packets to one device (the receiver gets
  `on('udp', ...)`), while `emit` publishes a named value only to active
  subscribers. Both share the typed payload, `getData` and `DEF_UDP_*`
  constants.

Limits and lifecycle:

- incoming subscriptions on the publisher: up to 16 (up to 4 on ESP8266);
- outgoing subscriptions on the subscriber: up to 8 (up to 4 on ESP8266); the
  limits can be overridden at build time with `VUESP_MAX_EVENT_SUBS_IN` /
  `VUESP_MAX_EVENT_SUBS_OUT`;
- lease 30 s; the subscriber renews about every 10 s while the publisher is
  visible in discovery; if the publisher is not discovered yet, the entry
  waits for it to appear;
- subscriptions live in RAM only and do not survive a reboot: `subscribe(...)`
  runs when the script starts, so after a subscriber reboot the script with
  `subscribe(...)` must run again — usually the `boot` script;
- the publisher removes an entry when the lease expires or when the peer is
  lost from discovery, and rate-limits outgoing events with a shared limit of
  up to 10 events/s per peer (for named events and `emit`); excess is dropped;
- `emit` delivers unicast only and never broadcasts; `udp` and `remote` events
  are not forwarded, to prevent loops.

### EVENT Protocol (0x0A) v2

The `EVENT` (`0x0A`) packet uses the common header (type + `sourceId` u32 BE)
and `targetId` u32 LE; there is no separate `DATA` packet. Frame layout:

```text
targetId u32 LE | nameLen u8 | name[nameLen] | kind u8
kind 0 (old firmware args): count u8 | count * int32 LE
kind 1 (typed value): valueType u8 | payload
        0 text (<= 31), 1 int32, 2 uint32, 3 float32, 4 bytes (<= 64)
```

The maximum frame is 92 bytes (`5 + 4 + 1 + 16 + 1 + 1 + 64`). For `kind 0`,
`count` is 0..4; for `kind 1`, numeric values are exactly 4 bytes LE, text is
up to 31 characters, bytes are up to 64. The receiver checks
`targetId == _myId` and drops malformed frames. There is no backward
compatibility with the old `EVENT` v1.

## Peer Event List (read-only TEXT RPC)

The published event catalog is generated into the firmware from
`script.events` and enabled module events: lines `+name:arg1,arg2,...` (without
`udp` and `remote`), pre-sliced into pages of at most 480 bytes. On the device
it is available over the existing discovery UDP channel inside
`PacketType::TEXT` (0x00), on demand only:

- request: `@<reqId> <cmd> [page] [args]`;
- reply: `!<reqId> ok end <payload>`, `!<reqId> ok more <nextPage> <payload>` or
  `!<reqId> err <code> <text>`.

The only command is `events.list [page]` (default page 0; a non-last page replies
`more <nextPage>`, the last one `end`; an out-of-range page returns
`err range`). `help` returns registered command names (with `script` enabled
this is `events.list`). The channel is read-only: mutating commands are
rejected (`err readonly`), and no `modbus`/`info`/`data` commands are
registered. Limits: 128-byte request buffer, up to 2 requests/s per sender,
replies are unicast to the known peer only; unknown command — `err unknown`,
oversized request — `err toolarge`, malformed request — `err badreq`, rate
limit — `err rate`.

The device web UI exposes the same query through a local proxy (with the usual
HTTP auth):

```text
GET /api/peer/rpc?peer=<id>&cmd=events.list[&page=]
```

The request is sent to the peer on demand only (not at boot, not periodically,
not broadcast); waiting for the reply does not block `loop()` (400 ms timeout,
up to 4 concurrent requests). Replies are JSON:

- success: `{"state":true,"status":"ok","more":false,"payload":"..."}`; a
  non-last page adds `"more":true,"nextPage":N`. `payload` contains the catalog
  lines separated by `\n`;
- peer error: `{"state":false,"status":"err","code":"...","text":"..."}`;
- local HTTP proxy error: `{"state":false,"error":"..."}` with HTTP status
  400/404/409/502/503/504 (`request`/`peer`/`busy`/`send`/`offline`/`timeout`).

The event list is not required for subscriptions: `subscribe(...)`, delivery
and handlers work without any `events.list` request. The `events.list` cache is
used by the editor for event/parameter hints in `subscribe(...)` and by the
decompiler for canonical argument names.

## Control Structures

```js
if ($u0 > 10) {
  $p13 = 255;
} else {
  $p13 = 0;
}

while ($u0 < 5) {
  $u0 = $u0 + 1;
  if ($u0 == 3) { continue; }
  if ($u0 == 5) { break; }
  wait(100);
}
```

`wait(1000)` pauses only the current script for the given number of milliseconds.
The optional second argument is a unit string: `wait(2, 's')`, `wait(500, 'ms')`,
`wait(5, 'm')`, `wait(1, 'h')`. The value must be an integer in `0..0xffffffff`;
the old suffix form without quotes is no longer supported. `return` ends
an event handler.

## Logging (log)

```js
log('text', $u0, $s0);
```

Up to 8 arguments. Messages appear in the studio log panel and in the
`KEY.MESSAGE` WebSocket message.

## Expressions and Operators

- arithmetic: `+ - * / %`, unary `-`;
- bitwise: `& | ^ ~ << >>`;
- comparisons: `== != < <= > >=`;
- logical: `&& || !`;
- ternary: `$u0 > 5 ? 100 : 0`;
- parentheses and standard precedence.

> `&&`/`||` do not short-circuit — both sides are always evaluated.

## Working with Arrays

```js
$a0 = [1, 2, 3];
$u0 = get($a0, 1);
set($a0, 1, 9);
$u1 = len($a0);
```

Arrays hold bytes 0–255, up to 64 items. Indexing: `$a0[1]`.

## Working with Strings

```js
$s0 = 'hello';
$u0 = len($s0);
$u1 = ord($s0);
$s1 = chr(65);
```

Strings are concatenated with `+`. A `$sN` variable holds up to 31 characters.

## External Functions and Data

- `fade(gpio, value, time)` — smoothly change PWM/DAC;
- `udp(peer, value)` — send a value to a device discovered by Vuesp Discovery;
  `value` may be a string, number or array;
- `getData(type)` — typed value of the current event (UDP or remote; see "Typed
  Data");
- `emit(name, value)` — publish a typed value to subscribers of the named
  event/key; returns the delivery count (see "Remote Events");
- `subscribe(peerId, 'event', (type, size) => { ... })` — top-level
  subscription to an event of another Vuesp Discovery device (see "Remote
  Events"); manual calls are not supported;
- `unsubscribe(peerId[, 'event'])` — remove one or all subscriptions for a
  device (1–2 arguments, returns `1`/`0`);
- `ds(id)` — Dallas/OneWire temperature by 16-hex address or global index;
  `dsCount()` — number of sensors found;
- when Modbus is enabled (`features.modbus`): `mbRead(address, type, count?)`,
  `mbWrite(address, type, value, count?)`, `mbWritable(start, count, enabled?)`,
  `mbQuality(address)`;
- when I2C is enabled (`features.i2c`): `i2cScan()` returns addresses,
  `i2cRead(address, register, count?)` returns bytes (register `-1` reads without
  a register), `i2cWrite(address, value|array)` or
  `i2cWrite(address, register, value|array)` returns `1` on success;
- when USB is enabled (`features.usb`): `usbType(text)`, `usbKey(code, modifier?)`,
  `usbMouseMove(dx, dy)`, `usbMouseClick(button)`.

The available function set depends on the enabled modules (`features.*`).

The authoritative function/event list is `/api/vm/capabilities`; hint descriptions
live in the device project's `vue/json/suggestions.json`.

## Example Scripts

```js
// boot
log('boot');
$p13 = 128;
wait(500);
$p13 = 0;
```

```js
// button
on('btn_c', (gpio, value, count) => {
  log('click', gpio, value, count);
  $p13 = value ? 255 : 0;
});
```

```js
// chain
call('display');
```

`call('name', ...)` starts another saved script; arguments are available as
`$c0…$c3`. There is no return value and recursion is forbidden.

## Limitations

- up to 15 saved scripts, 6 RAM cache slots by default (`VBC_CACHE_SLOTS`);
- up to 512 bytes per script container by default (`VBC_MAX_CODE_BYTES`; profiles 256/512/1024);
- stack up to 64 values;
- up to 4 `call()` arguments, call depth 4;
- 32 instructions or 300 µs per script per pass, 3 ms total budget;
- script names: lowercase, 1–15 characters;
- container is VBC3 (magic `VBC3`, `version = 3`); containers with an unsupported version are rejected;
- remote events: `EVENT` v2 (maximum frame 92 bytes, no backward compatibility
  with v1), subscription tables 16/8 (4/4 on ESP8266), lease 30 s renewed about
  every 10 s, shared rate limit 10 events/s per peer, unicast only (no
  broadcast), RAM only, no flash persistence; text up to 31 characters, bytes
  up to 64, numeric values 4 bytes.

## Quick Reference

```js
$u0 = 0;                    // variable
$p13 = 255;                 // GPIO
$s0 = 'ok';
log($s0, $u0);
if ($u0 > 0) { ... } else { ... }
while ($u0 < 5) { $u0 = $u0 + 1; wait(100); }
on('btn_c', (gpio, value, count) => { log(gpio, value, count); });
call('other');
emit('temperature', $f0);
subscribe(12882553, 'temperature', (type, size) => {
  log(type, size, getData(type));
});
unsubscribe(12882553, 'temperature');   // remove the subscription
```
