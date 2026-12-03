// A6 as a slave: publish data (including U64 parts and a string) and accept commands.
mbWritable(160, 4);

$u0 = 0;

on('time', (hours, minutes) => {
  $u0 = $u0 + 1;
  mbWrite(140, DEF_MB_U16, $u0);
  mbWrite(141, DEF_MB_S16, 0 - $u0);
  mbWrite(142, DEF_MB_U32, $u0 * 1000);
  mbWrite(144, DEF_MB_F32, $u0);
  mbWrite(146, DEF_MB_U32, $u0);
  mbWrite(148, DEF_MB_U32, $u0 * 2);
  mbWrite(170, DEF_MB_STR, 'hi', 2);
  mbWrite(150, DEF_MB_U16, (input(1) ? 1 : 0) + (input(2) ? 2 : 0));
  mbWrite(151, DEF_MB_U16, (output(0) ? 0 : 1) + (output(1) ? 0 : 2));
  udp(8922765, 'hi');
});

on('modbus_write', (address, count, fc) => {
  if (address == 160) {
    output(0, mbRead(160, DEF_MB_U16) ? 0 : 1);
  }
  if (address == 161) {
    output(1, mbRead(161, DEF_MB_U16) ? 0 : 1);
  }
});

on('modbus_read', (address, count, fc) => {
  $u1 = mbRead(165, DEF_MB_U16) + 1;
  mbWrite(165, DEF_MB_U16, $u1);
});
