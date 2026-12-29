import test from 'node:test';
import assert from 'node:assert/strict';

import {
  configureScriptCore,
  compile,
  decompile,
  readContainer,
  writeContainer,
  BYTECODE_EXAMPLES,
} from 'vuesp-components/script/core';
import type { CapabilityManifest, CompileError, CompileResult } from 'vuesp-components/script/core';
import { DEFAULT_MANIFEST, EVENT_ARG_NAMES } from './profile.ts';

configureScriptCore({ manifest: DEFAULT_MANIFEST, eventArgNames: EVENT_ARG_NAMES });

function errorsText(errors: readonly CompileError[]): string {
  return errors.map((err) => `${err.code}@${err.pos.line}:${err.pos.column} ${err.message}`).join('\n');
}

function ok(result: CompileResult): Uint8Array {
  assert.ok(result.ok, errorsText(result.errors));
  assert.ok(result.bytecode, 'bytecode is missing');
  return result.bytecode;
}

const constantsManifest: CapabilityManifest = {
  ...DEFAULT_MANIFEST,
  constants: [
    { name: 'DEF_UDP_TEXT', type: 'int', value: 0, group: 'udp', result: 'string', description: 'Text, 31 chars max' },
    { name: 'DEF_UDP_INT', type: 'int', value: 1, group: 'udp', result: 'number', description: 'int32' },
    { name: 'DEF_UDP_UINT', type: 'int', value: 2, group: 'udp', result: 'number', description: 'uint32' },
    { name: 'DEF_UDP_FLOAT', type: 'int', value: 3, group: 'udp', result: 'number', description: 'float32' },
    { name: 'DEF_UDP_BYTES', type: 'int', value: 4, group: 'udp', result: 'array', description: 'Bytes, 64 max' },
  ],
  constantArgs: { getData: ['udp'] },
};

function roundTrip(
  source: string,
  manifest: CapabilityManifest = DEFAULT_MANIFEST,
): { first: CompileResult; source: string; second: CompileResult } {
  const first = compile(source, { manifest });
  const bytecode = ok(first);
  const decoded = decompile(bytecode, { manifest });
  assert.ok(decoded.ok, errorsText(decoded.errors));
  assert.ok(decoded.source !== undefined);
  const second = compile(decoded.source, { manifest });
  const secondBytes = ok(second);
  const withoutCrc = (bytes: Uint8Array) => {
    const copy = Array.from(bytes);
    for (let i = 20; i < 24; i++) copy[i] = 0;
    return copy;
  };
  assert.deepEqual(withoutCrc(secondBytes), withoutCrc(bytecode));
  return { first, source: decoded.source, second };
}

test('simple assignment round-trips', () => {
  const result = roundTrip('$u0 = 5;');
  assert.equal(result.source, '$u0 = 5;\n');
});

test('decompile keeps one line per top-level statement', () => {
  const result = compile('$u0 = 1; $u1 = 2;');
  const decoded = decompile(ok(result), { manifest: DEFAULT_MANIFEST });
  assert.ok(decoded.ok, errorsText(decoded.errors));
  assert.equal(decoded.source, '$u0 = 1;\n$u1 = 2;\n');
});

test('device data fields read and write', () => {
  const result = roundTrip("$device.message = 'ok';\n$u0 = $device.analog;");
  assert.match(result.source, /\$device\.message = 'ok';/);
  assert.match(result.source, /\$u0 = \$device\.analog;/);
});

test('shared vars fields read and write', () => {
  const result = roundTrip(
    "$vars.u0 = 5;\n$vars.i0 = -3;\n$vars.f0 = 1.5;\n$vars.s0 = 'ok';\n$u0 = $vars.u0;\n$s0 = $vars.s1;",
  );
  assert.match(result.source, /\$vars\.u0 = 5;/);
  assert.match(result.source, /\$vars\.i0 = -3;/);
  assert.match(result.source, /\$vars\.f0 = 1\.5;/);
  assert.match(result.source, /\$vars\.s0 = 'ok';/);
  assert.match(result.source, /\$u0 = \$vars\.u0;/);
  assert.match(result.source, /\$s0 = \$vars\.s1;/);
});

