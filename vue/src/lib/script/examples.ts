export interface BytecodeExample {
  readonly name: string;
  readonly source: string;
}

// Ready-to-compile sources for the bytecode studio. Names use the same
// lowercase format as the device script pack.
export const BYTECODE_EXAMPLES: readonly BytecodeExample[] = [
  {
    name: 'boot',
    source: `// DAC on GPIO25.
log('boot', $info.firmware);
$p25 = 128;
wait(500ms);
$p25 = 0;
log('boot done');
`,
  },
  {
    name: 'blink',
    source: `// DAC on GPIO25.
$u0 = 0;
while ($u0 < 5) {
  $p25 = 255;
  wait(500ms);
  $p25 = 0;
  wait(500ms);
  $u0 = $u0 + 1;
}
`,
  },
  {
    name: 'button',
    source: `// A6: raw PCF inputs 0..5, 0 = active.
// Button clicks/long press/repeat require "Button" mode in GPIO → Inputs.
on('port', (pin, value) => {
  log('switch', pin, value);
});
on('port_c', (pin, value, count) => {
  log('button', pin, value, count);
});
`,
  },
  {
    name: 'time',
    source: `on('time', (hours, minutes) => {
  log('time', hours, minutes);
});
`,
  },
  {
    name: 'counter',
    source: `$u0 = 1;
while ($u0 <= 5) {
  log('counter', $u0);
  $u0 = $u0 + 1;
  wait(1s);
}
log('done');
`,
  },
  {
    name: 'expressions',
    source: `$u0 = 7;
$u1 = 3;
log('sum', $u0 + $u1, 'mul', $u0 * $u1, 'mod', $u0 % $u1);
$s0 = 'Vuesp';
log('text', $s0, 'len', len($s0));
`,
  },
  {
    name: 'array',
    source: `$a0 = [1, 2, 3];
log('len', len($a0), 'first', get($a0, 0));
set($a0, 0, 10);
log('new', get($a0, 0));
`,
  },
  {
    name: 'info',
    source: `log('info', $info.firmware, $info.date);
$info.date = 1700000000;
log('date', $info.date);
`,
  },
  {
    name: 'chain',
    source: `call('info');
call('blink');
`,
  },
  {
    name: 'button_toggle',
    source: `// Вход 1 (pin 0) включает/выключает реле 1.
on('port_c', (pin) => {
  if (pin == 0) {
    output(0, output(0) ? 0 : 1);
    log('relay', pin, output(0));
  }
});
`,
  },
  {
    name: 'button_long',
    source: `// Клик — переключение реле 1, долгое нажатие — выключить все.
$u0 = 0;

on('port_c', (pin, value, count) => {
  $u0 = $u0 + 1;
  output(0, output(0) ? 0 : 1);
  log('click', pin, count, $u0);
});

on('port_l', (pin, value) => {
  output(-1, 1);
  log('long', pin, value);
});
`,
  },
  {
    name: 'thermo_fan',
    source: `// LM35 на ADC GPIO34: 10 мВ/°C, 3.3 В, 12 бит.
// Реле 1 с гистерезисом 27..30 °C (active low).
$u0 = 0;
$f0 = 0.0;

while (1) {
  $u0 = $p34;
  $f0 = $u0 * 3300.0 / 4095.0;
  if ($f0 > 30.0) { output(0, 0); }
  if ($f0 < 27.0) { output(0, 1); }
  log('temp', $f0, $u0, output(0));
  wait(2s);
}
`,
  },
  {
    name: 'adc_alarm',
    source: `// ADC GPIO34: включаем реле 1 при высоком уровне.
$u0 = 0;

while (1) {
  $u0 = $p34;
  if ($u0 > 2700) {
    output(0, 0);
  } else if ($u0 < 1800) {
    output(0, 1);
  }
  log('adc', $u0, output(0));
  wait(500ms);
}
`,
  },
  {
    name: 'dac_dimmer',
    source: `// DAC на GPIO25: клик +64, долгое нажатие — 128.
$u0 = 64;
$p25 = $u0;

on('port_c', (pin) => {
  $u0 = $u0 + 64;
  if ($u0 > 255) { $u0 = 0; }
  $p25 = $u0;
  log('brightness', pin, $u0);
});

on('port_l', (pin) => {
  $u0 = 128;
  $p25 = $u0;
  log('reset', pin, $u0);
});
`,
  },
  {
    name: 'heartbeat',
    source: `// DAC GPIO25: «пульс» раз в секунду.
$u0 = 0;

while (1) {
  $u0 = $u0 + 1;
  $p25 = $p25 > 0 ? 0 : 255;
  log('beat', $u0);
  wait(1s);
}
`,
  },
];
