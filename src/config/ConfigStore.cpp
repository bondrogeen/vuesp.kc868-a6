#include "./ConfigStore.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <stdio.h>
#include <string.h>

#include "./ConfigFormat.h"
#include "../const/define.h"
#include "../utils/log.h"

ConfigStore configStore;

static const char CONFIG_BAD_PATH[] = "/tmp/config.bad";

// Reads exactly `size` bytes, optionally copies them to `dst` and/or writes
// them to `out`, and updates the CRC. No large buffer is allocated.
static bool copyBytes(File& in, File* out, void* dst, size_t capacity, size_t size,
                      uint32_t* crcOut) {
  uint8_t buffer[64];
  size_t copied = 0;
  size_t remaining = size;
  uint32_t crc = storeCrc32Begin();

  while (remaining > 0) {
    const size_t chunk = remaining > sizeof(buffer) ? sizeof(buffer) : remaining;
    const size_t got = in.read(buffer, chunk);
    if (got != chunk) return false;

    crc = storeCrc32Update(crc, buffer, chunk);

    if (out) {
      if (out->write(buffer, chunk) != chunk) return false;
    }

    if (dst && copied < capacity) {
      size_t toCopy = chunk;
      if (toCopy > capacity - copied) toCopy = capacity - copied;
      memcpy((uint8_t*)dst + copied, buffer, toCopy);
      copied += toCopy;
    }

    remaining -= chunk;
  }

  if (crcOut) *crcOut = storeCrc32End(crc);
  return true;
}

// Walks the records of an already opened store file. The visitor receives the
// raw record header and its payload size and returns true to skip the payload
// and continue, or false to stop right after the header (so the caller can
// read the payload itself). A short header is Corrupt when the file is too
// small for it and IoError when the bytes exist but cannot be read.
template <typename Fn>
static TConfigStatus forEachRecord(File& file, uint16_t recordCount, Fn visitor) {
  for (uint16_t i = 0; i < recordCount; i++) {
    uint8_t header[kStoreRecordHeaderSize];
    const size_t headerPos = file.position();
    const size_t fileSize = file.size();
    if (headerPos > fileSize || fileSize - headerPos < sizeof(header)) {
      return TConfigStatus::Corrupt;
    }
    if (file.read(header, sizeof(header)) != sizeof(header)) {
      return TConfigStatus::IoError;
    }

    const uint16_t size = parseRecordHeader(header).size;
    if (!visitor(header, size)) return TConfigStatus::Ok;

    const size_t position = file.position();
    if (position > fileSize || size > fileSize - position) {
      return TConfigStatus::Corrupt;
    }
    if (!file.seek(position + size)) return TConfigStatus::IoError;
  }
  return TConfigStatus::Ok;
}

TConfigStatus ConfigStore::loadFileState() {
  if (!LittleFS.exists(_path)) {
    _state = TConfigStoreState::Empty;
    return TConfigStatus::NotFound;
  }

  File file = LittleFS.open(_path, "r");
  if (!file) {
    _state = TConfigStoreState::IoError;
    return TConfigStatus::IoError;
  }

  uint16_t recordCount = 0;
  uint32_t payloadSize = 0;
  TConfigStatus status = readHeader(file, &recordCount, &payloadSize);
  if (status == TConfigStatus::Ok) {
    status = validateRecords(file, recordCount, payloadSize);
  }
  file.close();

  if (status == TConfigStatus::IoError) {
    _state = TConfigStoreState::IoError;
    return TConfigStatus::IoError;
  }

  if (status != TConfigStatus::Ok) {
    _state = TConfigStoreState::Corrupt;
    return TConfigStatus::Corrupt;
  }

  _state = TConfigStoreState::Ready;
  return TConfigStatus::Ok;
}

