#include "./usb_uart_bridge.h"

#include <Arduino.h>
#include <string.h>

#include "USB.h"
#include "USBCDC.h"

#include "../gpio/gpio.h"
#include "../utils/log.h"

namespace {

const uint32_t kDefaultBaud = 115200;
const size_t kBridgeBufferSize = 256;
const size_t kCdcBufferSize = 4096;
const size_t kUartBufferSize = 4096;
const uint32_t kSerializeConfigBase = 0x8000000UL;

USBCDC* bridgeCdc = nullptr;
uint32_t currentBaud = kDefaultBaud;
uint32_t currentSerialConfig = SERIAL_8N1;

portMUX_TYPE pendingMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool pendingLineCoding = false;
volatile uint32_t pendingBaud = kDefaultBaud;
volatile uint8_t pendingDataBits = 8;
volatile uint8_t pendingParity = 0;
volatile uint8_t pendingStopBits = 0;

void writeControls(bool dtr, bool rts) {
  // esptool ClassicReset: DTR drives BOOT/IO0 (inverted), RTS drives EN (inverted).
  digitalWrite(kUsbUartBridgeBootPin, dtr ? LOW : HIGH);
  digitalWrite(kUsbUartBridgeEnPin, rts ? LOW : HIGH);
}

void setControlsIdle() {
  digitalWrite(kUsbUartBridgeBootPin, HIGH);
  digitalWrite(kUsbUartBridgeEnPin, HIGH);
}

uint32_t serialConfigFromLineCoding(uint8_t dataBits, uint8_t parity, uint8_t stopBits) {
  const uint8_t dataCode = (dataBits >= 5 && dataBits <= 8) ? (uint8_t)(dataBits - 5) : 3;
  const uint8_t parityCode = parity == 1 ? 3 : (parity == 2 ? 2 : 0);
  const uint8_t stopCode = stopBits == 2 ? 3 : (stopBits == 1 ? 2 : 1);
  return kSerializeConfigBase | ((uint32_t)stopCode << 4) | ((uint32_t)dataCode << 2) | parityCode;
}

void onCdcEvent(void*, esp_event_base_t, int32_t eventId, void* eventData) {
  const arduino_usb_cdc_event_data_t* data =
      (const arduino_usb_cdc_event_data_t*)eventData;
  if (eventId == ARDUINO_USB_CDC_LINE_STATE_EVENT && data) {
    writeControls(data->line_state.dtr, data->line_state.rts);
  } else if (eventId == ARDUINO_USB_CDC_LINE_CODING_EVENT && data) {
    portENTER_CRITICAL(&pendingMux);
    pendingBaud = data->line_coding.bit_rate;
    pendingDataBits = data->line_coding.data_bits;
    pendingParity = data->line_coding.parity;
    pendingStopBits = data->line_coding.stop_bits;
    pendingLineCoding = true;
    portEXIT_CRITICAL(&pendingMux);
  } else if (eventId == ARDUINO_USB_CDC_DISCONNECTED_EVENT) {
    setControlsIdle();
  }
}

void onUsbEvent(void*, esp_event_base_t, int32_t eventId, void*) {
  if (eventId == ARDUINO_USB_STOPPED_EVENT) setControlsIdle();
}

void applyPendingLineCoding() {
  uint32_t baud = 0;
  uint8_t dataBits = 8;
  uint8_t parity = 0;
  uint8_t stopBits = 0;
  bool hasPending = false;

  portENTER_CRITICAL(&pendingMux);
  if (pendingLineCoding) {
    hasPending = true;
    baud = pendingBaud;
    dataBits = pendingDataBits;
    parity = pendingParity;
    stopBits = pendingStopBits;
    pendingLineCoding = false;
  }
  portEXIT_CRITICAL(&pendingMux);

  if (!hasPending || baud == 0 || baud > 5000000UL) return;

  const uint32_t config = serialConfigFromLineCoding(dataBits, parity, stopBits);
  if (config != currentSerialConfig) {
    Serial1.end();
    Serial1.begin(baud, config, kUsbUartBridgeRxPin, kUsbUartBridgeTxPin);
    currentSerialConfig = config;
  } else if (baud != currentBaud) {
    Serial1.updateBaudRate(baud);
  }
  currentBaud = baud;
  VUESP_LOG(2, "[usb] uart_bridge baud=%u\n", (unsigned)baud);
}

void pumpCdcToUart(uint8_t* buffer) {
  for (uint8_t i = 0; i < 16; i++) {
    const int cdcAvailable = bridgeCdc->available();
    if (cdcAvailable <= 0) return;

    const int uartSpace = Serial1.availableForWrite();
    if (uartSpace <= 0) return;

    size_t chunk = (size_t)cdcAvailable;
    if (chunk > kBridgeBufferSize) chunk = kBridgeBufferSize;
    if ((int)chunk > uartSpace) chunk = (size_t)uartSpace;
    if (!chunk) return;

    const size_t got = bridgeCdc->read(buffer, chunk);
    if (!got) return;
    const size_t written = Serial1.write(buffer, got);
    if (written < got) return;
  }
}

void pumpUartToCdc(uint8_t* buffer) {
  for (uint8_t i = 0; i < 8; i++) {
    const int uartAvailable = Serial1.available();
    if (uartAvailable <= 0) return;

    const int cdcSpace = bridgeCdc->availableForWrite();
    if (cdcSpace <= 0) return;

    size_t chunk = (size_t)uartAvailable;
    if (chunk > kBridgeBufferSize) chunk = kBridgeBufferSize;
    if ((int)chunk > cdcSpace) chunk = (size_t)cdcSpace;
    if (!chunk) return;

    const size_t got = Serial1.read(buffer, chunk);
    if (!got) return;
    const size_t sent = bridgeCdc->write(buffer, got);
    if (sent < got) return;
  }
}

}  // namespace

