#include "./BytecodeService.h"

#include <Arduino.h>
#include <LittleFS.h>

#include <stdlib.h>
#include <string.h>

#include "./BytecodeJson.h"
#include "./BytecodeVerifier.h"

#include "../../const/features.h"

using namespace vuesp::bytecode;

namespace {

const Capabilities kCaps = {
    1,
    (uint16_t)kScriptLimits.maxCodeBytes,
    (uint16_t)kScriptLimits.stackSize,
    {kScriptLimits.vars[0], kScriptLimits.vars[1], kScriptLimits.vars[2],
     kScriptLimits.vars[3], kScriptLimits.vars[4], kScriptLimits.vars[5],
     kScriptLimits.vars[6], kScriptLimits.vars[7]},
    kScriptLimits.maxStringLen,
    kScriptLimits.maxArrayLen,
    kScriptLimits.instrPerTick,
    kScriptLimits.usPerTick,
    kScriptLimits.updateBudgetUs,
    kScriptFunctions,
    kScriptFunctionCount,
    kScriptEvents,
    kScriptEventCount,
};

bool readFull(File& file, uint8_t* buffer, uint16_t len) {
  uint16_t offset = 0;
  while (offset < len) {
    const size_t read = file.read(buffer + offset, len - offset);
    if (read == 0) return false;
    offset = (uint16_t)(offset + read);
  }
  return true;
}

struct ScriptHeader {
  uint16_t codeSize;
  uint16_t sourceSize;
  uint32_t sourceCrc;
};

bool readScriptHeader(File& file, ScriptHeader& header) {
  uint8_t raw[kScriptFileHeaderSize];
  if (!readFull(file, raw, sizeof(raw)) || memcmp(raw, "VSF3", 4) != 0) {
    return false;
  }
  header.codeSize = readU16(raw + 4);
  header.sourceSize = readU16(raw + 6);
  header.sourceCrc = readU32(raw + 8);
  return header.codeSize >= kHeaderSize && header.codeSize <= kMaxCodeBytes &&
         header.sourceSize <= kMaxSourceBytes &&
         file.size() ==
             (size_t)kScriptFileHeaderSize + header.codeSize + header.sourceSize;
}

struct Utf8State {
  uint8_t remaining;
  uint8_t lo;
  uint8_t hi;
};

bool utf8Feed(Utf8State& state, uint8_t byte) {
  if (state.remaining == 0) {
    if (byte <= 0x7f) return true;
    if (byte >= 0xc2 && byte <= 0xdf) {
      state.remaining = 1;
      state.lo = 0x80;
      state.hi = 0xbf;
      return true;
    }
    if (byte >= 0xe0 && byte <= 0xef) {
      state.remaining = 2;
      state.lo = byte == 0xe0 ? 0xa0 : 0x80;
      state.hi = byte == 0xed ? 0x9f : 0xbf;
      return true;
    }
    if (byte >= 0xf0 && byte <= 0xf4) {
      state.remaining = 3;
      state.lo = byte == 0xf0 ? 0x90 : 0x80;
      state.hi = byte == 0xf4 ? 0x8f : 0xbf;
      return true;
    }
    return false;
  }
  if (byte < state.lo || byte > state.hi) return false;
  state.remaining--;
  state.lo = 0x80;
  state.hi = 0xbf;
  return true;
}

uint8_t checkSource(File& file, const ScriptHeader& header) {
  uint8_t buf[64];
  uint32_t crc = 0xffffffffu;
  Utf8State utf8 = {0, 0x80, 0xbf};
  bool utf8Valid = true;
  uint16_t remaining = header.sourceSize;
  while (remaining) {
    const uint16_t n = remaining < sizeof(buf) ? remaining : sizeof(buf);
    if (!readFull(file, buf, n)) return SCRIPTRES_IO;
    crc = crc32Update(crc, buf, n);
    if (utf8Valid) {
      for (uint16_t i = 0; i < n; i++) {
        if (!utf8Feed(utf8, buf[i])) {
          utf8Valid = false;
          break;
        }
      }
    }
    remaining = (uint16_t)(remaining - n);
  }
  if ((crc ^ 0xffffffffu) != header.sourceCrc) return SCRIPTRES_CRC;
  if (!utf8Valid || utf8.remaining != 0) return SCRIPTRES_INVALID;
  return SCRIPTRES_OK;
}

}  // namespace

BytecodeService bytecodeService;

void BytecodeService::begin() {
  LittleFS.remove(kScriptUploadPath);
  memset(_slots, 0, sizeof(_slots));

  _vm.setCapabilities(kCaps);
  _vm.setDataProvider(&BytecodeService::dataThunk, this);
  _vm.setScriptResolver(&BytecodeService::resolveThunk, this);

  _files.begin();
  runScript("boot");
}

