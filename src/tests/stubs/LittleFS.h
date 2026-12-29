#ifndef STUBS_LITTLEFS_H
#define STUBS_LITTLEFS_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

// In-memory LittleFS replacement for host-side tests of src/config/ and
// src/runner/bytecode storage. The backing store is a path -> bytes map shared
// through globals below so the test can seed files, inject faults and observe
// writes and renames.
extern std::map<std::string, std::vector<uint8_t>> stubFsFiles;
extern std::set<std::string> stubFsDirs;
extern unsigned stubFsFailOpen;    // next N opens fail
extern unsigned stubFsFailReads;   // next N reads return 0 bytes
extern unsigned stubFsFailRename;  // next N renames fail
extern unsigned stubFsFailRemove;  // next N removes fail
extern unsigned stubFsRenameCalls;

// Bytes returned by File::read, for tests asserting what is touched.
inline unsigned& stubFsReadBytes() {
  static unsigned count = 0;
  return count;
}

namespace fs {

struct StubFileState {
  std::vector<uint8_t>* data;
  std::string path;
  size_t pos;
  size_t childIndex;
  bool writable;
  bool open;
  bool isDir;
};

class File {
 public:
  File() {}
  explicit File(const std::shared_ptr<StubFileState>& state) : _state(state) {}

  explicit operator bool() const { return _state && _state->open; }

  size_t read(uint8_t* dst, size_t count) {
    if (!*this || !_state->data) return 0;
    if (stubFsFailReads) {
      stubFsFailReads--;
      return 0;
    }
    const size_t available =
        _state->pos < _state->data->size() ? _state->data->size() - _state->pos : 0;
    const size_t got = count < available ? count : available;
    if (got > 0) memcpy(dst, _state->data->data() + _state->pos, got);
    _state->pos += got;
    stubFsReadBytes() += (unsigned)got;
    return got;
  }

  size_t write(const uint8_t* src, size_t count) {
    if (!*this || !_state->writable || !_state->data) return 0;
    if (_state->pos + count > _state->data->size()) {
      _state->data->resize(_state->pos + count);
    }
    memcpy(_state->data->data() + _state->pos, src, count);
    _state->pos += count;
    return count;
  }

  bool seek(size_t pos) {
    if (!*this || !_state->data || pos > _state->data->size()) return false;
    _state->pos = pos;
    return true;
  }

  size_t position() const { return *this ? _state->pos : 0; }
  size_t size() const {
    return *this && _state->data ? _state->data->size() : 0;
  }
  void close() {
    if (_state) _state->open = false;
  }

  const char* name() const { return *this ? _state->path.c_str() : ""; }
  bool isDirectory() const { return *this && _state->isDir; }

  // Direct children of a directory File, one per call, map order.
  File openNextFile() {
    if (!*this || !_state->isDir) return File();
    const std::string prefix = _state->path + "/";
    size_t index = 0;
    for (const auto& entry : stubFsFiles) {
      const std::string& child = entry.first;
      if (child.compare(0, prefix.size(), prefix) != 0) continue;
      if (child.find('/', prefix.size()) != std::string::npos) continue;
      if (index++ < _state->childIndex) continue;
      _state->childIndex = index;
      fs::StubFileState state = {const_cast<std::vector<uint8_t>*>(&entry.second),
                             child, 0, 0, false, true, false};
      return File(std::make_shared<fs::StubFileState>(state));
    }
    for (const auto& child : stubFsDirs) {
      if (child.compare(0, prefix.size(), prefix) != 0) continue;
      if (child.find('/', prefix.size()) != std::string::npos) continue;
      if (index++ < _state->childIndex) continue;
      _state->childIndex = index;
      fs::StubFileState state = {nullptr, child, 0, 0, false, true, true};
      return File(std::make_shared<fs::StubFileState>(state));
    }
    return File();
  }

 private:
  std::shared_ptr<StubFileState> _state;
};

}  // namespace fs

using fs::File;

class StubLittleFS {
 public:
  bool exists(const char* path) const {
    const std::string key(path);
    if (key == "/") return true;
    if (stubFsFiles.find(key) != stubFsFiles.end()) return true;
    if (stubFsDirs.find(key) != stubFsDirs.end()) return true;
    const std::string prefix = key + "/";
    for (const auto& entry : stubFsFiles) {
      if (entry.first.compare(0, prefix.size(), prefix) == 0) return true;
    }
    for (const auto& dir : stubFsDirs) {
      if (dir.compare(0, prefix.size(), prefix) == 0) return true;
    }
    return false;
  }

  bool mkdir(const char* path) {
    stubFsDirs.insert(path);
    return true;
  }

  bool remove(const char* path) {
    if (stubFsFailRemove) {
      stubFsFailRemove--;
      return false;
    }
    if (stubFsDirs.erase(path) > 0) return true;
    return stubFsFiles.erase(path) > 0;
  }

  bool rename(const char* from, const char* to) {
    stubFsRenameCalls++;
    if (stubFsFailRename) {
      stubFsFailRename--;
      return false;
    }
    std::map<std::string, std::vector<uint8_t>>::iterator it = stubFsFiles.find(from);
    if (it == stubFsFiles.end()) return false;
    stubFsFiles[to] = it->second;
    stubFsFiles.erase(it);
    return true;
  }

  File open(const char* path, const char* mode = "r") {
    if (stubFsFailOpen) {
      stubFsFailOpen--;
      return File();
    }
    const bool writable = mode && mode[0] == 'w';
    if (!writable && !exists(path)) return File();
    if (!writable && stubFsFiles.find(path) == stubFsFiles.end()) {
      fs::StubFileState state = {nullptr, path, 0, 0, false, true, true};
      return File(std::make_shared<fs::StubFileState>(state));
    }
    std::vector<uint8_t>& data = stubFsFiles[path];
    if (writable) data.clear();
    fs::StubFileState state = {&data, path, 0, 0, writable, true, false};
    return File(std::make_shared<fs::StubFileState>(state));
  }
};

extern StubLittleFS LittleFS;

#endif
