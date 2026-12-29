#include "./usb.h"

#include <Arduino.h>
#include <string.h>

#include "./usb_msc_littlefs.h"
#include "./usb_uart_bridge.h"
#include "../config/ConfigStore.h"
#include "../system/RestartService.h"
#include "../utils/log.h"
#if VUESP_SCRIPT
// Include the protocol enum before USBHIDKeyboard.h: the Arduino keyboard
// header defines KEY_END as a macro, which collides with the protocol enum.
#include "../runner/bytecode/BytecodeService.h"
#endif

#include "USB.h"
#include "USBCDC.h"
#include "USBHID.h"
#include "USBHIDKeyboard.h"
#include "USBHIDMouse.h"
#include "USBMSC.h"
#include "USBVendor.h"

namespace {

const char* const kModeNames[USB_MODE_COUNT] = {
    "off",
    "cdc",
    "hid_keyboard",
    "hid_mouse",
    "hid_keyboard_mouse",
    "msc",
    "vendor",
    "composite",
    "msc_littlefs",
    "uart_bridge",
};

const char* const kModeProductNames[USB_MODE_COUNT] = {
    "vuesp USB",
    "vuesp USB CDC",
    "vuesp USB HID Keyboard",
    "vuesp USB HID Mouse",
    "vuesp USB HID Keyboard + Mouse",
    "vuesp USB MSC RAMDisk",
    "vuesp USB Vendor",
    "vuesp USB Composite",
    "vuesp USB MSC LittleFS",
    "vuesp USB-UART Bridge",
};

uint8_t usbMode = USB_MODE_OFF;
bool usbStarted = false;

USBCDC* usbCdc = nullptr;
USBHID* usbHid = nullptr;
USBHIDKeyboard* usbKeyboard = nullptr;
USBHIDMouse* usbMouse = nullptr;
USBMSC* usbMsc = nullptr;
USBVendor* usbVendor = nullptr;

uint32_t lastMediaPresent = 0;

const uint32_t kUsbRestartDelayMs = 600;
const uint32_t kUsbRestartGraceMs = 3000;
const uint32_t kMediaPresentIntervalMs = 500;
const uint32_t kHidCharDelayMs = 10;

// ---------------------------------------------------------------------------
// MSC RAM disk: 32 KiB FAT12 with a single README.TXT file.
// ---------------------------------------------------------------------------

#define FAT_U8(v) ((v) & 0xFF)
#define FAT_U16(v) FAT_U8(v), FAT_U8((v) >> 8)
#define FAT_U32(v) FAT_U8(v), FAT_U8((v) >> 8), FAT_U8((v) >> 16), FAT_U8((v) >> 24)
#define FAT_MS2B(s, ms) FAT_U8(((((s) & 0x1) * 1000) + (ms)) / 10)
#define FAT_HMS2B(h, m, s) FAT_U8(((s) >> 1) | (((m) & 0x7) << 5)), FAT_U8((((m) >> 3) & 0x7) | ((h) << 3))
#define FAT_YMD2B(y, m, d) FAT_U8(((d) & 0x1F) | (((m) & 0x7) << 5)), FAT_U8((((m) >> 3) & 0x1) | ((((y) - 1980) & 0x7F) << 1))
#define FAT_TBL2B(l, h) FAT_U8(l), FAT_U8(((l >> 8) & 0xF) | ((h << 4) & 0xF0)), FAT_U8(h >> 4)

#define README_CONTENTS \
  "vuesp USB OTG MSC RAM disk.\r\n\r\n" \
  "This volume is stored in ESP32-S3 RAM.\r\n" \
  "Changes are lost after power cycle or replug.\r\n"

static_assert(sizeof(README_CONTENTS) <= 512, "README does not fit into one cluster");

const uint32_t kDiskSectorCount = 64;  // 64 * 512 = 32 KiB
const uint16_t kDiskSectorSize = 512;
const uint16_t kDiskSectorsPerTable = 1;

uint8_t mscDisk[kDiskSectorCount][kDiskSectorSize] = {
  // Block 0: Boot Sector (FAT12)
  {
    0xEB, 0x3C, 0x90,  // jump instruction
    'M', 'S', 'D', 'O', 'S', '5', '.', '0',  // OEM name
    FAT_U16(kDiskSectorSize),          // bytes per sector
    FAT_U8(1),                        // sectors per cluster
    FAT_U16(1),                       // reserved sectors count
    FAT_U8(1),                        // file allocation tables number
    FAT_U16(16),                      // max root dir entries
    FAT_U16(kDiskSectorCount),        // total sectors 16-bit
    0xF8,                             // media descriptor
    FAT_U16(kDiskSectorsPerTable),    // sectors per allocation table
    FAT_U16(1),                       // sectors per track
    FAT_U16(1),                       // number of heads
    FAT_U32(0),                       // hidden sectors count
    FAT_U32(0),                       // total sectors 32-bit
    0x00,                             // physical drive number
    0x00,                             // reserved
    0x29,                             // extended boot signature
    FAT_U32(0x1234),                  // serial number
    'V', 'U', 'E', 'S', 'P', ' ', 'M', 'S', 'C', ' ', ' ',  // volume label (11 chars)
    'F', 'A', 'T', '1', '2', ' ', ' ', ' ',                  // file system type (8 chars)

    // Zero padding up to boot signature (448 bytes)
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

    // boot signature
    0x55, 0xAA
  },

  // Block 1: FAT12 table
  {
    FAT_TBL2B(0xFF8, 0xFFF), FAT_TBL2B(0xFFF, 0x000)
  },

  // Block 2: Root directory
  {
    // volume label entry
    'V', 'U', 'E', 'S', 'P', ' ', 'M', 'S', 'C', ' ', ' ',
    0x08,  // FILE_ATTR_VOLUME_LABEL
    0x00,
    FAT_MS2B(0, 0),
    FAT_HMS2B(0, 0, 0),
    FAT_YMD2B(0, 0, 0),
    FAT_YMD2B(0, 0, 0),
    FAT_U16(0),
    FAT_HMS2B(13, 42, 30),
    FAT_YMD2B(2018, 11, 5),
    FAT_U16(0),
    FAT_U32(0),

    // README.TXT entry
    'R', 'E', 'A', 'D', 'M', 'E', ' ', ' ',
    'T', 'X', 'T',
    0x20,  // FILE_ATTR_ARCHIVE
    0x00,
    FAT_MS2B(1, 980),
    FAT_HMS2B(13, 42, 36),
    FAT_YMD2B(2018, 11, 5),
    FAT_YMD2B(2020, 11, 5),
    FAT_U16(0),
    FAT_HMS2B(13, 44, 16),
    FAT_YMD2B(2019, 11, 5),
    FAT_U16(2),  // start cluster
    FAT_U32(sizeof(README_CONTENTS) - 1)
  },

  // Block 3: README.TXT content (cluster 2)
  README_CONTENTS
};

bool isDiskRangeValid(uint32_t lba, uint32_t offset, uint32_t bufsize) {
  if (lba >= kDiskSectorCount || offset >= kDiskSectorSize) return false;
  const uint64_t start = (uint64_t)lba * kDiskSectorSize + offset;
  const uint64_t end = start + bufsize;
  return end <= (uint64_t)kDiskSectorCount * kDiskSectorSize;
}

int32_t mscOnWrite(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize) {
  if (!isDiskRangeValid(lba, offset, bufsize)) return -1;
  uint32_t curLba = lba;
  uint32_t curOffset = offset;
  uint32_t remaining = bufsize;
  const uint8_t* src = buffer;
  while (remaining > 0) {
    uint32_t chunk = kDiskSectorSize - curOffset;
    if (chunk > remaining) chunk = remaining;
    memcpy(mscDisk[curLba] + curOffset, src, chunk);
    src += chunk;
    remaining -= chunk;
    curLba++;
    curOffset = 0;
  }
  return (int32_t)bufsize;
}

int32_t mscOnRead(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize) {
  if (!isDiskRangeValid(lba, offset, bufsize)) return -1;
  uint32_t curLba = lba;
  uint32_t curOffset = offset;
  uint32_t remaining = bufsize;
  uint8_t* dst = (uint8_t*)buffer;
  while (remaining > 0) {
    uint32_t chunk = kDiskSectorSize - curOffset;
    if (chunk > remaining) chunk = remaining;
    memcpy(dst, mscDisk[curLba] + curOffset, chunk);
    dst += chunk;
    remaining -= chunk;
    curLba++;
    curOffset = 0;
  }
  return (int32_t)bufsize;
}

bool mscOnStartStop(uint8_t, bool, bool) {
  return true;
}

void pollCdcEcho() {
  if (!usbCdc) return;
  uint8_t buf[64];
  while (usbCdc->available() > 0) {
    size_t len = (size_t)usbCdc->available();
    if (len > sizeof(buf)) len = sizeof(buf);
    len = usbCdc->read(buf, len);
    if (len == 0) break;
    usbCdc->write(buf, len);
  }
}

void pollVendorEcho() {
  if (!usbVendor || !usbVendor->mounted()) return;
  uint8_t buf[64];
  while (usbVendor->available() > 0) {
    size_t len = (size_t)usbVendor->available();
    if (len > sizeof(buf)) len = sizeof(buf);
    len = usbVendor->read(buf, len);
    if (len == 0) break;
    const uint8_t* cursor = buf;
    size_t remaining = len;
    while (remaining > 0) {
      const size_t written = usbVendor->write(cursor, remaining);
      if (written == 0) break;
      cursor += written;
      remaining -= written;
    }
  }
}

void syncUsbBeforeRestart() {
  if (usbMode == USB_MODE_MSC_LITTLEFS && usbMscLittlefsReady()) {
    usbMscLittlefsSync();
  }
}

#if VUESP_SCRIPT
bool valueToInt(const Value& value, int32_t& out) {
  if (value.type == VAL_INT) {
    out = value.intVal;
    return true;
  }
  if (value.type == VAL_UINT) {
    out = (int32_t)value.uintVal;
    return true;
  }
  if (value.type == VAL_FLOAT) {
    out = (int32_t)value.floatVal;
    return true;
  }
  return false;
}

bool usbTypeHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  if (!params || paramCount != 1 || params[0].type != VAL_STRING) return false;
  char text[256];
  uint8_t len = params[0].stringVal.len;
  if (len > sizeof(text) - 1) len = sizeof(text) - 1;
  if (len > 0 && params[0].stringVal.data) {
    memcpy(text, params[0].stringVal.data, len);
  }
  text[len] = '\0';
  result.type = VAL_INT;
  result.intVal = usbHidType(text) ? 1 : 0;
  return true;
}

