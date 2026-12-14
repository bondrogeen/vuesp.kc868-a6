#include "./sd_manager.h"

#include "../const/features.h"
#include "../files/storage.h"
#include "../utils/log.h"

#include <SD.h>
#include <SPI.h>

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
  return false;
}

bool sdFormat(uint8_t fatType) {
  (void)fatType;
  return false;
}
