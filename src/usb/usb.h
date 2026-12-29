#ifndef VUESP_USB_H
#define VUESP_USB_H

#include <stdint.h>

class AsyncWebServer;

enum UsbMode : uint8_t {
  USB_MODE_OFF = 0,
  USB_MODE_CDC,
  USB_MODE_HID_KEYBOARD,
  USB_MODE_HID_MOUSE,
  USB_MODE_HID_KEYBOARD_MOUSE,
  USB_MODE_MSC,
  USB_MODE_VENDOR,
  USB_MODE_COMPOSITE,
  USB_MODE_MSC_LITTLEFS,
  USB_MODE_UART_BRIDGE,
  USB_MODE_COUNT
};

#define USB_MODE_INVALID 0xFF

void setupFirstUsb();
void setupUsb();
void loopUsb(uint32_t now);

uint8_t usbCurrentMode();
const char* usbModeName(uint8_t mode);
uint8_t usbModeFromName(const char* name);
bool usbSetMode(uint8_t mode);
bool usbConnected();
bool usbMscSync();

bool usbHidKeyboardReady();
bool usbHidMouseReady();
bool usbHidType(const char* text);
bool usbHidKey(uint8_t code, uint8_t modifiers);
bool usbHidMouseMove(int32_t dx, int32_t dy);
bool usbHidMouseClick(uint8_t button);

void setupUsbHttp(AsyncWebServer& server);

#endif