bool usbUartBridgeBegin(USBCDC* cdc) {
  if (!cdc) return false;
  bridgeCdc = cdc;

  gpioReservePin(kUsbUartBridgeTxPin);
  gpioReservePin(kUsbUartBridgeRxPin);
  gpioReservePin(kUsbUartBridgeEnPin);
  gpioReservePin(kUsbUartBridgeBootPin);

  pinMode(kUsbUartBridgeEnPin, OUTPUT);
  pinMode(kUsbUartBridgeBootPin, OUTPUT);
  setControlsIdle();

  Serial1.setRxBufferSize(kUartBufferSize);
  Serial1.setTxBufferSize(kUartBufferSize);
  Serial1.begin(kDefaultBaud, SERIAL_8N1, kUsbUartBridgeRxPin, kUsbUartBridgeTxPin);
  currentBaud = kDefaultBaud;
  currentSerialConfig = SERIAL_8N1;

  cdc->setRxBufferSize(kCdcBufferSize);
  cdc->enableReboot(false);
  cdc->onEvent(ARDUINO_USB_CDC_LINE_STATE_EVENT, onCdcEvent);
  cdc->onEvent(ARDUINO_USB_CDC_LINE_CODING_EVENT, onCdcEvent);
  cdc->onEvent(ARDUINO_USB_CDC_DISCONNECTED_EVENT, onCdcEvent);
  USB.onEvent(ARDUINO_USB_STOPPED_EVENT, onUsbEvent);

  VUESP_LOG(2, "[usb] uart_bridge tx=%u rx=%u en=%u boot=%u\n",
            (unsigned)kUsbUartBridgeTxPin, (unsigned)kUsbUartBridgeRxPin,
            (unsigned)kUsbUartBridgeEnPin, (unsigned)kUsbUartBridgeBootPin);
  return true;
}

void usbUartBridgeLoop() {
  if (!bridgeCdc) return;
  applyPendingLineCoding();

  uint8_t buffer[kBridgeBufferSize];
  pumpCdcToUart(buffer);
  pumpUartToCdc(buffer);
}
