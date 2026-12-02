// Modbus slave bank demo.
// 100..115 are read-only for Modbus; 116..131 can be written by a master.
slaveWritable(116, 16);

$u0 = 0;

// Update register 100 once per second and log it.
on('time', () => {
  $u0 = $u0 + 1;
  slaveWrite(100, DEF_MB_U16, $u0);
  log('modbus bank', 100, $u0);
});

// Fired after a master reads the bank.
on('modbus_slave_read', (address, count, fc) => {
  log('modbus read', address, count, fc);
});

// Fired after a master writes a writable bank register.
on('modbus_slave_write', (address, count, fc) => {
  log('modbus write', address, count, fc);
});
