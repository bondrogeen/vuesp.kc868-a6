#ifndef VUESP_SCRIPT_FILES_H
#define VUESP_SCRIPT_FILES_H

#include <stddef.h>
#include <stdint.h>

#include "./BytecodeFormat.h"

namespace vuesp {
namespace bytecode {

// Per-script storage: each script is a VSF3 file at /scripts/<name>.bc —
// 12-byte header (magic, code size, source size, source CRC32), the raw VBC3
// container, then the original UTF-8 source. Names are the slot identity —
// slot index + 1 is the VM script id and stays stable while other scripts
// are removed.
constexpr uint8_t kMaxSavedScripts = VBC_MAX_SAVED_SCRIPTS;
constexpr uint16_t kScriptFileHeaderSize = 12;
constexpr uint16_t kMaxSourceBytes = 2048;
constexpr uint16_t kMaxScriptFileBytes =
    kScriptFileHeaderSize + kMaxCodeBytes + kMaxSourceBytes;
constexpr size_t kScriptPathSize =
    sizeof("/scripts/.bc") + kMaxScriptNameLen - 1;
constexpr char kScriptUploadPath[] = "/tmp/upload.bc";

// Lowercases ASCII input, validates [a-z_][a-z0-9_-]{0,14} and writes a
// NUL-terminated name into out. Returns false for empty/invalid/long input.
bool normalizeScriptName(const char* input, char out[kMaxScriptNameLen]);

// Builds /scripts/<normalized>.bc; the caller passes an already normalized
// name so paths on disk are always canonical.
void scriptPath(const char* normalized, char out[kScriptPathSize]);

class ScriptFiles {
 public:
  void begin();
  int8_t find(const char* name) const;
  const char* name(uint8_t index) const {
    return index < kMaxSavedScripts && _names[index][0] ? _names[index]
                                                      : nullptr;
  }
  uint8_t count() const { return _count; }

  // SCRIPTRES_* codes. commit() renames the uploaded file in place, so no
  // second copy of the code is needed on flash or in RAM.
  uint8_t commit(const char* name, const char* uploadPath, uint8_t& index);
  uint8_t remove(const char* name, uint8_t& index);

 private:
  int8_t findNormalized(const char* normalized) const;

  char _names[kMaxSavedScripts][kMaxScriptNameLen];
  uint8_t _count;
};

}  // namespace bytecode
}  // namespace vuesp

#endif