bool ConfigStore::begin(const char* path) {
  strncpy(_path, path, sizeof(_path) - 1);
  _path[sizeof(_path) - 1] = '\0';
  snprintf(_tmpPath, sizeof(_tmpPath), "%s.tmp", _path);

  _state = TConfigStoreState::Empty;
  _dirty = false;
  _lastFlush = 0;
  _pendingCount = 0;
  _arenaUsed = 0;

  if (!LittleFS.exists("/tmp")) LittleFS.mkdir("/tmp");
  LittleFS.remove(_tmpPath);

  const TConfigStatus status = loadFileState();
  if (status == TConfigStatus::IoError) return false;

  if (status == TConfigStatus::Corrupt) {
#if CONFIG_STORE_KEEP_BAD
    LittleFS.remove(CONFIG_BAD_PATH);
    if (LittleFS.rename(_path, CONFIG_BAD_PATH)) {
      _state = TConfigStoreState::Empty;
      return true;
    }
#endif
    return true;
  }

  return true;
}

TConfigStatus ConfigStore::readHeader(File& file, uint16_t* recordCount,
                                      uint32_t* payloadSize) {
  uint8_t header[kStoreHeaderSize];
  if (!file.seek(0)) return TConfigStatus::IoError;

  const size_t fileSize = file.size();
  if (fileSize < kStoreHeaderSize) return TConfigStatus::Corrupt;
  if (file.read(header, sizeof(header)) != sizeof(header)) return TConfigStatus::IoError;

  const IStoreHeader parsed = parseStoreHeader(header);
  if (!parsed.magicOk) return TConfigStatus::Corrupt;
  if (parsed.format != CONFIG_STORE_FORMAT_VERSION) return TConfigStatus::Corrupt;
  if (!parsed.crcOk) return TConfigStatus::Corrupt;
  if (parsed.payloadSize > fileSize - kStoreHeaderSize) return TConfigStatus::Corrupt;

  *recordCount = parsed.recordCount;
  *payloadSize = parsed.payloadSize;
  return TConfigStatus::Ok;
}

TConfigStatus ConfigStore::validateRecords(File& file, uint16_t recordCount,
                                            uint32_t payloadSize) {
  uint32_t sum = 0;

  for (uint16_t i = 0; i < recordCount; i++) {
    uint8_t header[kStoreRecordHeaderSize];
    const size_t headerPos = file.position();
    const size_t fileSize = file.size();
    if (headerPos > fileSize || fileSize - headerPos < sizeof(header)) {
      return TConfigStatus::Corrupt;
    }
    if (file.read(header, sizeof(header)) != sizeof(header)) {
      return TConfigStatus::IoError;
    }

    const uint16_t size = parseRecordHeader(header).size;
    const size_t position = file.position();
    if (position > fileSize || size > fileSize - position) {
      return TConfigStatus::Corrupt;
    }
    if (!file.seek(position + size)) return TConfigStatus::IoError;

    sum += kStoreRecordHeaderSize + size;
  }

  return sum == payloadSize ? TConfigStatus::Ok : TConfigStatus::Corrupt;
}

ConfigStore::Pending* ConfigStore::findPending(const char* key) {
  for (uint8_t i = 0; i < _pendingCount; i++) {
    if (strncmp(_pending[i].key, key, kStoreRecordKeyLen) == 0) return &_pending[i];
  }
  return nullptr;
}

