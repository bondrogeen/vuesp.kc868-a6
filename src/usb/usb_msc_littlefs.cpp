#include "./usb_msc_littlefs.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "diskio_impl.h"
#include "ff.h"

#include "../files/storage.h"
#include "../utils/log.h"

namespace {

const size_t kTransferBufferSize = 1024;
const BYTE kFatAttrVolume = 0x08;

uint8_t* mscDisk = nullptr;
FATFS mscFs;
BYTE mscPdrv = 0xFF;
char mscDrive[4] = {0};
volatile bool mscReady = false;
volatile bool syncRequested = false;
SemaphoreHandle_t mscMutex = nullptr;
uint8_t transferBuffer[kTransferBufferSize];

struct FatEntry {
  String name;
  bool isDir;
  uint32_t size;
};

struct LfsEntry {
  String name;
  bool isDir;
};

void lockMsc() {
  if (mscMutex) xSemaphoreTakeRecursive(mscMutex, portMAX_DELAY);
}

void unlockMsc() {
  if (mscMutex) xSemaphoreGiveRecursive(mscMutex);
}

String baseName(const char* path) {
  if (!path) return String();
  const char* slash = strrchr(path, '/');
  return String(slash ? slash + 1 : path);
}

String joinPath(const String& dir, const String& name) {
  if (name.startsWith("/")) return name;
  if (!dir.length() || dir == "/") return String("/") + name;
  if (dir.endsWith("/")) return dir + name;
  return dir + "/" + name;
}

String fatPath(const String& lfsPath) {
  String path = lfsPath;
  if (!path.startsWith("/")) path = String("/") + path;
  return String(mscDrive) + path;
}

bool isMscRangeValid(uint32_t lba, uint32_t offset, uint32_t bufsize) {
  const uint32_t sectorSize = kUsbMscLittlefsSectorSize;
  if (!mscDisk || lba >= kUsbMscLittlefsSectors || offset >= sectorSize) return false;
  const uint64_t start = (uint64_t)lba * sectorSize + offset;
  const uint64_t end = start + bufsize;
  return end <= (uint64_t)kUsbMscLittlefsSectors * sectorSize;
}

DSTATUS ramDiskInitialize(BYTE pdrv) {
  return (pdrv == mscPdrv && mscDisk) ? 0 : STA_NOINIT;
}

DSTATUS ramDiskStatus(BYTE pdrv) {
  return (pdrv == mscPdrv && mscDisk) ? 0 : STA_NOINIT;
}

DRESULT ramDiskRead(BYTE pdrv, BYTE* buff, DWORD sector, UINT count) {
  if (pdrv != mscPdrv || !mscDisk || !buff) return RES_ERROR;
  if (count == 0) return RES_OK;
  if (sector >= kUsbMscLittlefsSectors || count > kUsbMscLittlefsSectors - sector) return RES_PARERR;
  const size_t bytes = (size_t)count * kUsbMscLittlefsSectorSize;
  const size_t offset = (size_t)sector * kUsbMscLittlefsSectorSize;
  lockMsc();
  memcpy(buff, mscDisk + offset, bytes);
  unlockMsc();
  return RES_OK;
}

DRESULT ramDiskWrite(BYTE pdrv, const BYTE* buff, DWORD sector, UINT count) {
  if (pdrv != mscPdrv || !mscDisk || !buff) return RES_ERROR;
  if (count == 0) return RES_OK;
  if (sector >= kUsbMscLittlefsSectors || count > kUsbMscLittlefsSectors - sector) return RES_PARERR;
  const size_t bytes = (size_t)count * kUsbMscLittlefsSectorSize;
  const size_t offset = (size_t)sector * kUsbMscLittlefsSectorSize;
  lockMsc();
  memcpy(mscDisk + offset, buff, bytes);
  unlockMsc();
  return RES_OK;
}

DRESULT ramDiskIoctl(BYTE pdrv, BYTE cmd, void* buff) {
  if (pdrv != mscPdrv || !mscDisk) return RES_NOTRDY;
  switch (cmd) {
    case CTRL_SYNC:
      return RES_OK;
    case GET_SECTOR_COUNT:
      if (!buff) return RES_PARERR;
      *(DWORD*)buff = kUsbMscLittlefsSectors;
      return RES_OK;
    case GET_SECTOR_SIZE:
      if (!buff) return RES_PARERR;
      *(WORD*)buff = kUsbMscLittlefsSectorSize;
      return RES_OK;
    case GET_BLOCK_SIZE:
      if (!buff) return RES_PARERR;
      *(DWORD*)buff = 1;
      return RES_OK;
    default:
      return RES_PARERR;
  }
}

void unregisterDrive() {
  if (mscPdrv != 0xFF) {
    f_mount(nullptr, mscDrive, 0);
    ff_diskio_register(mscPdrv, nullptr);
    mscPdrv = 0xFF;
  }
}

void releaseDisk() {
  mscReady = false;
  unregisterDrive();
  if (mscDisk) {
    heap_caps_free(mscDisk);
    mscDisk = nullptr;
  }
}

bool copyLittlefsFileToFat(const String& lfsPath) {
  File in = LittleFS.open(lfsPath, "r");
  if (!in || in.isDirectory()) {
    if (in) in.close();
    return false;
  }

  FIL* fil = (FIL*)malloc(sizeof(FIL));
  if (!fil) {
    in.close();
    return false;
  }

  FRESULT fr = f_open(fil, fatPath(lfsPath).c_str(), FA_WRITE | FA_CREATE_ALWAYS);
  if (fr != FR_OK) {
    VUESP_LOG(1, "[usb] msc fat open failed (%d): %s\n", (int)fr, lfsPath.c_str());
    free(fil);
    in.close();
    return false;
  }

  bool ok = true;
  while (in.available()) {
    const size_t got = in.read(transferBuffer, kTransferBufferSize);
    if (!got) break;
    UINT written = 0;
    fr = f_write(fil, transferBuffer, (UINT)got, &written);
    if (fr != FR_OK || written != got) {
      VUESP_LOG(1, "[usb] msc fat write failed (%d): %s\n", (int)fr, lfsPath.c_str());
      ok = false;
      break;
    }
    yield();
  }

  in.close();
  if (f_close(fil) != FR_OK) ok = false;
  free(fil);
  return ok;
}

bool copyLittlefsDirToFat(const String& lfsDir, uint32_t& copied, uint32_t& failed) {
  File dir = LittleFS.open(lfsDir, "r");
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    VUESP_LOG(1, "[usb] msc lfs dir open failed: %s\n", lfsDir.c_str());
    return false;
  }

