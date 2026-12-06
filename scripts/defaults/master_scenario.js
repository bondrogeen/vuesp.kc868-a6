// Master scenario: mirror the slave bank into the local bank and control the
// slave relays from the local inputs.
// Local bank layout (written by the poller): 110 U16 counter, 111 S16, 112 U32,
// 114 F32, 116 inputs, 117 relay states, 120/121 writable commands.
on('time', (hours, minutes) => {
  mbWrite(200, DEF_MB_U16, mbRead(110, DEF_MB_U16));
  mbWrite(201, DEF_MB_S16, mbRead(111, DEF_MB_S16));
  mbWrite(202, DEF_MB_U32, mbRead(112, DEF_MB_U32));
  mbWrite(204, DEF_MB_F32, mbRead(114, DEF_MB_F32));
  mbWrite(206, DEF_MB_U16, mbRead(116, DEF_MB_U16));
  mbWrite(207, DEF_MB_U16, mbRead(117, DEF_MB_U16));

  $u0 = mbRead(117, DEF_MB_U16) & 1;
  output(0, $u0 ? 0 : 1);
  log('master', mbRead(110, DEF_MB_U16), mbRead(116, DEF_MB_U16), mbRead(117, DEF_MB_U16));
});

on('port', (pin, value) => {
  if (pin == 0 && value == 0) {
    $u0 = mbRead(117, DEF_MB_U16) & 1;
    mbWrite(120, DEF_MB_U16, $u0 ? 0 : 1);
    log('cmd1', $u0 ? 0 : 1);
  }
});
