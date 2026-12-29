#include "./BytecodeHttp.h"

#include "../../const/features.h"

#if VUESP_SCRIPT

#include <LittleFS.h>

#include "../../const/protocol.h"
#include "../../webserver/webserver.h"
#include "./BytecodeService.h"
#include "./ScriptFiles.h"
#include "./ScriptProtocol.h"

using namespace vuesp::bytecode;

namespace {

static File g_uploadFile;
static bool g_uploadOpen = false;
static uint32_t g_uploadLen = 0;
static bool g_uploadFailed = false;
static bool g_uploadHandedOff = false;
static uint32_t g_uploadSeq = 0;

static bool bytecodeNameFromRequest(AsyncWebServerRequest* request,
                                  char name[kMaxScriptNameLen]) {
  const AsyncWebParameter* param = request->getParam("name");
  if (!param) return false;
  const String& value = param->value();
  if (!normalizeScriptName(value.c_str(), name)) return false;
  // A NUL inside the parameter would truncate the name silently.
  if (strlen(name) != value.length()) return false;
  return true;
}

static uint16_t bytecodeRequestId(AsyncWebServerRequest* request) {
  const AsyncWebParameter* param = request->getParam("request");
  return param ? (uint16_t)param->value().toInt() : 0;
}

static void onBytecodeBody(AsyncWebServerRequest* request, uint8_t* data,
                           size_t len, size_t index, size_t total) {
  if (request->_tempObject == (void*)1) return;
  if (index == 0) {
    if (g_uploadOpen || scriptProtocol.isBusy()) {
      request->_tempObject = (void*)1;
      return;
    }
    const uint32_t seq = ++g_uploadSeq;
    g_uploadLen = 0;
    g_uploadFailed = false;
    g_uploadHandedOff = false;
    LittleFS.remove(kScriptUploadPath);
    g_uploadFile = LittleFS.open(kScriptUploadPath, "w");
    g_uploadOpen = (bool)g_uploadFile;
    if (!g_uploadOpen) {
      g_uploadFailed = true;
      return;
    }
    request->onDisconnect([seq]() {
      if (seq != g_uploadSeq) return;
      if (g_uploadOpen) {
        g_uploadFile.close();
        g_uploadOpen = false;
      }
      if (!g_uploadHandedOff) LittleFS.remove(kScriptUploadPath);
    });
  }

  if (!g_uploadOpen) {
    g_uploadFailed = true;
    return;
  }
  if ((total > 0 && total > kMaxScriptFileBytes) ||
      len > kMaxScriptFileBytes - g_uploadLen) {
    g_uploadFailed = true;
    return;
  }
  if (g_uploadFile.write(data, len) != len) {
    g_uploadFailed = true;
    return;
  }
  g_uploadLen += (uint32_t)len;
}

static void onBytecodePost(AsyncWebServerRequest* request) {
  if (request->_tempObject == (void*)1) {
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }

  if (g_uploadOpen) {
    g_uploadFile.close();
    g_uploadOpen = false;
  }

  char name[kMaxScriptNameLen];
  if (!bytecodeNameFromRequest(request, name)) {
    LittleFS.remove(kScriptUploadPath);
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }
  if (g_uploadFailed) {
    LittleFS.remove(kScriptUploadPath);
    request->send(413, RES_TYPE_JSON, status(0));
    return;
  }
  if (g_uploadLen == 0) {
    LittleFS.remove(kScriptUploadPath);
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }

  const AsyncWebParameter* run = request->getParam("run");
  const bool runAfter = run && run->value() == "1";
  const uint16_t requestId = bytecodeRequestId(request);
  if (!scriptProtocol.queueSave(name, requestId, runAfter)) {
    LittleFS.remove(kScriptUploadPath);
    request->send(409, RES_TYPE_JSON, status(0));
    return;
  }
  g_uploadHandedOff = true;

  char body[48];
  snprintf(body, sizeof(body), "{\"state\":true,\"request\":%u}",
           (unsigned)requestId);
  request->send(202, RES_TYPE_JSON, body);
}

static void onBytecodeGet(AsyncWebServerRequest* request) {
  char name[kMaxScriptNameLen];
  if (!bytecodeNameFromRequest(request, name)) {
    request->send(400, RES_TYPE_JSON, status(0));
    return;
  }

  char path[kScriptPathSize];
  scriptPath(name, path);
  if (!LittleFS.exists(path)) {
    request->send(404, RES_TYPE_JSON, status(0));
    return;
  }
  request->send(LittleFS, path, "application/octet-stream", true);
}

static void onBytecodeCapabilities(AsyncWebServerRequest* request) {
  const char* json = bytecodeService.capabilitiesJson();
  if (!json) return request->send(500, RES_TYPE_JSON, status(0));
  request->send(200, RES_TYPE_JSON, json);
}

static void onBytecodeList(AsyncWebServerRequest* request) {
  const char* json = bytecodeService.listJson();
  if (!json) return request->send(500, RES_TYPE_JSON, status(0));
  request->send(200, RES_TYPE_JSON, json);
}

}  // namespace

void setupBytecodeHttp(AsyncWebServer& server) {
  server.on("/api/vm/bytecode", HTTP_POST, onBytecodePost, nullptr, onBytecodeBody);
  server.on("/api/vm/bytecode", HTTP_GET, onBytecodeGet);
  server.on("/api/vm/capabilities", HTTP_GET, onBytecodeCapabilities);
  server.on("/api/vm/list", HTTP_GET, onBytecodeList);
}

#endif