  bool ok = true;
  File entry = dir.openNextFile();
  while (entry) {
    const String name = baseName(entry.name());
    const bool isDir = entry.isDirectory();
    entry.close();

    if (name.length()) {
      const String child = joinPath(lfsDir, name);
      const String target = fatPath(child);
      if (isDir) {
        const FRESULT fr = f_mkdir(target.c_str());
        if (fr != FR_OK && fr != FR_EXIST) {
          VUESP_LOG(1, "[usb] msc fat mkdir failed (%d): %s\n", (int)fr, child.c_str());
          failed++;
          ok = false;
        } else if (!copyLittlefsDirToFat(child, copied, failed)) {
          ok = false;
        }
      } else if (copyLittlefsFileToFat(child)) {
        copied++;
      } else {
        failed++;
        ok = false;
      }
      yield();
    }
    entry = dir.openNextFile();
  }
  dir.close();
  return ok;
}

bool readFatDirEntries(const String& lfsDir, std::vector<FatEntry>& entries) {
  FF_DIR* dir = (FF_DIR*)malloc(sizeof(FF_DIR));
  FILINFO* fno = (FILINFO*)malloc(sizeof(FILINFO));
  if (!dir || !fno) {
    free(dir);
    free(fno);
    return false;
  }

  const String target = fatPath(lfsDir);
  FRESULT fr = f_opendir(dir, target.c_str());
  if (fr != FR_OK) {
    VUESP_LOG(1, "[usb] msc fat opendir failed (%d): %s\n", (int)fr, target.c_str());
    free(dir);
    free(fno);
    return false;
  }

  bool ok = true;
  while (true) {
    fr = f_readdir(dir, fno);
    if (fr != FR_OK) {
      VUESP_LOG(1, "[usb] msc fat readdir failed (%d): %s\n", (int)fr, target.c_str());
      ok = false;
      break;
    }
    if (fno->fname[0] == 0) break;
    if (fno->fattrib & kFatAttrVolume) continue;

    const String name = baseName(fno->fname);
    if (!name.length() || name == "." || name == "..") continue;

    FatEntry entry;
    entry.name = name;
    entry.isDir = (fno->fattrib & AM_DIR) != 0;
    entry.size = (uint32_t)fno->fsize;
    entries.push_back(entry);
    yield();
  }

  f_closedir(dir);
  free(dir);
  free(fno);
  return ok;
}