bool usbKeyHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  if (!params || paramCount < 1 || paramCount > 2) return false;
  int32_t code = 0;
  if (!valueToInt(params[0], code)) return false;
  int32_t modifiers = 0;
  if (paramCount == 2 && !valueToInt(params[1], modifiers)) return false;
  if (code <= 0 || code > 0xE7 || modifiers < 0 || modifiers > 0x0F) return false;
  result.type = VAL_INT;
  result.intVal = usbHidKey((uint8_t)code, (uint8_t)modifiers) ? 1 : 0;
  return true;
}

bool usbMouseMoveHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  if (!params || paramCount != 2) return false;
  int32_t dx = 0;
  int32_t dy = 0;
  if (!valueToInt(params[0], dx) || !valueToInt(params[1], dy)) return false;
  result.type = VAL_INT;
  result.intVal = usbHidMouseMove(dx, dy) ? 1 : 0;
  return true;
}

bool usbMouseClickHandler(uint8_t paramCount, const Value* params, Value& result, void*) {
  if (!params && paramCount > 0) return false;
  if (paramCount > 1) return false;
  int32_t button = 0;
  if (paramCount == 1 && !valueToInt(params[0], button)) return false;
  if (button < 0 || button > 2) return false;
  result.type = VAL_INT;
  result.intVal = usbHidMouseClick((uint8_t)button) ? 1 : 0;
  return true;
}
#endif