TConfigStatus ConfigStore::read(const char* key, void* data, size_t capacity,
                                uint16_t version, size_t* actual) {
  if (actual) *actual = 0;
  if (_state == TConfigStoreState::Empty) return TConfigStatus::NotFound;
  if (_state == TConfigStoreState::Corrupt) return TConfigStatus::Corrupt;
  if (_state == TConfigStoreState::IoError) {
    const TConfigStatus status = loadFileState();
    if (status == TConfigStatus::IoError) return TConfigStatus::IoError;
    if (status == TConfigStatus::NotFound) return TConfigStatus::NotFound;
    if (status == TConfigStatus::Corrupt) return TConfigStatus::Corrupt;
  }

  File file = LittleFS.open(_path, "r");
  if (!file) return TConfigStatus::IoError;

  uint16_t recordCount = 0;
  uint32_t payloadSize = 0;
  const TConfigStatus headerStatus = readHeader(file, &recordCount, &payloadSize);
  if (headerStatus != TConfigStatus::Ok) {
    file.close();
    return headerStatus;
  }

  TConfigStatus status = TConfigStatus::NotFound;
  const TConfigStatus walkStatus =
      forEachRecord(file, recordCount, [&](const uint8_t* header, uint16_t size) {
        const IStoreRecordHeader record = parseRecordHeader(header);
        if (strncmp(record.key, key, kStoreRecordKeyLen) != 0) return true;

        if (record.version != version) {
          status = TConfigStatus::VersionMismatch;
          return false;
        }
        if (size > capacity) {
          status = TConfigStatus::TooLarge;
          return false;
        }

        const size_t dataPos = file.position();
        uint32_t crc = 0;
        if (!copyBytes(file, nullptr, data, capacity, size, &crc)) {
          const size_t fileSize = file.size();
          status = (dataPos > fileSize || size > fileSize - dataPos)
                       ? TConfigStatus::Corrupt
                       : TConfigStatus::IoError;
          return false;
        }
        if (crc != record.crc) {
          status = TConfigStatus::Corrupt;
          return false;
        }

        if (actual) *actual = size;
        status = TConfigStatus::Ok;
        return false;
      });

  file.close();
  return walkStatus == TConfigStatus::Ok ? status : walkStatus;
}

TConfigStatus ConfigStore::write(const char* key, const void* data, size_t size,
                                 uint16_t version) {
  if (!key || strlen(key) >= kStoreRecordKeyLen) return TConfigStatus::Invalid;
  if (size > 0xFFFF) return TConfigStatus::TooLarge;
  if (size > 0 && !data) return TConfigStatus::Invalid;

  Pending* pending = findPending(key);
  const bool tail = pending && !pending->remove && pending->offset + pending->size == _arenaUsed;
  const bool reuse = tail || (pending && !pending->remove && size <= pending->size);
  const uint16_t offset = reuse ? pending->offset : _arenaUsed;
  if (size > (size_t)(CONFIG_STORE_ARENA_SIZE - offset)) return TConfigStatus::NoSpace;
  if (!pending) {
    if (_pendingCount >= CONFIG_STORE_MAX_PENDING) return TConfigStatus::NoSpace;
    pending = &_pending[_pendingCount++];
    memset(pending, 0, sizeof(*pending));
    strncpy(pending->key, key, kStoreRecordKeyLen - 1);
  }
  if (size > 0) memcpy(_arena + offset, data, size);
  if (!reuse || tail) _arenaUsed = (uint16_t)(offset + size);

  pending->offset = size ? offset : 0;
  pending->size = (uint16_t)size;
  pending->version = version;
  pending->remove = false;
  pending->handled = false;
  _dirty = true;
  return TConfigStatus::Ok;
}

TConfigStatus ConfigStore::remove(const char* key) {
  if (!key || strlen(key) >= kStoreRecordKeyLen) return TConfigStatus::Invalid;

  Pending* pending = findPending(key);
  if (!pending) {
    if (_pendingCount >= CONFIG_STORE_MAX_PENDING) return TConfigStatus::NoSpace;
    pending = &_pending[_pendingCount++];
    memset(pending, 0, sizeof(*pending));
    strncpy(pending->key, key, kStoreRecordKeyLen - 1);
  }

  pending->offset = 0;
  pending->size = 0;
  pending->version = 0;
  pending->remove = true;
  pending->handled = false;
  _dirty = true;
  return TConfigStatus::Ok;
}

bool ConfigStore::exists(const char* key) {
  if (_state != TConfigStoreState::Ready) return false;

  File file = LittleFS.open(_path, "r");
  if (!file) return false;

  uint16_t recordCount = 0;
  uint32_t payloadSize = 0;
  if (readHeader(file, &recordCount, &payloadSize) != TConfigStatus::Ok) {
    file.close();
    return false;
  }

  bool found = false;
  const TConfigStatus walkStatus =
      forEachRecord(file, recordCount, [&](const uint8_t* header, uint16_t) {
        if (strncmp(parseRecordHeader(header).key, key, kStoreRecordKeyLen) != 0) return true;
        found = true;
        return false;
      });

  file.close();
  return walkStatus == TConfigStatus::Ok && found;
}