void BytecodeService::loop(uint32_t now) { _vm.update(now); }

bool BytecodeService::addData(const char* name, void* base, const DataField* fields,
                              uint8_t count) {
  return _data.add(name, base, fields, count);
}

void BytecodeService::clearData() { _data.clear(); }

bool BytecodeService::dataThunk(const char* id, DataKind kind, DataValue& value,
                                bool write, void* userData) {
  if (!userData) return false;
  return static_cast<BytecodeService*>(userData)->_data.access(id, kind, value, write);
}

int8_t BytecodeService::findSlot(uint8_t id) const {
  for (uint8_t i = 0; i < kCacheSlots; i++) {
    if (_slots[i].used && _slots[i].id == id) return (int8_t)i;
  }
  return -1;
}

int8_t BytecodeService::findFreeSlot() const {
  for (uint8_t i = 0; i < kCacheSlots; i++) {
    if (!_slots[i].used) return (int8_t)i;
  }
  return -1;
}

int8_t BytecodeService::loadEntryToSlot(uint8_t index, uint8_t id,
                                        VmError& error) {
  error = VmError::NONE;
  int8_t slot = findSlot(id);
  if (slot >= 0) return slot;

  slot = findFreeSlot();
  if (slot < 0) {
    for (uint8_t i = 0; i < kCacheSlots; i++) {
      if (_slots[i].used && !_vm.isScriptActive(_slots[i].id)) {
        _vm.removeScript(_slots[i].id);
        _slots[i].used = false;
        slot = (int8_t)i;
        break;
      }
    }
  }
  if (slot < 0) {
    error = VmError::NO_CACHE;
    return -1;
  }

  const char* name = _files.name(index);
  if (!name) {
    error = VmError::NO_SCRIPT;
    return -1;
  }
  char path[kScriptPathSize];
  scriptPath(name, path);
  File file = LittleFS.open(path, "r");
  if (!file) {
    error = VmError::PARSE;
    return -1;
  }
  ScriptHeader header;
  if (!readScriptHeader(file, header)) {
    file.close();
    error = VmError::PARSE;
    return -1;
  }
  const bool ok = readFull(file, _slots[slot].data, header.codeSize);
  file.close();
  if (!ok) {
    error = VmError::PARSE;
    return -1;
  }

  _slots[slot].used = true;
  _slots[slot].id = id;
  _slots[slot].len = header.codeSize;
  return slot;
}

uint8_t BytecodeService::saveScriptFromFile(const char* name, const char* path,
                                            bool runAfter) {
  size_t size = 0;
  uint8_t* data = nullptr;
  {
    File file = LittleFS.open(path, "r");
    if (!file) return SCRIPTRES_IO;
    ScriptHeader header;
    if (!readScriptHeader(file, header)) {
      file.close();
      return SCRIPTRES_INVALID;
    }
    size = header.codeSize;
    data = (uint8_t*)malloc(size);
    if (!data) {
      file.close();
      return SCRIPTRES_NO_SPACE;
    }
    if (!readFull(file, data, header.codeSize)) {
      file.close();
      free(data);
      return SCRIPTRES_IO;
    }
    const uint8_t status = checkSource(file, header);
    file.close();
    if (status != SCRIPTRES_OK) {
      free(data);
      return status;
    }
  }

  ContainerView view;
  ParseError parseError;
  VerifyResult verify;
  uint8_t result = SCRIPTRES_OK;
  if (!parseContainer(data, (uint16_t)size, view, parseError) ||
      !verifyContainer(view, kCaps, verify)) {
    result = SCRIPTRES_VERIFY;
  }

  uint8_t index = 0;
  if (result == SCRIPTRES_OK) {
    result = _files.commit(name, path, index);
  }

  if (result == SCRIPTRES_OK) {
    const uint8_t id = (uint8_t)(index + 1);
    const int8_t slot = findSlot(id);
    if (slot >= 0) {
      memcpy(_slots[slot].data, data, size);
      _slots[slot].len = (uint16_t)size;
      if (!_vm.loadScript(id, _slots[slot].data, _slots[slot].len, false, true)) {
        _slots[slot].used = false;
      }
    }
  }
  free(data);
  if (result != SCRIPTRES_OK) return result;

  if (runAfter && !runScript(name)) return SCRIPTRES_INVALID;
  return SCRIPTRES_OK;
}

uint8_t BytecodeService::removeScript(const char* name) {
  uint8_t index = 0;
  const uint8_t result = _files.remove(name, index);
  if (result != SCRIPTRES_OK) return result;

  const uint8_t id = (uint8_t)(index + 1);
  _vm.removeScript(id);
  const int8_t slot = findSlot(id);
  if (slot >= 0) _slots[slot].used = false;
  return SCRIPTRES_OK;
}