void registerScriptFunctions() {
#if VUESP_SCRIPT
  bytecodeService.vm().registerFunction(16, usbTypeHandler);
  bytecodeService.vm().registerFunction(17, usbKeyHandler);
  bytecodeService.vm().registerFunction(18, usbMouseMoveHandler);
  bytecodeService.vm().registerFunction(19, usbMouseClickHandler);
#endif
}

}  // namespace

void setupFirstUsb() {
  uint8_t mode = USB_MODE_OFF;
  const TConfigStatus status = configStore.read("usb", &mode, sizeof(mode), CONFIG_USB_VERSION);
  if (status != TConfigStatus::Ok || mode >= USB_MODE_COUNT) {
    mode = USB_MODE_OFF;
  }
  usbMode = mode;
}

uint8_t usbCurrentMode() {
  return usbMode;
}

const char* usbModeName(uint8_t mode) {
  if (mode >= USB_MODE_COUNT) return kModeNames[USB_MODE_OFF];
  return kModeNames[mode];
}

uint8_t usbModeFromName(const char* name) {
  if (!name) return USB_MODE_INVALID;
  for (uint8_t i = 0; i < USB_MODE_COUNT; i++) {
    if (strcmp(name, kModeNames[i]) == 0) return i;
  }
  return USB_MODE_INVALID;
}