bool pruneLittlefsDir(const String& lfsDir, const std::vector<FatEntry>& fatEntries,
                      uint32_t& removed, uint32_t& errors) {
  File dir = LittleFS.open(lfsDir, "r");
  if (!dir) return true;
  if (!dir.isDirectory()) {
    dir.close();
    return true;
  }

  std::vector<LfsEntry> lfsEntries;
  File entry = dir.openNextFile();
  while (entry) {
    LfsEntry item;
    item.name = baseName(entry.name());
    item.isDir = entry.isDirectory();
    entry.close();
    if (item.name.length()) lfsEntries.push_back(item);
    entry = dir.openNextFile();
  }
  dir.close();

  bool ok = true;
  for (const LfsEntry& item : lfsEntries) {
    bool found = false;
    for (const FatEntry& fatItem : fatEntries) {
      if (fatItem.name == item.name && fatItem.isDir == item.isDir) {
        found = true;
        break;
      }
    }
    if (found) continue;

    const String child = joinPath(lfsDir, item.name);
    const bool removedOk =
        item.isDir ? storage::removeTree(LittleFS, child) : LittleFS.remove(child);
    if (removedOk) {
      removed++;
    } else {
      errors++;
      ok = false;
      VUESP_LOG(1, "[usb] msc lfs remove failed: %s\n", child.c_str());
    }
    yield();
  }
  return ok;
}

bool fatFileMatchesLittlefs(const String& lfsPath, FIL* fil, uint32_t size) {
  File existing = LittleFS.open(lfsPath, "r");
  if (!existing || existing.isDirectory()) {
    if (existing) existing.close();
    return false;
  }
  if ((uint32_t)existing.size() != size) {
    existing.close();
    return false;
  }

  uint8_t lfsBuf[256];
  uint8_t fatBuf[256];
  bool same = true;
  uint32_t remaining = size;
  while (remaining > 0) {
    const UINT chunk = remaining > sizeof(fatBuf) ? sizeof(fatBuf) : remaining;
    UINT readBytes = 0;
    const FRESULT fr = f_read(fil, fatBuf, chunk, &readBytes);
    if (fr != FR_OK || readBytes != chunk) {
      same = false;
      break;
    }
    const size_t got = existing.read(lfsBuf, chunk);
    if (got != chunk || memcmp(lfsBuf, fatBuf, chunk) != 0) {
      same = false;
      break;
    }
    remaining -= chunk;
    yield();
  }
  existing.close();
  return same;
}

