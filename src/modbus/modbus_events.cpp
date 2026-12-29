#include "./modbus_internal.h"

#include <string.h>

#include "../webserver/webserver.h"
#include "./modbus_bank.h"

#if VUESP_SCRIPT
#include "../runner/bytecode/BytecodeService.h"
#endif

void modbusEmitRead(uint16_t address, uint16_t count, uint8_t fc) {
#if VUESP_SCRIPT
  bytecodeService.vm().emitEvent("modbus_read", 3, (int)address, (int)count, (int)fc);
#else
  (void)address;
  (void)count;
  (void)fc;
#endif
}

void modbusEmitWrite(uint16_t address, uint16_t count, uint8_t fc) {
#if VUESP_SCRIPT
  bytecodeService.vm().emitEvent("modbus_write", 3, (int)address, (int)count, (int)fc);
#else
  (void)address;
  (void)count;
  (void)fc;
#endif
}

void modbusEmitError(uint16_t address, uint8_t error) {
#if VUESP_SCRIPT
  bytecodeService.vm().emitEvent("modbus_error", 2, (int)address, (int)error);
#else
  (void)address;
  (void)error;
#endif
}

void modbusBankNotify(uint16_t start, uint16_t count, uint8_t quality) {
  if (wsClientCount() == 0 || count == 0) return;

  ModbusBank frame;
  memset(&frame, 0, sizeof(frame));
  frame.key = KEY_MODBUSBANK;
  frame.command = CMD_NONE;
  frame.quality = quality;

  uint16_t remaining = count;
  uint16_t offset = 0;
  uint16_t cells[16] = {0};
  while (remaining > 0) {
    const uint16_t chunk = remaining > 16 ? 16 : remaining;
    if (!mbBankRead(start + offset, chunk, cells)) return;
    frame.start = start + offset;
    frame.count = (uint8_t)chunk;
    memcpy(frame.cells, cells, chunk * sizeof(uint16_t));
    wsSendAll((uint8_t*)&frame, sizeof(frame));
    offset += chunk;
    remaining -= chunk;
  }
}

void modbusEmitBankRead(uint16_t start, uint16_t count, uint8_t fc) {
  const uint32_t bankStart = MODBUS_BANK_START;
  const uint32_t bankEnd = bankStart + MODBUS_BANK_COUNT;
  const uint32_t lo = start > bankStart ? start : bankStart;
  const uint32_t hi = (uint32_t)start + count < bankEnd ? (uint32_t)start + count : bankEnd;
  if (hi > lo) modbusEmitRead((uint16_t)lo, (uint16_t)(hi - lo), fc);
}

void modbusEmitBankWrite(uint16_t start, uint16_t count, uint8_t fc) {
  const uint32_t bankStart = MODBUS_BANK_START;
  const uint32_t bankEnd = bankStart + MODBUS_BANK_COUNT;
  const uint32_t lo = start > bankStart ? start : bankStart;
  const uint32_t hi = (uint32_t)start + count < bankEnd ? (uint32_t)start + count : bankEnd;
  if (hi > lo) modbusEmitWrite((uint16_t)lo, (uint16_t)(hi - lo), fc);
}
