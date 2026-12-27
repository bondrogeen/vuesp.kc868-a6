#include "./sd_manager.h"

#include "../const/features.h"
#include "../files/storage.h"
#include "../utils/log.h"

// ESP8266: SD.h даёт extern SDClass SD поверх SDFS/SdFat. ESP32: SD + SPI.
#include <SD.h>
#if !defined(ESP8266)
#include <SPI.h>
#endif

#if VUESP_STORAGE_SD && VUESP_SD_MMC
#include <SD_MMC.h>
#endif

#if VUESP_STORAGE_SD

namespace {

bool mounted = false;

bool mount() {
  if (mounted) return true;
#if VUESP_SD_MMC
  SD_MMC.setPins((uint8_t)VUESP_SD_CLK, (uint8_t)VUESP_SD_CMD, (uint8_t)VUESP_SD_D0);
  mounted = SD_MMC.begin("/sdm", true, false, (uint32_t)VUESP_SD_FREQ * 1000);
#elif defined(ESP8266)
  mounted = SD.begin((uint8_t)VUESP_SD_CS, SD_SCK_MHZ(4));
#else
  mounted = SD.begin((uint8_t)VUESP_SD_CS, SPI, (uint32_t)VUESP_SD_FREQ * 1000);
#endif
#if VUESP_LOG_LEVEL >= 2
  VUESP_LOG(2, "[sd] mount %s: %s\n", VUESP_SD_MMC ? "mmc" : "spi", mounted ? "ok" : "failed");
#endif
  return mounted;
}

}  // namespace

#else

namespace {

bool mounted = false;

bool mount() {
  return false;
}

}  // namespace

#endif

void setupStorage() {
#if VUESP_STORAGE_SD
  mount();
#endif
}

bool sdReady() {
  return mounted;
}

fs::FS& sdFs() {
#if VUESP_SD_MMC
  return SD_MMC;
#elif defined(ESP8266)
  return SDFS;
#else
  return SD;
#endif
}

bool sdInfo(uint64_t& total, uint64_t& used) {
#if VUESP_STORAGE_SD
  if (!mount()) return false;

  total = 0;
  used = 0;
#if VUESP_SD_MMC
  total = SD_MMC.totalBytes();
  used = SD_MMC.usedBytes();
#elif defined(ESP8266)
  fs::FSInfo64 info;
  if (SDFS.info64(info) && info.usedBytes <= info.totalBytes) {
    total = info.totalBytes;
    used = info.usedBytes;
  } else {
    // freeClusterCount() fails on some cards; fall back to the directory walk.
    total = SD.size64();
    used = storage::dirSize(SDFS, "/");
  }
#else
  total = SD.totalBytes();
  used = SD.usedBytes();
#endif
  return true;
#else
  (void)total;
  (void)used;
  return false;
#endif
}

bool sdFormatSupported() {
#if defined(ESP8266) && VUESP_STORAGE_SD_FORMAT
  return true;
#else
  return false;
#endif
}

bool sdFormat(uint8_t fatType) {
#if defined(ESP8266) && VUESP_STORAGE_SD_FORMAT
  if (!mount()) return false;

  uint64_t total = 0;
  uint64_t used = 0;
  if (!sdInfo(total, used)) return false;

  // SdFat chooses FAT16 below 2 GiB and FAT32 at/above it; refuse a mismatched
  // request before touching the card.
  const bool wantsFat32 = total >= (uint64_t)0x400000 * 512;
  if ((fatType == 32) != wantsFat32) return false;

  SD.end();
  mounted = false;
  const bool ok = SDFS.format();
  total = 0;
  used = 0;
  mount();
#if VUESP_LOG_LEVEL >= 2
  VUESP_LOG(2, "[sd] format: %s\n", ok ? "ok" : "failed");
#endif
  return ok;
#else
  (void)fatType;
  return false;
#endif
}
