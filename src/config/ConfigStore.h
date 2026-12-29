#ifndef CONFIG_STORE_H
#define CONFIG_STORE_H

#include <stddef.h>
#include <stdint.h>

#include "./ConfigFormat.h"

#define CONFIG_STORE_PATH "/tmp/config.bin"

#define CONFIG_STORE_FORMAT_VERSION 1
#define CONFIG_DEVICE_VERSION 2
#define CONFIG_PORTS_VERSION 5
#define CONFIG_MODBUS_VERSION 6
#define CONFIG_SERIAL_VERSION 2
#define CONFIG_I2C_VERSION 1
#define CONFIG_USB_VERSION 1

// The binary store layout (header offsets, record offsets, CRC-32) lives in
// ConfigFormat.h; the file is a contract fixed by CONFIG_STORE_FORMAT_VERSION.

#ifndef CONFIG_STORE_MAX_PENDING
#define CONFIG_STORE_MAX_PENDING 5
#endif

// Fixed arena for data copied by write(); no heap, no lifetime requirements.
// ESP32 boards store the full ports table (up to 33 pins x 13-byte PortConfig)
// plus other pending records; ESP8266's table has 12 entries (9 regular + 3 fixed).
#ifndef CONFIG_STORE_ARENA_SIZE
#if defined(ESP8266)
#define CONFIG_STORE_ARENA_SIZE 320
#else
#define CONFIG_STORE_ARENA_SIZE 1280
#endif
#endif

// Do not write the config file more often than this.
#ifndef CONFIG_STORE_MIN_FLUSH_INTERVAL_MS
#define CONFIG_STORE_MIN_FLUSH_INTERVAL_MS 1000
#endif

// During testing a corrupt file is kept as /tmp/config.bad; disable for release.
#ifndef CONFIG_STORE_KEEP_BAD
#define CONFIG_STORE_KEEP_BAD 0
#endif

enum class TConfigStatus : uint8_t {
  Ok = 0,
  NotFound,
  VersionMismatch,
  TooLarge,
  Corrupt,
  IoError,
  Invalid,
  NoSpace,
  Deferred
};

enum class TConfigStoreState : uint8_t {
  Empty = 0,
  Ready,
  Corrupt,
  IoError
};

namespace fs {
class File;
}

class ConfigStore {
 public:
  bool begin(const char* path = CONFIG_STORE_PATH);

  TConfigStatus read(const char* key, void* data, size_t capacity, uint16_t version,
                     size_t* actual = nullptr);
  TConfigStatus write(const char* key, const void* data, size_t size, uint16_t version);
  TConfigStatus remove(const char* key);
  bool exists(const char* key);

  TConfigStatus flush();
  bool dirty() const { return _dirty; }
  TConfigStoreState state() const { return _state; }

 private:
  struct Pending {
    char key[kStoreRecordKeyLen];
    uint16_t offset;
    uint16_t size;
    uint16_t version;
    bool remove;
    bool handled;
  };

  char _path[24];
  char _tmpPath[28];
  TConfigStoreState _state;
  bool _dirty;
  uint32_t _lastFlush;
  uint8_t _pendingCount;
  Pending _pending[CONFIG_STORE_MAX_PENDING];
  uint8_t _arena[CONFIG_STORE_ARENA_SIZE];
  uint16_t _arenaUsed;

  Pending* findPending(const char* key);
  // Re-reads the store file and updates _state to Empty, Ready, Corrupt or
  // IoError. Returns NotFound for Empty, Ok for Ready, Corrupt for Corrupt and
  // IoError for IoError.
  TConfigStatus loadFileState();
  TConfigStatus readHeader(fs::File& file, uint16_t* recordCount, uint32_t* payloadSize);
  TConfigStatus validateRecords(fs::File& file, uint16_t recordCount, uint32_t payloadSize);
  bool writeRecord(fs::File& file, const char* key, const void* data, size_t size,
                   uint16_t version);
};

extern ConfigStore configStore;

#endif
