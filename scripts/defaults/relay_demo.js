// Demo sequence: blink relay 1, switch relays 2/3, then all on/off.
// Change pin indexes 0..5 to match your wiring.

// Blink relay 1 three times.
$u0 = 0;
while ($u0 < 3) {
  output(0, 0);
  wait(300ms);
  output(0, 1);
  wait(300ms);
  $u0 = $u0 + 1;
}

// Turn relay 2 on, relay 3 off.
output(1, 0);
wait(400ms);
output(2, 1);
wait(400ms);

// All on, then all off.
output(-1, 0);
wait(700ms);
output(-1, 1);
log('relay_demo done');