bool ConfigStore::writeRecord(File& file, const char* key, const void* data, size_t size,
                              uint16_t version) {
  if (size > 0xFFFF) return false;

  uint8_t header[kStoreRecordHeaderSize];
  buildRecordHeader(header, key, version, (uint16_t)size,
                    storeCrc32((const uint8_t*)data, size));

  if (file.write(header, sizeof(header)) != sizeof(header)) return false;
  if (size > 0 && file.write((const uint8_t*)data, size) != size) return false;
  return true;
}

TConfigStatus ConfigStore::flush() {
  if (!_dirty) return TConfigStatus::Ok;

  const uint32_t now = millis();
  if (_lastFlush != 0 &&
      (uint32_t)(now - _lastFlush) < CONFIG_STORE_MIN_FLUSH_INTERVAL_MS) {
    return TConfigStatus::Deferred;
  }
  _lastFlush = now;

  // Never replace a file that exists but could not be read yet. Retry the
  // read; only a confirmed corrupt or missing file may be rewritten.
  if (_state == TConfigStoreState::IoError) {
    const TConfigStatus status = loadFileState();
    if (status == TConfigStatus::IoError) return TConfigStatus::IoError;
  }

  bool hasWrite = false;
  for (uint8_t i = 0; i < _pendingCount; i++) {
    if (!_pending[i].remove) hasWrite = true;
    _pending[i].handled = false;
  }

  // Only removals and no readable file yet: nothing to create.
  if (_state != TConfigStoreState::Ready && !hasWrite) {
    _dirty = false;
    _pendingCount = 0;
    _arenaUsed = 0;
    return TConfigStatus::Ok;
  }

  File oldFile;
  const bool oldValid = _state == TConfigStoreState::Ready;
  if (oldValid) {
    oldFile = LittleFS.open(_path, "r");
    if (!oldFile) return TConfigStatus::IoError;
  }

  uint16_t oldCount = 0;
  uint32_t oldPayload = 0;
  if (oldValid) {
    const TConfigStatus headerStatus = readHeader(oldFile, &oldCount, &oldPayload);
    if (headerStatus != TConfigStatus::Ok) {
      oldFile.close();
      return headerStatus;
    }
  }

  LittleFS.remove(_tmpPath);
  File out = LittleFS.open(_tmpPath, "w");
  if (!out) {
    if (oldValid) oldFile.close();
    return TConfigStatus::IoError;
  }

  uint8_t zeroHeader[kStoreHeaderSize];
  memset(zeroHeader, 0, sizeof(zeroHeader));
  if (out.write(zeroHeader, sizeof(zeroHeader)) != sizeof(zeroHeader)) {
    out.close();
    if (oldValid) oldFile.close();
    LittleFS.remove(_tmpPath);
    return TConfigStatus::IoError;
  }

  uint16_t recordCount = 0;
  uint32_t payloadSize = 0;

  if (oldValid) {
    for (uint16_t i = 0; i < oldCount; i++) {
      uint8_t header[kStoreRecordHeaderSize];
      const size_t headerPos = oldFile.position();
      const size_t fileSize = oldFile.size();
      if (headerPos > fileSize || fileSize - headerPos < sizeof(header)) {
        oldFile.close();
        out.close();
        LittleFS.remove(_tmpPath);
        return TConfigStatus::Corrupt;
      }
      if (oldFile.read(header, sizeof(header)) != sizeof(header)) {
        oldFile.close();
        out.close();
        LittleFS.remove(_tmpPath);
        return TConfigStatus::IoError;
      }

      const IStoreRecordHeader record = parseRecordHeader(header);
      const char* key = record.key;
      const uint16_t size = record.size;
      const size_t dataPosition = oldFile.position();
      if (dataPosition > fileSize || size > fileSize - dataPosition) {
        oldFile.close();
        out.close();
        LittleFS.remove(_tmpPath);
        return TConfigStatus::Corrupt;
      }
      Pending* pending = findPending(key);

      if (pending) {
        pending->handled = true;
        if (!pending->remove) {
          if (pending->offset > _arenaUsed ||
              pending->offset + pending->size > _arenaUsed) {
            oldFile.close();
            out.close();
            LittleFS.remove(_tmpPath);
            return TConfigStatus::Corrupt;
          }
          if (!writeRecord(out, pending->key, _arena + pending->offset, pending->size,
                           pending->version)) {
            oldFile.close();
            out.close();
            LittleFS.remove(_tmpPath);
            return TConfigStatus::IoError;
          }
          recordCount++;
          payloadSize += kStoreRecordHeaderSize + pending->size;
        }
        if (!oldFile.seek(dataPosition + size)) {
          oldFile.close();
          out.close();
          LittleFS.remove(_tmpPath);
          return TConfigStatus::IoError;
        }
        continue;
      }

      uint32_t crc = 0;
      if (!copyBytes(oldFile, nullptr, nullptr, 0, size, &crc)) {
        oldFile.close();
        out.close();
        LittleFS.remove(_tmpPath);
        return TConfigStatus::IoError;
      }

      if (crc != record.crc) {
#if VUESP_LOG_LEVEL >= 1
        VUESP_LOG(1, "[config] drop corrupt record %.12s\n", key);
#endif
        continue;
      }

      if (!oldFile.seek(dataPosition)) {
        oldFile.close();
        out.close();
        LittleFS.remove(_tmpPath);
        return TConfigStatus::IoError;
      }

      if (out.write(header, sizeof(header)) != sizeof(header)) {
        oldFile.close();
        out.close();
        LittleFS.remove(_tmpPath);
        return TConfigStatus::IoError;
      }

      if (!copyBytes(oldFile, &out, nullptr, 0, size, nullptr)) {
        oldFile.close();
        out.close();
        LittleFS.remove(_tmpPath);
        return TConfigStatus::IoError;
      }

      recordCount++;
      payloadSize += kStoreRecordHeaderSize + size;
    }

    oldFile.close();
  }

  for (uint8_t i = 0; i < _pendingCount; i++) {
    Pending& pending = _pending[i];
    if (pending.handled || pending.remove) continue;
    if (pending.offset > _arenaUsed ||
        pending.offset + pending.size > _arenaUsed) {
      out.close();
      LittleFS.remove(_tmpPath);
      return TConfigStatus::Corrupt;
    }
    if (!writeRecord(out, pending.key, _arena + pending.offset, pending.size,
                     pending.version)) {
      out.close();
      LittleFS.remove(_tmpPath);
      return TConfigStatus::IoError;
    }
    recordCount++;
    payloadSize += kStoreRecordHeaderSize + pending.size;
  }

  // Only removals on a fresh store: do not create an empty file.
  if (!oldValid && recordCount == 0) {
    out.close();
    LittleFS.remove(_tmpPath);
    _dirty = false;
    _pendingCount = 0;
    _arenaUsed = 0;
    return TConfigStatus::Ok;
  }

  uint8_t header[kStoreHeaderSize];
  buildStoreHeader(header, CONFIG_STORE_FORMAT_VERSION, recordCount, payloadSize);

  if (!out.seek(0) || out.write(header, sizeof(header)) != sizeof(header)) {
    out.close();
    LittleFS.remove(_tmpPath);
    return TConfigStatus::IoError;
  }

  out.close();

  if (!LittleFS.rename(_tmpPath, _path)) {
    LittleFS.remove(_tmpPath);
    return TConfigStatus::IoError;
  }

  _state = TConfigStoreState::Ready;
  _dirty = false;
  _pendingCount = 0;
  _arenaUsed = 0;
  return TConfigStatus::Ok;
}
