#include "./usb.h"

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <stdio.h>
#include <stdlib.h>

#include "../webserver/webserver.h"

namespace {

const size_t kMaxHidText = 256;

const char* jsonBool(bool value) {
  return value ? "true" : "false";
}

bool parseLongParam(AsyncWebServerRequest* request, const char* name, long& out) {
  if (!request->hasParam(name)) return false;
  const String value = request->getParam(name)->value();
  if (value.length() == 0) return false;
  char* end = nullptr;
  const long parsed = strtol(value.c_str(), &end, 10);
  if (!end || *end != '\0') return false;
  out = parsed;
  return true;
}

void onUsbStatus(AsyncWebServerRequest* request) {
  const uint8_t mode = usbCurrentMode();
  char body[96];
  snprintf(body, sizeof(body), "{\"mode\":\"%s\",\"modeId\":%u,\"connected\":%s}",
           usbModeName(mode), (unsigned)mode, jsonBool(usbConnected()));
  request->send(200, RES_TYPE_JSON, body);
}

void onUsbMode(AsyncWebServerRequest* request) {
  if (!request->hasParam("mode")) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  const String name = request->getParam("mode")->value();
  const uint8_t mode = usbModeFromName(name.c_str());
  if (mode == USB_MODE_INVALID) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  if (!usbSetMode(mode)) {
    request->send(500, RES_TYPE_JSON, status(0));
    return;
  }
  char body[128];
  snprintf(body, sizeof(body),
           "{\"state\":true,\"mode\":\"%s\",\"modeId\":%u,\"connected\":%s,\"reboot\":true}",
           usbModeName(mode), (unsigned)mode, jsonBool(usbConnected()));
  request->send(200, RES_TYPE_JSON, body);
}

void onUsbMscSync(AsyncWebServerRequest* request) {
  if (usbCurrentMode() != USB_MODE_MSC_LITTLEFS) {
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }
  if (!usbMscSync()) {
    request->send(500, RES_TYPE_JSON, status(0));
    return;
  }
  request->send(200, RES_TYPE_JSON, status(1));
}

void onUsbHidType(AsyncWebServerRequest* request) {
  if (!request->hasParam("text")) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  const String text = request->getParam("text")->value();
  if (text.length() == 0 || text.length() > kMaxHidText) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  if (!usbHidKeyboardReady()) {
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }
  if (!usbHidType(text.c_str())) {
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }
  request->send(200, RES_TYPE_JSON, status(1));
}

void onUsbHidMouse(AsyncWebServerRequest* request) {
  long dx = 0;
  long dy = 0;
  if (!parseLongParam(request, "dx", dx) || !parseLongParam(request, "dy", dy)) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  if (dx < -4096 || dx > 4096 || dy < -4096 || dy > 4096) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  if (!usbHidMouseReady()) {
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }
  if (!usbHidMouseMove((int32_t)dx, (int32_t)dy)) {
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }
  request->send(200, RES_TYPE_JSON, status(1));
}

void onUsbHidClick(AsyncWebServerRequest* request) {
  long button = 0;
  if (request->hasParam("button") && !parseLongParam(request, "button", button)) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  if (button < 0 || button > 2) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  if (!usbHidMouseReady()) {
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }
  if (!usbHidMouseClick((uint8_t)button)) {
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }
  request->send(200, RES_TYPE_JSON, status(1));
}

}  // namespace

void setupUsbHttp(AsyncWebServer& server) {
  server.on("/api/usb", HTTP_GET, onUsbStatus);
  server.on("/api/usb/mode", HTTP_POST, onUsbMode);
  server.on("/api/usb/msc/sync", HTTP_POST, onUsbMscSync);
  server.on("/api/usb/hid/type", HTTP_POST, onUsbHidType);
  server.on("/api/usb/hid/mouse", HTTP_POST, onUsbHidMouse);
  server.on("/api/usb/hid/click", HTTP_POST, onUsbHidClick);
}
