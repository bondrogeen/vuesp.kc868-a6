#ifndef MODBUS_INTERNAL_H
#define MODBUS_INTERNAL_H

// Private declarations shared between the Modbus translation units.
// Not part of the public modbus.h interface.

#include <stddef.h>
#include <stdint.h>

#include "./modbus.h"

#define MODBUS_FRAME_GAP_MS 5
#define MODBUS_MAX_FRAME 256
#define MODBUS_REG_COUNT (MODBUS_BANK_START + MODBUS_BANK_COUNT)

#define MODBUS_EX_ILLEGAL_FUNCTION 1
#define MODBUS_EX_ILLEGAL_ADDRESS 2
#define MODBUS_EX_ILLEGAL_VALUE 3

// UART transport (modbus_transport.cpp).
bool modbusUartStarted();
void modbusTransportStart();
void modbusTransportStop();
void modbusTransportSyncPins();

// Slave frame handling (modbus_slave.cpp).
void modbusSlaveReset();
void modbusSlaveLoop(uint32_t now);

// Register map, board hooks and system registers (modbus_map.cpp).
uint16_t modbusCoilCount();
uint16_t modbusDiscreteCount();
int modbusReadCoil(uint16_t index);
int modbusReadDiscrete(uint16_t index);
bool modbusWriteCoil(uint16_t index, bool on);
bool modbusReadHolding(uint16_t index, uint16_t& value);
bool modbusWriteHolding(uint16_t index, uint16_t value);
bool modbusHoldingWritable(uint16_t index);

// Script events and bank notifications (modbus_events.cpp).
void modbusEmitBankRead(uint16_t start, uint16_t count, uint8_t fc);
void modbusEmitBankWrite(uint16_t start, uint16_t count, uint8_t fc);

#endif