bool copyFatFileToLittlefs(const String& lfsPath, const String& fatFile, uint32_t size) {
  FIL* fil = (FIL*)malloc(sizeof(FIL));
  if (!fil) return false;

  FRESULT fr = f_open(fil, fatFile.c_str(), FA_READ);
  if (fr != FR_OK) {
    VUESP_LOG(1, "[usb] msc fat file open failed (%d): %s\n", (int)fr, lfsPath.c_str());
    free(fil);
    return false;
  }

  if (fatFileMatchesLittlefs(lfsPath, fil, size)) {
    f_close(fil);
    free(fil);
    return true;
  }

  fr = f_lseek(fil, 0);
  if (fr != FR_OK) {
    VUESP_LOG(1, "[usb] msc fat seek failed (%d): %s\n", (int)fr, lfsPath.c_str());
    f_close(fil);
    free(fil);
    return false;
  }

  File out = LittleFS.open(lfsPath, "w");
  if (!out) {
    VUESP_LOG(1, "[usb] msc lfs write open failed: %s\n", lfsPath.c_str());
    f_close(fil);
    free(fil);
    return false;
  }

  bool ok = true;
  while (true) {
    UINT readBytes = 0;
    fr = f_read(fil, transferBuffer, kTransferBufferSize, &readBytes);
    if (fr != FR_OK) {
      VUESP_LOG(1, "[usb] msc fat read failed (%d): %s\n", (int)fr, lfsPath.c_str());
      ok = false;
      break;
    }
    if (readBytes == 0) break;
    const size_t written = out.write(transferBuffer, readBytes);
    if (written != readBytes) {
      VUESP_LOG(1, "[usb] msc lfs write failed: %s\n", lfsPath.c_str());
      ok = false;
      break;
    }
    yield();
  }

  out.close();
  if (f_close(fil) != FR_OK) ok = false;
  free(fil);
  return ok;
}

bool syncFatDirToLittlefs(const String& lfsDir, uint32_t& synced, uint32_t& removed,
                          uint32_t& errors) {
  std::vector<FatEntry> entries;
  if (!readFatDirEntries(lfsDir, entries)) return false;

  bool ok = pruneLittlefsDir(lfsDir, entries, removed, errors);
  if (lfsDir != "/" && !LittleFS.exists(lfsDir)) {
    if (!LittleFS.mkdir(lfsDir)) {
      VUESP_LOG(1, "[usb] msc lfs mkdir failed: %s\n", lfsDir.c_str());
      errors++;
      return false;
    }
  }

  for (const FatEntry& entry : entries) {
    const String child = joinPath(lfsDir, entry.name);
    if (entry.isDir) {
      if (!LittleFS.exists(child) && !LittleFS.mkdir(child)) {
        VUESP_LOG(1, "[usb] msc lfs mkdir failed: %s\n", child.c_str());
        errors++;
        ok = false;
        continue;
      }
      if (!syncFatDirToLittlefs(child, synced, removed, errors)) ok = false;
    } else if (copyFatFileToLittlefs(child, fatPath(child), entry.size)) {
      synced++;
    } else {
      errors++;
      ok = false;
    }
    yield();
  }
  return ok;
}

}  // namespace

