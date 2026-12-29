#include "./modbus_internal.h"

#include <string.h>

#include "./modbus_codec.h"

// Modbus RTU slave: frame reception, request validation and response frames.
static uint8_t rxFrame[MODBUS_MAX_FRAME];
static uint16_t rxLen = 0;
static uint32_t lastByte = 0;

void modbusSlaveReset() { rxLen = 0; }

static void sendFrame(uint8_t address, const uint8_t* data, size_t len) {
  if (address == 0) return;
  modbusTransmit(data, len);
}

static void sendException(uint8_t address, uint8_t function, uint8_t code) {
  modbus.errors++;
  modbus.lastError = (code == MODBUS_EX_ILLEGAL_FUNCTION)
                         ? MODBUS_ERR_FUNCTION
                         : (code == MODBUS_EX_ILLEGAL_ADDRESS ? MODBUS_ERR_RANGE : MODBUS_ERR_FRAME);

  if (address == 0) return;

  uint8_t out[5] = {address, (uint8_t)(function | 0x80), code, 0, 0};
  modbusAppendCrc(out, 3);
  sendFrame(address, out, sizeof(out));
}

static void processReadBits(uint8_t address, uint8_t function, const uint8_t* frame, size_t len, bool coils) {
  if (len != 8) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t start = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t count = (uint16_t)((frame[4] << 8) | frame[5]);
  const uint16_t total = coils ? modbusCoilCount() : modbusDiscreteCount();

  if (count < 1 || count > 2000) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if ((uint32_t)start + count > total) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  const uint8_t bytes = (uint8_t)((count + 7) / 8);
  uint8_t out[MODBUS_MAX_FRAME];
  out[0] = address;
  out[1] = function;
  out[2] = bytes;
  memset(out + 3, 0, bytes);

  for (uint16_t i = 0; i < count; i++) {
    const int value = coils ? modbusReadCoil((uint16_t)(start + i))
                            : modbusReadDiscrete((uint16_t)(start + i));
    if (value < 0) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
    if (value) out[3 + (i / 8)] |= (uint8_t)(1u << (i % 8));
  }

  modbusAppendCrc(out, (size_t)3 + bytes);
  sendFrame(address, out, (size_t)3 + bytes + 2);
}

static void processReadRegisters(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len != 8) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t start = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t count = (uint16_t)((frame[4] << 8) | frame[5]);

  if (count < 1 || count > 125) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if ((uint32_t)start + count > MODBUS_REG_COUNT) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  uint8_t out[MODBUS_MAX_FRAME];
  out[0] = address;
  out[1] = function;
  out[2] = (uint8_t)(count * 2);

  for (uint16_t i = 0; i < count; i++) {
    uint16_t value = 0;
    if (!modbusReadHolding((uint16_t)(start + i), value)) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
    out[3 + i * 2] = (uint8_t)(value >> 8);
    out[4 + i * 2] = (uint8_t)(value & 0xFF);
  }

  modbusAppendCrc(out, (size_t)3 + count * 2);
  sendFrame(address, out, (size_t)3 + count * 2 + 2);
  modbusEmitBankRead(start, count, function);
}

static void processWriteSingleCoil(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len != 8) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t index = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t value = (uint16_t)((frame[4] << 8) | frame[5]);

  if (value != 0xFF00 && value != 0x0000) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if (!modbusWriteCoil(index, value == 0xFF00)) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  sendFrame(address, frame, len);
}

static void processWriteMultipleCoils(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len < 9) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t start = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t count = (uint16_t)((frame[4] << 8) | frame[5]);
  const uint8_t bytes = frame[6];

  if (count < 1 || count > modbusCoilCount()) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if (bytes != (uint8_t)((count + 7) / 8) || len != (size_t)9 + bytes) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if ((uint32_t)start + count > modbusCoilCount()) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  for (uint16_t i = 0; i < count; i++) {
    const bool on = (frame[7 + (i / 8)] & (uint8_t)(1u << (i % 8))) != 0;
    if (!modbusWriteCoil((uint16_t)(start + i), on)) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
  }

  uint8_t out[8] = {address, function, frame[2], frame[3], frame[4], frame[5], 0, 0};
  modbusAppendCrc(out, 6);
  sendFrame(address, out, sizeof(out));
}