bool BytecodeService::resolveThunk(void* userData, const char* name, uint8_t& id,
                                   const uint8_t*& data, uint16_t& size,
                                   VmError& error) {
  if (!userData) {
    error = VmError::NO_SCRIPT;
    return false;
  }
  return static_cast<BytecodeService*>(userData)
      ->resolveScript(name, id, data, size, error);
}

bool BytecodeService::resolveScript(const char* name, uint8_t& id,
                                    const uint8_t*& data, uint16_t& size,
                                    VmError& error) {
  error = VmError::NO_SCRIPT;
  const int8_t index = _files.find(name);
  if (index < 0) return false;

  id = (uint8_t)(index + 1);
  error = VmError::NONE;
  const int8_t slot = loadEntryToSlot((uint8_t)index, id, error);
  if (slot < 0) return false;

  data = _slots[slot].data;
  size = _slots[slot].len;
  return true;
}

bool BytecodeService::runScript(const char* name) {
  const int8_t index = _files.find(name);
  if (index < 0) return false;

  const uint8_t id = (uint8_t)(index + 1);
  VmError loadError = VmError::NONE;
  const int8_t slot = loadEntryToSlot((uint8_t)index, id, loadError);
  if (slot < 0) {
    _vm.reportError(loadError == VmError::NONE ? VmError::NO_SCRIPT : loadError, id, 0);
    return false;
  }
  if (!_vm.loadScript(id, _slots[slot].data, _slots[slot].len)) {
    _slots[slot].used = false;
    _vm.removeScript(id);
    return false;
  }
  return _vm.runScript(id) >= 0;
}

bool BytecodeService::stopScript(const char* name) {
  const int8_t index = _files.find(name);
  if (index < 0) return false;
  return _vm.stopScript((uint8_t)(index + 1));
}

void BytecodeService::stopAll() { _vm.stopAll(); }

bool BytecodeService::emitEvent(const char* name, uint8_t count,
                                const int32_t* params) {
  return _vm.emitEventByName(name, count, params);
}

uint8_t BytecodeService::scriptCount() const { return _vm.scriptCount(); }

uint8_t BytecodeService::savedCount() const { return _files.count(); }

uint8_t BytecodeService::scriptStateByIndex(uint8_t index) const {
  const char* stored = _files.name(index);
  if (!stored) return 0;
  const uint8_t id = (uint8_t)(index + 1);
  uint8_t state = 0;
  if (findSlot(id) >= 0) state |= SCRIPT_STATE_LOADED;
  if (_vm.isScriptActive(id)) state |= SCRIPT_STATE_ACTIVE;
  if (_vm.lastError() != VmError::NONE && _vm.lastErrorScript() == id) {
    state |= SCRIPT_STATE_ERROR;
  }
  if (strcmp(stored, "boot") == 0) state |= SCRIPT_STATE_BOOT;
  return state;
}

uint8_t BytecodeService::scriptState(const char* name) const {
  const int8_t index = _files.find(name);
  if (index < 0) return 0;
  return scriptStateByIndex((uint8_t)index);
}

bool BytecodeService::scriptName(uint8_t id, char name[kMaxScriptNameLen]) const {
  if (!name || id == 0) return false;
  const char* stored = _files.name((uint8_t)(id - 1));
  if (!stored) return false;
  memcpy(name, stored, kMaxScriptNameLen);
  return true;
}

uint8_t BytecodeService::lastErrorCode() const { return (uint8_t)_vm.lastError(); }

uint16_t BytecodeService::lastErrorPc() const { return _vm.lastErrorPc(); }

const char* BytecodeService::capabilitiesJson() const {
  static char buf[kCapabilitiesJsonBytes];
  const size_t len = formatCapabilities(
      buf, sizeof(buf), _vm.capabilities(), kScriptLimits.maxSavedScripts,
      kScriptLimits.cacheSlots);
  return len ? buf : nullptr;
}

const char* BytecodeService::listJson() const {
  static char buf[kListJsonBytes];
  ScriptListEntry entries[kMaxSavedScripts];
  uint8_t count = 0;
  for (uint8_t i = 0; i < kMaxSavedScripts; i++) {
    const char* name = _files.name(i);
    if (!name) continue;
    ScriptListEntry& out = entries[count];
    memcpy(out.name, name, kMaxScriptNameLen);
    out.state = scriptStateByIndex(i);
    count++;
  }
  const size_t len = formatScriptList(buf, sizeof(buf), entries, count);
  return len ? buf : nullptr;
}