test('getData receives the event type', () => {
  const result = roundTrip(
    "on('udp', (peer, type, size) => {\n  log(peer, type, size, getData(type));\n});",
    constantsManifest,
  );
  assert.match(result.source, /on\('udp'/);
  assert.match(result.source, /getData\(type\)/);
});

test('getData constant compiles to the same bytecode as its value', () => {
  const constant = compile('$u0 = getData(DEF_UDP_UINT);', { manifest: constantsManifest });
  const literal = compile('$u0 = getData(2);', { manifest: constantsManifest });
  const withoutCrc = (bytes: Uint8Array) => {
    const copy = Array.from(bytes);
    for (let i = 20; i < 24; i++) copy[i] = 0;
    return copy;
  };
  assert.deepEqual(withoutCrc(ok(constant)), withoutCrc(ok(literal)));
});

test('getData decompiles its argument back to a constant', () => {
  const result = roundTrip('$u0 = getData(2);', constantsManifest);
  assert.match(result.source, /getData\(DEF_UDP_UINT\)/);
});

test('getData constant assignment checks the target type', () => {
  assert.equal(compile('$u1 = getData(DEF_UDP_UINT);', { manifest: constantsManifest }).ok, true);
  assert.equal(compile('$s0 = getData(DEF_UDP_TEXT);', { manifest: constantsManifest }).ok, true);
  assert.equal(compile('$a1 = getData(DEF_UDP_BYTES);', { manifest: constantsManifest }).ok, true);

  const numericFromArray = compile('$u1 = getData(DEF_UDP_BYTES);', { manifest: constantsManifest });
  assert.equal(numericFromArray.ok, false);
  assert.equal(numericFromArray.errors[0]?.code, 'E_TYPE');

  const stringFromNumber = compile('$s0 = getData(DEF_UDP_UINT);', { manifest: constantsManifest });
  assert.equal(stringFromNumber.ok, false);
  assert.equal(stringFromNumber.errors[0]?.code, 'E_TYPE');

  const arrayFromNumber = compile('$a1 = getData(DEF_UDP_UINT);', { manifest: constantsManifest });
  assert.equal(arrayFromNumber.ok, false);
  assert.equal(arrayFromNumber.errors[0]?.code, 'E_TYPE');
});

test('dynamic getData type stays unchecked', () => {
  const result = compile(
    "on('udp', (peer, type, size) => { $u1 = getData(type); });",
    { manifest: constantsManifest },
  );
  assert.equal(result.ok, true);
});

test('emit publishes typed values and round-trips', () => {
  const result = roundTrip(
    "$u0 = emit('temp', 21);\n$u1 = emit('msg', 'hi');\n$u2 = emit('blob', $a0);",
  );
  assert.match(result.source, /emit\('temp', 21\);/);
  assert.match(result.source, /emit\('msg', 'hi'\);/);
  assert.match(result.source, /emit\('blob', \$a0\);/);
});

test('emit compiles external function id 5 with two arguments', () => {
  const result = compile("emit('temp', 21);");
  ok(result);
  assert.match(result.disassembly ?? '', /CALL_EXT 5 2/);
});

test('typed remote subscribe handler receives type and size and calls getData', () => {
  const source =
    "subscribe(12882553, 'temp', (type, size) => {\n  $u0 = size;\n  $u1 = getData(type);\n});";
  const bytecode = ok(compile(source));
  const container = readContainer(bytecode);
  assert.equal(container.handlers.length, 1);
  assert.equal(container.handlers[0]?.eventId, 30);
  assert.equal(container.handlers[0]?.peerId, 12882553);
  const decoded = decompile(bytecode, {
    manifest: DEFAULT_MANIFEST,
    eventArgNames: { temp: ['type', 'size'] },
  });
  assert.ok(decoded.ok, errorsText(decoded.errors));
  assert.match(decoded.source ?? '', /subscribe\(12882553, 'temp', \(type, size\) =>/);
  assert.match(decoded.source ?? '', /getData\(type\)/);
});

test('typed remote subscribe handler round-trips without cached arg names', () => {
  const result = roundTrip(
    "subscribe(12882553, 'temp', (type, size) => {\n  $u0 = size;\n  $u1 = getData(type);\n});",
  );
  assert.match(result.source, /subscribe\(12882553, 'temp', \(param0, param1\) =>/);
  assert.match(result.source, /getData\(param0\)/);
});

test('grouped constants do not leak into unrelated expressions', () => {
  const result = roundTrip('fade(0, 0, 1000);\n$u0 = 0;\n$u1 = 1;', constantsManifest);
  assert.doesNotMatch(result.source, /DEF_UDP_/);
});

test('ungrouped constants still decompile globally', () => {
  const manifest: CapabilityManifest = {
    ...DEFAULT_MANIFEST,
    constants: [{ name: 'DEF_ZERO', type: 'int', value: 0, description: 'zero' }],
  };
  const result = roundTrip('$u0 = 0;', manifest);
  assert.match(result.source, /DEF_ZERO/);
});

test('string, float and bool constants round-trip', () => {
  const manifest: CapabilityManifest = {
    ...DEFAULT_MANIFEST,
    constants: [
      { name: 'DEF_MODE_AUTO', type: 'string', value: 'auto', description: 'Auto' },
      { name: 'DEF_TEMP_MAX', type: 'float', value: 25.5, description: '°C' },
      { name: 'DEF_ON', type: 'bool', value: true, description: '1' },
    ],
  };
  const result = roundTrip(
    "$s0 = DEF_MODE_AUTO;\n$f0 = DEF_TEMP_MAX;\n$u0 = DEF_ON;",
    manifest,
  );
  assert.match(result.source, /DEF_MODE_AUTO/);
  assert.match(result.source, /DEF_TEMP_MAX/);
  assert.match(result.source, /DEF_ON/);
});

test('unknown constant is rejected', () => {
  const result = compile('$u0 = DEF_MISSING;', { manifest: constantsManifest });
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_UNKNOWN_CONSTANT');
});

test('udp send accepts text, number, array and a hex peer id', () => {
  const result = roundTrip("udp($p13, 'hi');\nudp($p13, 42);\nudp($p13, $a0);\nudp(0x00C49279, 1);");
  assert.match(result.source, /udp\(\$p13, 'hi'\);/);
  assert.match(result.source, /udp\(12882553, 1\);/);
});

test('read-only info field is rejected on write', () => {
  const result = compile('$info.freeHeap = 1;');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_DATA_READONLY');
});

test('read-only device field is rejected on write', () => {
  const result = compile('$device.now = 1;');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_DATA_READONLY');
});

test('operator precedence round-trips', () => {
  const result = roundTrip('$u0 = 1 + 2 * 3;');
  assert.equal(result.source, '$u0 = 1 + 2 * 3;\n');
});

test('parentheses are preserved by precedence', () => {
  const result = roundTrip('$u0 = (1 + 2) * 3;');
  assert.equal(result.source, '$u0 = (1 + 2) * 3;\n');
});

test('if/else round-trips', () => {
  const source = `$u0 = 1;
if ($u0 > 3) {
  $p2 = 255;
} else {
  $p2 = 0;
}`;
  const result = roundTrip(source);
  assert.match(result.source, /if \(\$u0 > 3\)/);
  assert.match(result.source, /else/);
});

test('while, break and continue round-trip', () => {
  const source = `$u0 = 0;
while ($u0 < 5) {
  $u0 = $u0 + 1;
  if ($u0 == 3) {
    continue;
  }
  log($u0);
}`;
  const result = roundTrip(source);
  assert.match(result.source, /while \(\$u0 < 5\)/);
  assert.match(result.source, /continue;/);
});

test('ternary round-trips', () => {
  const result = roundTrip('$u0 = $u1 > 0 ? 10 : 20;');
  assert.match(result.source, /\? 10 : 20/);
});

test('event handler round-trips', () => {
  const source = `on('btn', (gpio, value) => {
  log(gpio, value);
  $p2 = 1;
});`;
  const result = roundTrip(source);
  assert.match(result.source, /on\('btn', \(gpio, value\) =>/);
  assert.match(result.source, /log\(gpio, value\)/);
  assert.doesNotMatch(result.source, /\$e\d/);
});

test('wait defaults to milliseconds', () => {
  const result = roundTrip('wait(1000);');
  assert.equal(result.source, 'wait(1000);\n');
});

test('wait accepts a string unit', () => {
  assert.equal(roundTrip("wait(2, 's');").source, 'wait(2000);\n');
  assert.equal(roundTrip("wait(500, 'ms');").source, 'wait(500);\n');
  assert.equal(roundTrip("wait(5, 'm');").source, 'wait(300000);\n');
  assert.equal(roundTrip("wait(1, 'h');").source, 'wait(3600000);\n');
});

test('wait rejects the old unit suffix syntax', () => {
  const result = compile('wait(1s);');
  assert.equal(result.ok, false);
});

test('wait requires an integer value and a literal unit', () => {
  assert.equal(compile("wait(1.5, 's');").errors[0]?.code, 'E_WAIT');
  assert.equal(compile('wait(1, 2);').errors[0]?.code, 'E_WAIT');
  assert.equal(compile("wait(1, 'd');").errors[0]?.code, 'E_WAIT');
  assert.equal(compile('wait(-1);').ok, false);
  assert.equal(compile("wait(0xffffffff, 's');").errors[0]?.code, 'E_WAIT');
});

test('external function round-trips', () => {
  const result = roundTrip('$u0 = fade(2, 255, 1000);');
  assert.match(result.source, /fade\(2, 255, 1000\)/);
});

test('array literal and indexing round-trip', () => {
  const result = roundTrip('$a0 = [1, 2, 3]; $u0 = $a0[1];');
  assert.match(result.source, /\[1, 2, 3\]/);
  assert.match(result.source, /\$a0\[1\]/);
});

test('data provider assignment round-trips', () => {
  const result = roundTrip('$info.date = 1700000000;');
  assert.match(result.source, /\$info\.date = 1700000000;/);
});

test('comments are ignored', () => {
  const result = roundTrip('// note\n$u0 = 1; /* inline */');
  assert.equal(result.source, '$u0 = 1;\n');
});

test('compile is deterministic', () => {
  const source = '$u0 = 1 + 2 * 3; log($u0);';
  const a = ok(compile(source));
  const b = ok(compile(source));
  assert.deepEqual(Array.from(a), Array.from(b));
});

test('container header and CRC are valid', () => {
  const bytes = ok(compile('$u0 = 1;'));
  const container = readContainer(bytes);
  assert.equal(container.header.magic, 'VBC3');
  assert.equal(container.header.version, 3);
  assert.equal(container.header.headerSize, 24);
  assert.equal(container.header.codeLength, container.code.length);
  assert.ok(container.header.constCount >= 0);

  const corrupted = new Uint8Array(bytes);
  corrupted[corrupted.length - 1] ^= 0xff;
  assert.throws(() => readContainer(corrupted), /CRC/);
});

test('unknown function is a compile error', () => {
  const result = compile('$u0 = nope(1);');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_UNKNOWN_FUNCTION');
});

test('wrong arity is a compile error', () => {
  const result = compile('fade(1, 2);');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_ARITY');
});

test('unknown event is a compile error', () => {
  const result = compile("on('nope', () => { });");
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_UNKNOWN_EVENT');
});

test('old event syntax is rejected', () => {
  for (const source of ["on('btn') { }", "on('btn') { log(1); }"]) {
    const result = compile(source);
    assert.equal(result.ok, false);
    assert.equal(result.errors[0]?.code, 'E_EVENT_SYNTAX');
  }
});

test('event handler without parameters compiles', () => {
  assert.equal(compile("on('btn', () => { });").ok, true);
});

test('multiline whitespace before handler arrow is accepted', () => {
  const result = roundTrip("on('time',\n  (hours, minutes) => { log(hours, minutes); });");
  assert.match(result.source, /on\('time', \(hours, minutes\) =>/);
  assert.match(result.source, /log\(hours, minutes\)/);
});

test('event slots are rejected in favour of named parameters', () => {
  for (const source of ['$e0 = 1;', 'log($e0);', 'on(\'btn\', (gpio) => { log($e0); });']) {
    const result = compile(source);
    assert.equal(result.ok, false);
    assert.equal(result.errors[0]?.code, 'E_EVENT_SLOT');
  }
});

test('event slot assignment error is explicit', () => {
  const result = compile('$e0 = 1;');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_EVENT_SLOT');
  assert.equal(compile('$u0 = 1;').ok, true);
});

test('slot range is checked', () => {
  const result = compile('$u10 = 1;');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_SLOT_RANGE');
});

test('wide port slots round-trip', () => {
  const result = roundTrip('$p17 = 255; $u0 = $p17; $p39 = 1;');
  assert.match(result.source, /\$p17 = 255;/);
  assert.match(result.source, /\$u0 = \$p17;/);
  assert.match(result.source, /\$p39 = 1;/);
});

test('port above 39 is rejected', () => {
  const result = compile('$p40 = 1;');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_SLOT_RANGE');
});

test('duplicate handler is rejected', () => {
  const result = compile("on('btn', () => { }) on('btn', () => { })");
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_DUPLICATE_EVENT');
});

test('return outside handler is rejected', () => {
  const result = compile('return;');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_RETURN_SCOPE');
});

test('break outside loop is rejected', () => {
  const result = compile('break;');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_LOOP_SCOPE');
});

test('syntax error has a position', () => {
  const result = compile('if ($u0 > 1) { $u0 = 1;');
  assert.equal(result.ok, false);
  assert.ok(result.errors[0].code);
  assert.ok(result.errors[0].pos.line >= 1);
});

test('explicit return stays in handler', () => {
  const source = `on('btn', (gpio, value) => {
  if (value == 1) {
    return;
  }
  $p2 = 0;
});`;
  const result = roundTrip(source);
  assert.match(result.source, /return;/);
  assert.match(result.source, /on\('btn', \(gpio, value\) =>/);
});

test('studio examples compile', () => {
  for (const example of BYTECODE_EXAMPLES) {
    const result = compile(example.source);
    assert.ok(result.ok, `${example.name}: ${errorsText(result.errors)}`);
  }
});

test('call by name round-trips', () => {
  const result = roundTrip("call('blink', 1, 2);");
  assert.match(result.source, /call\('blink', 1, 2\);/);
});

test('call by name normalizes uppercase', () => {
  const result = compile("call('Blink');");
  assert.ok(result.ok, errorsText(result.errors));
  assert.ok(result.bytecode);
  const decoded = decompile(result.bytecode, { manifest: DEFAULT_MANIFEST });
  assert.ok(decoded.ok, errorsText(decoded.errors));
  assert.ok(decoded.source !== undefined);
  assert.match(decoded.source, /call\('blink'\);/);
});

test('call requires a string name', () => {
  const result = compile('call(1);');
  assert.equal(result.ok, false);
  assert.equal(result.errors[0].code, 'E_CALL_NAME');
});

test('call rejects invalid script names', () => {
  for (const source of ["call('bad name');", "call('1abc');", "call('abcdefghijklmnopq');"]) {
    const result = compile(source);
    assert.equal(result.ok, false);
    assert.equal(result.errors[0].code, 'E_CALL_NAME');
  }
});

test('container size is checked, not only code', () => {
  const source = Array.from({ length: 80 }, (_, i) => `log('k${i}');`).join('\n');
  const result = compile(source);
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_CODE_SIZE');
  assert.match(result.errors[0]?.message ?? '', /container is .* limit is 512/);
});

test('all shipped examples fit the 512-byte container', () => {
  for (const example of BYTECODE_EXAMPLES) {
    const result = compile(example.source);
    assert.ok(result.ok, `${example.name}: ${result.errors.map((err) => err.message).join('; ')}`);
    assert.ok(result.bytecode, `${example.name}: bytecode is missing`);
    assert.ok(result.bytecode.length <= DEFAULT_MANIFEST.maxCodeBytes, `${example.name}: ${result.bytecode.length} bytes`);
  }
});

test('decompiled handler uses named arrow parameters, not event slots', () => {
  const result = compile("on('btn', (gpio, value) => { log(gpio, value); $p2 = 1; });");
  const decoded = decompile(ok(result), { manifest: DEFAULT_MANIFEST });
  assert.ok(decoded.ok, errorsText(decoded.errors));
  assert.ok(decoded.source !== undefined);
  assert.doesNotMatch(decoded.source, /\$e/);
  assert.match(decoded.source, /on\('btn', \(gpio, value\) =>/);
  assert.match(decoded.source, /log\(gpio, value\)/);
});

test('named handler arguments round-trip', () => {
  const result = roundTrip(
    "on('btn_c', (gpio, value, count) => { log('x', gpio, value, count); });",
  );
  assert.match(result.source, /on\('btn_c', \(gpio, value, count\) =>/);
  assert.match(result.source, /log\('x', gpio, value, count\)/);
});

test('custom time handler round-trips with named arguments', () => {
  const result = roundTrip(
    "on('time', (hours, minutes) => { log('time', hours, minutes); });",
  );
  assert.match(result.source, /on\('time', \(hours, minutes\) =>/);
  assert.match(result.source, /log\('time', hours, minutes\)/);
});

test('time handler enforces its arity', () => {
  const result = compile("on('time', (a, b, c) => { });");
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_EVENT_ARITY');
});

test('handler arguments cannot exceed the event arity', () => {
  const result = compile("on('btn', (a, b, c) => { });");
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_EVENT_ARITY');
});

test('handler arguments are read-only', () => {
  const result = compile("on('btn_c', (gpio) => { gpio = 1; });");
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_READONLY');
});

test('duplicate handler arguments are rejected', () => {
  const result = compile("on('btn_c', (gpio, gpio) => { });");
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_DUPLICATE_PARAM');
});

test('reserved handler argument names are rejected', () => {
  const result = compile("on('btn', (log) => { });");
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_PARAM_NAME');
});

test('subscribe compiles a bound remote handler and hidden subscribe call', () => {
  const result = compile(
    "subscribe(12882553, 'relay', (gpio, value) => { log(gpio, value); });",
  );
  const bytes = ok(result);
  const container = readContainer(bytes);
  assert.equal(container.header.version, 3);
  assert.equal(container.handlers.length, 1);
  const handler = container.handlers[0]!;
  assert.equal(handler.eventId, 30);
  assert.equal(handler.peerId, 12882553);
  assert.equal(container.constants[handler.nameConst]?.value, 'relay');
  assert.match(result.disassembly ?? '', /; event=30 peer=12882553 name=#\d+ 'relay'/);
  assert.match(result.disassembly ?? '', /CALL_EXT 3 2/);
});

test('handler table entry is 11 bytes with little-endian peerId', () => {
  const bytes = ok(compile("subscribe(12882553, 'relay', () => { });"));
  const tail = bytes.subarray(bytes.length - 11);
  assert.equal(tail.length, 11);
  assert.equal(tail[0], 30);
  const peerId =
    (tail[7] | (tail[8] << 8) | (tail[9] << 16) | (tail[10] << 24)) >>> 0;
  assert.equal(peerId, 12882553);
  const local = ok(compile("on('btn', () => { });"));
  const localTail = local.subarray(local.length - 11);
  const localPeer =
    (localTail[7] | (localTail[8] << 8) | (localTail[9] << 16) | (localTail[10] << 24)) >>> 0;
  assert.equal(localPeer, 0);
});

test('container rejects versions other than 3', () => {
  const bytes = ok(compile('$u0 = 1;'));
  for (const version of [1, 2, 4]) {
    const old = new Uint8Array(bytes);
    old[4] = version;
    assert.throws(() => readContainer(old), new RegExp(`unsupported version ${version}`));
  }
});

test('subscribe peer id must be a decimal literal in 1..0xFFFFFFFE', () => {
  for (const peer of ['0', '0x00C49279', '1.5', '4294967295']) {
    const result = compile(`subscribe(${peer}, 'relay', () => { });`);
    assert.equal(result.ok, false, `peer ${peer} should be rejected`);
    assert.equal(result.errors[0]?.code, 'E_SUBSCRIBE_PEER', `peer ${peer} error code`);
  }
  for (const peer of ['1', '4294967294']) {
    assert.equal(
      compile(`subscribe(${peer}, 'relay', () => { });`).ok,
      true,
      `peer ${peer} should compile`,
    );
  }
});

test('subscribe event names are validated', () => {
  for (const name of ['', 'Port_c', '1port', 'port.c', 'port c', 'abcdefghijklmnopq']) {
    const result = compile(`subscribe(1, '${name}', () => { });`);
    assert.equal(result.ok, false, `name "${name}" should be rejected`);
    assert.equal(result.errors[0]?.code, 'E_REMOTE_NAME', `name "${name}" error code`);
  }
  for (const name of ['relay', 'btn-2', '_internal']) {
    assert.equal(
      compile(`subscribe(1, '${name}', () => { });`).ok,
      true,
      `name "${name}" should compile`,
    );
  }
});

test('known local event requires exact event arity without peer', () => {
  assert.equal(
    compile("subscribe(1, 'btn', (gpio, value) => { log(gpio, value); });").ok,
    true,
  );
  assert.equal(
    compile("subscribe(1, 'btn_c', (gpio, value, count) => { log(gpio, value, count); });").ok,
    true,
  );
  const tooFew = compile("subscribe(1, 'btn', (gpio) => { });");
  assert.equal(tooFew.ok, false);
  assert.equal(tooFew.errors[0]?.code, 'E_EVENT_ARITY');
  const peerParam = compile("subscribe(1, 'btn', (peer, gpio, value) => { });");
  assert.equal(peerParam.ok, false);
  assert.equal(peerParam.errors[0]?.code, 'E_EVENT_ARITY');
});

test('unknown remote event accepts 0..MAX_EVENT_PARAMS parameters', () => {
  assert.equal(compile("subscribe(1, 'relay', () => { });").ok, true);
  assert.equal(compile("subscribe(1, 'relay', (a) => { log(a); });").ok, true);
  assert.equal(
    compile("subscribe(1, 'relay', (a, b, c, d) => { log(a, b, c, d); });").ok,
    true,
  );
  const tooMany = compile("subscribe(1, 'relay', (a, b, c, d, e) => { });");
  assert.equal(tooMany.ok, false);
  assert.equal(tooMany.errors[0]?.code, 'E_EVENT_ARITY');
});

test('configured remote event cache enforces exact arity', () => {
  try {
    configureScriptCore({
      manifest: DEFAULT_MANIFEST,
      eventArgNames: EVENT_ARG_NAMES,
      remoteEvents: { relay: ['gpio', 'value'] },
    });
    assert.equal(
      compile("subscribe(1, 'relay', (gpio, value) => { log(gpio, value); });").ok,
      true,
    );
    for (const source of [
      "subscribe(1, 'relay', () => { });",
      "subscribe(1, 'relay', (gpio) => { });",
      "subscribe(1, 'relay', (gpio, value, count) => { });",
    ]) {
      const result = compile(source);
      assert.equal(result.ok, false);
      assert.equal(result.errors[0]?.code, 'E_EVENT_ARITY');
    }
  } finally {
    configureScriptCore({ manifest: DEFAULT_MANIFEST, eventArgNames: EVENT_ARG_NAMES });
  }
});

test('local manifest event schema takes priority over remote cache', () => {
  try {
    configureScriptCore({
      manifest: DEFAULT_MANIFEST,
      eventArgNames: EVENT_ARG_NAMES,
      remoteEvents: { btn: ['a', 'b', 'c'] },
    });
    assert.equal(compile("subscribe(1, 'btn', (gpio, value) => { });").ok, true);
    const extra = compile("subscribe(1, 'btn', (a, b, c) => { });");
    assert.equal(extra.ok, false);
    assert.equal(extra.errors[0]?.code, 'E_EVENT_ARITY');
  } finally {
    configureScriptCore({ manifest: DEFAULT_MANIFEST, eventArgNames: EVENT_ARG_NAMES });
  }
});

test('duplicate subscribe handlers are rejected per peer and event', () => {
  const duplicate = compile(
    "subscribe(1, 'relay', () => { });\nsubscribe(1, 'relay', () => { });",
  );
  assert.equal(duplicate.ok, false);
  assert.equal(duplicate.errors[0]?.code, 'E_DUPLICATE_EVENT');

  assert.equal(
    compile(
      "subscribe(1, 'relay', () => { });\nsubscribe(2, 'relay', () => { });\nsubscribe(1, 'led', () => { });",
    ).ok,
    true,
  );
});

test('subscribe is only allowed at top level', () => {
  for (const source of [
    "if (1) { subscribe(1, 'relay', () => { }); }",
    "while (0) { subscribe(1, 'relay', () => { }); }",
    "on('btn', (gpio, value) => { subscribe(1, 'relay', () => { }); });",
    "subscribe(1, 'relay', () => { subscribe(1, 'led', () => { }); });",
  ]) {
    const result = compile(source);
    assert.equal(result.ok, false, source);
    assert.equal(result.errors[0]?.code, 'E_SUBSCRIBE_SCOPE');
  }
});

test('manual subscribe calls are rejected with a hint', () => {
  for (const source of [
    "subscribe(1, 'relay');",
    "subscribe(1, 'relay', 5);",
    "$u0 = subscribe(1, 'relay');",
  ]) {
    const result = compile(source);
    assert.equal(result.ok, false, source);
    assert.equal(result.errors[0]?.code, 'E_SUBSCRIBE_SYNTAX');
    assert.match(result.errors[0]?.message ?? '', /subscribe\(/);
  }
});

test('old remote on syntax is rejected with a hint', () => {
  for (const source of [
    "on('remote', 'relay', (peer) => { });",
    "on('remote', (peer) => { });",
  ]) {
    const result = compile(source);
    assert.equal(result.ok, false, source);
    assert.equal(result.errors[0]?.code, 'E_EVENT_SYNTAX');
    assert.match(result.errors[0]?.message ?? '', /subscribe\(/);
  }
});

test('local event does not accept a remote name argument', () => {
  const result = compile("on('btn', 'relay', (gpio, value) => { });");
  assert.equal(result.ok, false);
  assert.equal(result.errors[0]?.code, 'E_EVENT_SYNTAX');
});

test('subscribe with a known local schema round-trips with canonical names', () => {
  const result = roundTrip(
    "subscribe(12882553, 'btn_c', (gpio, value, count) => { log(gpio, value, count); });",
  );
  assert.match(
    result.source,
    /subscribe\(12882553, 'btn_c', \(gpio, value, count\) =>/,
  );
  assert.equal((result.source.match(/subscribe\(/g) ?? []).length, 1);
  assert.doesNotMatch(result.source, /\bpeer\b/);
});

test('unknown remote schema round-trips with positional param0, param1', () => {
  const result = roundTrip(
    "subscribe(12882553, 'relay', (gpio, value) => { log(gpio, value); });",
  );
  assert.match(result.source, /subscribe\(12882553, 'relay', \(param0, param1\) =>/);
  assert.doesNotMatch(result.source, /\bpeer\b/);
  assert.equal((result.source.match(/subscribe\(/g) ?? []).length, 1);
});

test('subscribe decompiles with cached events.list argument names', () => {
  const source =
    "subscribe(12882553, 'relay', (gpio, value, count) => { log(gpio, value, count); });";
  const bytecode = ok(compile(source));
  const decoded = decompile(bytecode, {
    manifest: DEFAULT_MANIFEST,
    eventArgNames: { relay: ['gpio', 'value', 'count'] },
  });
  assert.ok(decoded.ok, errorsText(decoded.errors));
  assert.match(
    decoded.source ?? '',
    /subscribe\(12882553, 'relay', \(gpio, value, count\) =>/,
  );
});

test('configured remote events are used as decompiler cache', () => {
  try {
    configureScriptCore({
      manifest: DEFAULT_MANIFEST,
      eventArgNames: EVENT_ARG_NAMES,
      remoteEvents: { relay: ['gpio', 'value'] },
    });
    const source = "subscribe(12882553, 'relay', (gpio, value) => { log(gpio, value); });";
    const decoded = decompile(ok(compile(source)), { manifest: DEFAULT_MANIFEST });
    assert.ok(decoded.ok, errorsText(decoded.errors));
    assert.match(decoded.source ?? '', /subscribe\(12882553, 'relay', \(gpio, value\) =>/);
  } finally {
    configureScriptCore({ manifest: DEFAULT_MANIFEST, eventArgNames: EVENT_ARG_NAMES });
  }
});

test('round-trip preserves statement order around subscribe', () => {
  const source = `$u0 = 1;
on('btn', (gpio, value) => {
  log('btn', gpio, value);
});
subscribe(12882553, 'relay', (pin, value) => {
  log('click', pin, value);
});
$u1 = 2;`;
  const result = roundTrip(source);
  const onIndex = result.source.indexOf("on('btn'");
  const subscribeIndex = result.source.indexOf('subscribe(12882553');
  const tailIndex = result.source.indexOf('$u1 = 2;');
  assert.ok(onIndex >= 0);
  assert.ok(subscribeIndex > onIndex);
  assert.ok(tailIndex > subscribeIndex);
});

test('round-trip preserves handler order when subscribe precedes on', () => {
  const source = `$u0 = 1;
subscribe(12882553, 'relay', (pin, value) => {
  log('click', pin, value);
});
on('btn', (gpio, value) => {
  log('btn', gpio, value);
});
$u1 = 2;`;
  const result = roundTrip(source);
  const subscribeIndex = result.source.indexOf('subscribe(12882553');
  const onIndex = result.source.indexOf("on('btn'");
  assert.ok(subscribeIndex >= 0);
  assert.ok(onIndex > subscribeIndex);
});

test('decompiler suppresses subscribe calls without a handler', () => {
  const bytes = ok(compile("$u0 = 1;\nsubscribe(12882553, 'relay', () => { });"));
  const container = readContainer(bytes);
  const handlerStart = container.handlers[0]!.entry;
  const mainOnly = writeContainer({
    ...container,
    code: container.code.slice(0, handlerStart),
    blocks: container.blocks.filter((block) => block.start < handlerStart),
    handlers: [],
  });
  const decoded = decompile(mainOnly, { manifest: DEFAULT_MANIFEST });
  assert.ok(decoded.ok, errorsText(decoded.errors));
  assert.equal(decoded.source, '$u0 = 1;\n');
});

test('unsubscribe compiles and round-trips', () => {
  const result = roundTrip("unsubscribe(12882553);\nunsubscribe(12882553, 'relay');");
  assert.match(result.source, /unsubscribe\(12882553\);/);
  assert.match(result.source, /unsubscribe\(12882553, 'relay'\);/);
});

test('unsubscribe enforces its arity', () => {
  const unsubscribe = compile('unsubscribe();');
  assert.equal(unsubscribe.ok, false);
  assert.equal(unsubscribe.errors[0]?.code, 'E_ARITY');
  const tooMany = compile("unsubscribe(1, 'relay', 2);");
  assert.equal(tooMany.ok, false);
  assert.equal(tooMany.errors[0]?.code, 'E_ARITY');
});
