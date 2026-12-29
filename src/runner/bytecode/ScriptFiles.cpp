#include "./ScriptFiles.h"

#include <LittleFS.h>
#include <stdio.h>
#include <string.h>

#include "../../const/protocol.h"

namespace vuesp {
namespace bytecode {

namespace {

const char kScriptDir[] = "/scripts";

bool validNameChar(uint8_t c, bool first) {
  if (c >= (uint8_t)'a' && c <= (uint8_t)'z') return true;
  if (c == (uint8_t)'_') return true;
  if (first) return false;
  if (c >= (uint8_t)'0' && c <= (uint8_t)'9') return true;
  return c == (uint8_t)'-';
}

// A directory entry is accepted only when the whole file name is the
// canonical lowercase "<name>.bc" produced by scriptPath().
bool canonicalFileName(const char* fileName, char out[kMaxScriptNameLen]) {
  const char* base = strrchr(fileName, '/');
  base = base ? base + 1 : fileName;

  const size_t len = strlen(base);
  if (len < 4 || len > (size_t)kMaxScriptNameLen - 1 + 3) return false;
  if (strcmp(base + len - 3, ".bc") != 0) return false;

  for (size_t i = 0; i < len - 3; ++i) {
    if (!validNameChar((uint8_t)base[i], i == 0)) return false;
  }
  memcpy(out, base, len - 3);
  out[len - 3] = '\0';
  return true;
}

}  // namespace

bool normalizeScriptName(const char* input, char out[kMaxScriptNameLen]) {
  if (!input || !out) return false;
  size_t length = 0;
  while (input[length] != '\0') {
    if (length >= kMaxScriptNameLen - 1) return false;
    uint8_t c = (uint8_t)input[length];
    if (c >= (uint8_t)'A' && c <= (uint8_t)'Z') {
      c = (uint8_t)(c - (uint8_t)'A' + (uint8_t)'a');
    }
    if (!validNameChar(c, length == 0)) return false;
    out[length] = (char)c;
    length++;
  }
  if (length == 0) return false;
  out[length] = '\0';
  return true;
}

void scriptPath(const char* normalized, char out[kScriptPathSize]) {
  snprintf(out, kScriptPathSize, "%s/%s.bc", kScriptDir, normalized);
}

void ScriptFiles::begin() {
  memset(_names, 0, sizeof(_names));
  _count = 0;

  if (!LittleFS.exists(kScriptDir)) return;

#if defined(ESP8266)
  Dir dir = LittleFS.openDir(kScriptDir);
  while (dir.next()) {
    if (!dir.isFile()) continue;
    char name[kMaxScriptNameLen];
    if (!canonicalFileName(dir.fileName().c_str(), name)) continue;
    if (_count >= kMaxSavedScripts) break;
    strcpy(_names[_count], name);
    _count++;
  }
#else
  File dir = LittleFS.open(kScriptDir);
  if (!dir) return;
  for (;;) {
    File entry = dir.openNextFile();
    if (!entry) break;
    const bool isFile = !entry.isDirectory();
    char name[kMaxScriptNameLen];
    const bool valid = isFile && canonicalFileName(entry.name(), name);
    entry.close();
    if (!valid) continue;
    if (_count >= kMaxSavedScripts) break;
    strcpy(_names[_count], name);
    _count++;
  }
  dir.close();
#endif
}

int8_t ScriptFiles::findNormalized(const char* normalized) const {
  for (uint8_t i = 0; i < kMaxSavedScripts; i++) {
    if (_names[i][0] && strcmp(_names[i], normalized) == 0) return (int8_t)i;
  }
  return -1;
}

int8_t ScriptFiles::find(const char* name) const {
  char normalized[kMaxScriptNameLen];
  if (!normalizeScriptName(name, normalized)) return -1;
  return findNormalized(normalized);
}

uint8_t ScriptFiles::commit(const char* name, const char* uploadPath,
                            uint8_t& index) {
  char normalized[kMaxScriptNameLen];
  if (!normalizeScriptName(name, normalized)) return SCRIPTRES_INVALID;

  int8_t slot = findNormalized(normalized);
  if (slot < 0) {
    for (uint8_t i = 0; i < kMaxSavedScripts; i++) {
      if (!_names[i][0]) {
        slot = (int8_t)i;
        break;
      }
    }
    if (slot < 0) return SCRIPTRES_NO_SPACE;
  }

  // ESP8266 LittleFS removes an emptied parent directory on delete and
  // rename() will not recreate it.
  if (!_count && !LittleFS.exists(kScriptDir) && !LittleFS.mkdir(kScriptDir)) {
    return SCRIPTRES_IO;
  }

  char path[kScriptPathSize];
  scriptPath(normalized, path);
  if (!LittleFS.rename(uploadPath, path)) return SCRIPTRES_IO;

  const bool isNew = !_names[slot][0];
  strcpy(_names[slot], normalized);
  if (isNew) _count++;
  index = (uint8_t)slot;
  return SCRIPTRES_OK;
}

uint8_t ScriptFiles::remove(const char* name, uint8_t& index) {
  char normalized[kMaxScriptNameLen];
  if (!normalizeScriptName(name, normalized)) return SCRIPTRES_INVALID;

  const int8_t slot = findNormalized(normalized);
  if (slot < 0) return SCRIPTRES_NOT_FOUND;

  char path[kScriptPathSize];
  scriptPath(normalized, path);
  if (!LittleFS.remove(path)) return SCRIPTRES_IO;

  _names[slot][0] = '\0';
  _count--;
  index = (uint8_t)slot;
  return SCRIPTRES_OK;
}

}  // namespace bytecode
}  // namespace vuesp