bool usbSetMode(uint8_t mode) {
  if (mode >= USB_MODE_COUNT) return false;
  const TConfigStatus status = configStore.write("usb", &mode, sizeof(mode), CONFIG_USB_VERSION);
  if (status != TConfigStatus::Ok) {
#if VUESP_LOG_LEVEL >= 1
    VUESP_LOG(1, "[config] usb write: %d\n", (int)status);
#endif
    return false;
  }
  requestRestart(kUsbRestartDelayMs, kUsbRestartGraceMs);
  return true;
}

bool usbConnected() {
  return (bool)USB;
}

bool usbMscSync() {
  if (usbMode != USB_MODE_MSC_LITTLEFS) return false;
  return usbMscLittlefsSync();
}

bool usbHidKeyboardReady() {
  return usbStarted && usbKeyboard && usbHid && usbHid->ready();
}

bool usbHidMouseReady() {
  return usbStarted && usbMouse && usbHid && usbHid->ready();
}

bool usbHidType(const char* text) {
  if (!text || !usbHidKeyboardReady()) return false;
  for (const char* p = text; *p; p++) {
    if (*p == '\r') continue;
    if (!usbHidKeyboardReady()) {
      usbKeyboard->releaseAll();
      return false;
    }
    usbKeyboard->write((uint8_t)*p);
    delay(kHidCharDelayMs);
  }
  usbKeyboard->releaseAll();
  return true;
}

bool usbHidKey(uint8_t code, uint8_t modifiers) {
  if (!usbHidKeyboardReady() || code == 0) return false;
  KeyReport report = {};
  report.modifiers = modifiers & 0x0F;
  report.keys[0] = code;
  usbKeyboard->sendReport(&report);
  delay(kHidCharDelayMs);
  KeyReport release = {};
  usbKeyboard->sendReport(&release);
  delay(kHidCharDelayMs);
  return true;
}

bool usbHidMouseMove(int32_t dx, int32_t dy) {
  if (!usbHidMouseReady()) return false;
  if (dx == 0 && dy == 0) return true;
  while (dx != 0 || dy != 0) {
    if (!usbHidMouseReady()) return false;
    int32_t stepX = dx > 127 ? 127 : (dx < -127 ? -127 : dx);
    int32_t stepY = dy > 127 ? 127 : (dy < -127 ? -127 : dy);
    usbMouse->move((int8_t)stepX, (int8_t)stepY, 0, 0);
    dx -= stepX;
    dy -= stepY;
    delay(kHidCharDelayMs);
  }
  return true;
}

bool usbHidMouseClick(uint8_t button) {
  if (!usbHidMouseReady()) return false;
  uint8_t mask = 0;
  switch (button) {
    case 0:
      mask = MOUSE_LEFT;
      break;
    case 1:
      mask = MOUSE_RIGHT;
      break;
    case 2:
      mask = MOUSE_MIDDLE;
      break;
    default:
      return false;
  }
  usbMouse->click(mask);
  delay(kHidCharDelayMs);
  return true;
}