static void processWriteSingleRegister(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len != 8) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t index = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t value = (uint16_t)((frame[4] << 8) | frame[5]);

  if (index >= MODBUS_REG_COUNT) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }
  if (!modbusWriteHolding(index, value)) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  sendFrame(address, frame, len);
  if (index >= MODBUS_BANK_START) {
    modbusEmitBankWrite(index, 1, function);
    modbusBankNotify(index, 1, MODBUS_Q_OK);
  }
}

static void processWriteMultipleRegisters(uint8_t address, uint8_t function, const uint8_t* frame, size_t len) {
  if (len < 11) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }

  const uint16_t start = (uint16_t)((frame[2] << 8) | frame[3]);
  const uint16_t count = (uint16_t)((frame[4] << 8) | frame[5]);
  const uint8_t bytes = frame[6];

  if (count < 1 || count > 123) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if (bytes != (uint8_t)(count * 2) || len != (size_t)9 + bytes) {
    sendException(address, function, MODBUS_EX_ILLEGAL_VALUE);
    return;
  }
  if ((uint32_t)start + count > MODBUS_REG_COUNT) {
    sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
    return;
  }

  for (uint16_t i = 0; i < count; i++) {
    const uint16_t current = (uint16_t)(start + i);
    if (!modbusHoldingWritable(current)) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
  }

  for (uint16_t i = 0; i < count; i++) {
    const uint16_t value = (uint16_t)((frame[7 + i * 2] << 8) | frame[8 + i * 2]);
    if (!modbusWriteHolding((uint16_t)(start + i), value)) {
      sendException(address, function, MODBUS_EX_ILLEGAL_ADDRESS);
      return;
    }
  }

  uint8_t out[8] = {address, function, frame[2], frame[3], frame[4], frame[5], 0, 0};
  modbusAppendCrc(out, 6);
  sendFrame(address, out, sizeof(out));
  modbusEmitBankWrite(start, count, function);
  if (start + count > MODBUS_BANK_START) {
    const uint16_t lo = start > MODBUS_BANK_START ? start : MODBUS_BANK_START;
    const uint16_t hi = (uint16_t)(start + count);
    if (hi > lo) modbusBankNotify(lo, (uint16_t)(hi - lo), MODBUS_Q_OK);
  }
}

static void processFrame(const uint8_t* frame, size_t len) {
  if (len < 4 || len > MODBUS_MAX_FRAME) {
    modbus.errors++;
    modbus.lastError = MODBUS_ERR_FRAME;
    return;
  }

  if (!mbFrameCrcOk(frame, len)) {
    modbus.errors++;
    modbus.lastError = MODBUS_ERR_CRC;
    return;
  }

  const uint8_t address = frame[0];
  if (address != modbus.address && address != 0) return;

  const uint8_t function = frame[1];
  modbus.requests++;
  modbus.lastAddress = address;
  modbus.lastFunction = function;
  modbus.lastError = MODBUS_ERR_NONE;

  if (address == 0 && function >= 0x01 && function <= 0x04) return;

  switch (function) {
    case 0x01:
      processReadBits(address, function, frame, len, true);
      return;
    case 0x02:
      processReadBits(address, function, frame, len, false);
      return;
    case 0x03:
    case 0x04:
      processReadRegisters(address, function, frame, len);
      return;
    case 0x05:
      processWriteSingleCoil(address, function, frame, len);
      return;
    case 0x06:
      processWriteSingleRegister(address, function, frame, len);
      return;
    case 0x10:
      processWriteMultipleRegisters(address, function, frame, len);
      return;
    case 0x0F:
      processWriteMultipleCoils(address, function, frame, len);
      return;
    default:
      sendException(address, function, MODBUS_EX_ILLEGAL_FUNCTION);
      return;
  }
}

void modbusSlaveLoop(uint32_t now) {
  while (modbusUartAvailable() > 0) {
    const int value = modbusUartRead();
    if (value < 0) break;

    if (rxLen < MODBUS_MAX_FRAME) {
      rxFrame[rxLen++] = (uint8_t)value;
    } else {
      rxLen = 0;
      modbus.errors++;
      modbus.lastError = MODBUS_ERR_FRAME;
    }
    lastByte = now;
  }

  if (rxLen > 0 && (uint32_t)(now - lastByte) >= MODBUS_FRAME_GAP_MS) {
    processFrame(rxFrame, rxLen);
    rxLen = 0;
  }
}
