// IN1..IN6 events. Relay N follows input N (active low).
// Requires button mode for the inputs (GPIO page → Inputs → Button).
// Change the event names or pin indexes after editing the script.

// Raw state change (switch mode). In button mode this fires before port_c/l/r.
on('port', (pin, value) => {
  log('state', pin, value);
});

// Click: toggle the same relay.
on('port_c', (pin) => {
  $u0 = output(pin);
  output(pin, $u0 ? 0 : 1);
  log('click', pin, output(pin));
});

// Long press: if all relays are off, turn all on; otherwise turn all off.
on('port_l', () => {
  if (output(-1) == 63) {
    output(-1, 0);
  } else {
    output(-1, 1);
  }
  log('long', output(-1));
});

// Repeat while held: just write the input index to the log.
on('port_r', (pin) => {
  log('repeat', pin);
});