void setupUsb() {
  registerScriptFunctions();
  setRestartSyncHook(syncUsbBeforeRestart);

  if (usbMode == USB_MODE_OFF || usbMode >= USB_MODE_COUNT) {
    usbStarted = false;
    VUESP_LOG(2, "[usb] mode=off\n");
    return;
  }

  const uint8_t mode = usbMode;
  const bool uartBridgeMode = mode == USB_MODE_UART_BRIDGE;
  const bool needCdc = mode == USB_MODE_CDC || mode == USB_MODE_COMPOSITE || uartBridgeMode;
  const bool needKeyboard =
      mode == USB_MODE_HID_KEYBOARD || mode == USB_MODE_HID_KEYBOARD_MOUSE ||
      mode == USB_MODE_COMPOSITE;
  const bool needMouse =
      mode == USB_MODE_HID_MOUSE || mode == USB_MODE_HID_KEYBOARD_MOUSE ||
      mode == USB_MODE_COMPOSITE;
  const bool mscLittlefsMode = mode == USB_MODE_MSC_LITTLEFS;
  const bool needMsc = mode == USB_MODE_MSC || mode == USB_MODE_COMPOSITE || mscLittlefsMode;
  const bool needVendor = mode == USB_MODE_VENDOR;

  USB.manufacturerName("vuesp");
  USB.productName(kModeProductNames[mode]);
  if (needVendor) {
    USB.webUSB(true);
    USB.webUSBURL("https://vuesp.ru/");
  }

  // Constructors register TinyUSB interfaces, so create only the selected ones.
  if (needCdc) usbCdc = new USBCDC();
  if (needKeyboard || needMouse) usbHid = new USBHID();
  if (needKeyboard) usbKeyboard = new USBHIDKeyboard();
  if (needMouse) usbMouse = new USBHIDMouse();
  if (needMsc) usbMsc = new USBMSC();
  if (needVendor) usbVendor = new USBVendor();

  if (uartBridgeMode) usbUartBridgeBegin(usbCdc);
  if (usbCdc) usbCdc->begin();
  if (usbHid) usbHid->begin();
  if (usbKeyboard) usbKeyboard->begin();
  if (usbMouse) usbMouse->begin();
  if (usbVendor) usbVendor->begin();

  if (mscLittlefsMode) usbMscLittlefsInit();

  bool mscOk = false;
  if (usbMsc) {
    usbMsc->vendorID("vuesp");
    usbMsc->productID(mode == USB_MODE_COMPOSITE ? "Composite"
                       : mscLittlefsMode              ? "LittleFS"
                                                      : "RAMDISK");
    usbMsc->productRevision("1.0");
    if (mscLittlefsMode) {
      usbMsc->onStartStop(usbMscLittlefsOnStartStop);
      usbMsc->onRead(usbMscLittlefsRead);
      usbMsc->onWrite(usbMscLittlefsWrite);
      mscOk = usbMsc->begin(kUsbMscLittlefsSectors, kUsbMscLittlefsSectorSize);
    } else {
      usbMsc->onStartStop(mscOnStartStop);
      usbMsc->onRead(mscOnRead);
      usbMsc->onWrite(mscOnWrite);
      mscOk = usbMsc->begin(kDiskSectorCount, kDiskSectorSize);
    }
  }

  // All interface begin() calls must happen before USB.begin().
  usbStarted = USB.begin();

  if (usbMsc && (!mscLittlefsMode || usbMscLittlefsReady())) {
    usbMsc->mediaPresent(true);
    lastMediaPresent = millis();
  }

  VUESP_LOG(2, "[usb] mode=%s started=%d msc=%d\n", usbModeName(mode), usbStarted ? 1 : 0,
            mscOk ? 1 : 0);
}

void loopUsb(uint32_t now) {
  if (usbMode != USB_MODE_UART_BRIDGE) pollCdcEcho();
  pollVendorEcho();

  if (usbMode == USB_MODE_UART_BRIDGE && usbStarted) usbUartBridgeLoop();

  if (usbMsc && (usbMode != USB_MODE_MSC_LITTLEFS || usbMscLittlefsReady()) &&
      (uint32_t)(now - lastMediaPresent) >= kMediaPresentIntervalMs) {
    lastMediaPresent = now;
    usbMsc->mediaPresent(true);
  }

  if (usbMode == USB_MODE_MSC_LITTLEFS && usbStarted) usbMscLittlefsLoop();
}