bool usbMscLittlefsInit() {
  if (mscReady) return true;
  if (!psramFound()) {
    VUESP_LOG(1, "[usb] msc littlefs: PSRAM not found\n");
    return false;
  }
  if (!mscMutex) {
    mscMutex = xSemaphoreCreateRecursiveMutex();
    if (!mscMutex) {
      VUESP_LOG(1, "[usb] msc littlefs: mutex allocation failed\n");
      return false;
    }
  }

  const size_t diskSize = (size_t)kUsbMscLittlefsSectors * kUsbMscLittlefsSectorSize;
  mscDisk = (uint8_t*)heap_caps_malloc(diskSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!mscDisk) {
    VUESP_LOG(1, "[usb] msc littlefs: PSRAM allocation failed (%u bytes)\n", (unsigned)diskSize);
    return false;
  }
  memset(mscDisk, 0, diskSize);

  BYTE pdrv = 0xFF;
  if (ff_diskio_get_drive(&pdrv) != ESP_OK || pdrv == 0xFF || pdrv >= FF_VOLUMES) {
    VUESP_LOG(1, "[usb] msc littlefs: no diskio drive available\n");
    releaseDisk();
    return false;
  }
  mscPdrv = pdrv;
  snprintf(mscDrive, sizeof(mscDrive), "%u:", (unsigned)pdrv);

  static const ff_diskio_impl_t diskImpl = {
      &ramDiskInitialize,
      &ramDiskStatus,
      &ramDiskRead,
      &ramDiskWrite,
      &ramDiskIoctl,
  };
  ff_diskio_register(mscPdrv, &diskImpl);

  void* work = malloc(FF_MAX_SS);
  if (!work) {
    VUESP_LOG(1, "[usb] msc littlefs: work buffer allocation failed\n");
    releaseDisk();
    return false;
  }
  FRESULT fr = f_mkfs(mscDrive, FM_FAT, 0, work, FF_MAX_SS);
  free(work);
  if (fr != FR_OK) {
    VUESP_LOG(1, "[usb] msc littlefs: f_mkfs failed (%d)\n", (int)fr);
    releaseDisk();
    return false;
  }

  fr = f_mount(&mscFs, mscDrive, 1);
  if (fr != FR_OK) {
    VUESP_LOG(1, "[usb] msc littlefs: f_mount failed (%d)\n", (int)fr);
    releaseDisk();
    return false;
  }

  uint32_t copied = 0;
  uint32_t failed = 0;
  if (!copyLittlefsDirToFat("/", copied, failed)) {
    VUESP_LOG(1, "[usb] msc littlefs: initial copy errors (copied=%u failed=%u)\n", (unsigned)copied,
              (unsigned)failed);
  }

  mscReady = true;
  VUESP_LOG(2, "[usb] msc littlefs: ready drive=%s files=%u failed=%u\n", mscDrive,
            (unsigned)copied, (unsigned)failed);
  return true;
}

bool usbMscLittlefsReady() {
  return mscReady && mscDisk != nullptr;
}

bool usbMscLittlefsSync() {
  if (!mscReady || !mscDisk) return false;

  lockMsc();
  syncRequested = false;

  FRESULT fr = f_mount(&mscFs, mscDrive, 1);
  if (fr != FR_OK) {
    VUESP_LOG(1, "[usb] msc littlefs: remount failed (%d)\n", (int)fr);
    unlockMsc();
    return false;
  }

  uint32_t synced = 0;
  uint32_t removed = 0;
  uint32_t errors = 0;
  const bool ok = syncFatDirToLittlefs("/", synced, removed, errors);
  if (!ok || errors) {
    VUESP_LOG(1, "[usb] msc littlefs sync errors: synced=%u removed=%u errors=%u\n",
              (unsigned)synced, (unsigned)removed, (unsigned)errors);
  } else {
    VUESP_LOG(2, "[usb] msc littlefs sync ok: synced=%u removed=%u\n", (unsigned)synced,
              (unsigned)removed);
  }

  unlockMsc();
  return ok;
}

void usbMscLittlefsLoop() {
  if (!syncRequested || !mscReady) return;
  usbMscLittlefsSync();
}

void usbMscLittlefsRequestSync() {
  syncRequested = true;
}

int32_t usbMscLittlefsRead(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize) {
  if (!buffer || !isMscRangeValid(lba, offset, bufsize)) return -1;
  const uint64_t start = (uint64_t)lba * kUsbMscLittlefsSectorSize + offset;
  lockMsc();
  memcpy(buffer, mscDisk + start, bufsize);
  unlockMsc();
  return (int32_t)bufsize;
}

int32_t usbMscLittlefsWrite(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize) {
  if (!buffer || !isMscRangeValid(lba, offset, bufsize)) return -1;
  const uint64_t start = (uint64_t)lba * kUsbMscLittlefsSectorSize + offset;
  lockMsc();
  memcpy(mscDisk + start, buffer, bufsize);
  unlockMsc();
  return (int32_t)bufsize;
}

bool usbMscLittlefsOnStartStop(uint8_t powerCondition, bool start, bool loadEject) {
  (void)powerCondition;
  (void)loadEject;
  // Start=false is stop/eject. Start=true with load_eject is the host loading
  // the medium on mount and must not trigger a sync.
  if (!start) usbMscLittlefsRequestSync();
  return true;
}
