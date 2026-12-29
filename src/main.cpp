#include "./config/ConfigStore.h"
#include "./const/features.h"
#include "./diag/bootlog.h"
#include "./diag/diag.h"
#include "./device/device.h"
#include "./files/files.h"
#include "./gpio/gpio.h"
#include "./generated/moduleLifecycle.h"
#include "./init/init.h"
#include "./setup/serialSetup.h"
#include "./system/RestartService.h"
#include "./tasks/tasks.h"
#include "./utils/log.h"
#include "./utils/uptime.h"
#include "./webserver/webserver.h"

#if defined(ESP8266)
uint32_t id = ESP.getChipId();
#elif defined(ESP32)
uint32_t id = (uint32_t)(ESP.getEfuseMac() >> 24);
#endif

uint32_t now;
uint32_t lastTimeMain;

uint8_t isSetup = false;
uint8_t isInit = false;
uint8_t isFirst = false;

void setup() {
  Serial.begin(115200);
  bootLog();
  diagInit();
  initFS();
  initEEprom();
}

void setupFirst() {
  configStore.begin();
  moduleFirstSetupBeforeDevice();
  setupFirstDevice();
  setupFirstGPIO();
  moduleFirstSetup();
}

void setupDelay() {
  infoFS.id = id;
  infoFS.board = DEF_BOARD;
  strncpy(infoFS.name, DEF_DEVICE_NAME, sizeof(infoFS.name) - 1);
  infoFS.name[sizeof(infoFS.name) - 1] = 0;

  getInfo(&infoFS);
  loadConfig(settings, id);
  initWiFi();
  initEthernet();
  setupGPIO();
  moduleSetupBeforeDevice();
  setupDevice();
  moduleSetup();
  setupServer();
  moduleSetupAfterServer();
}

void loop() {
  diagLoopBegin();
  now = millis();
  if (!isFirst) {
    setupFirst();
    isFirst = true;
  }

  if (!isSetup && now > 100) {
    setupDelay();
    isSetup = true;
  }

  if (isSetup) {
    moduleLoopBeforeServer(now);
    loopServer(now);
    loopTask(now);
    loopGPIO(now);
    loopDevice(now);
    moduleLoop(now);
    loopWiFi(now);
    moduleLoopAfterWifi(now);
    loopSerialSetup();
    loopRestart(now);
  }

  if (configStore.dirty()) {
    const TConfigStatus status = configStore.flush();
    if (status != TConfigStatus::Ok && status != TConfigStatus::Deferred) {
#if VUESP_LOG_LEVEL >= 1
      VUESP_LOG(1, "[config] flush: %d\n", (int)status);
#endif
    }
  }

  const uint32_t steps = elapsedSeconds(now, lastTimeMain);
  if (steps) {
    infoFS.uptime += steps;
    if (isSetup) {
      moduleTimeEvent((uint32_t)infoFS.uptime);
    }
  }
  diagLoopEnd();

  // Yield the rest of the slot to Wi-Fi and system tasks. All timers here are
  // 10 ms or slower, so 1 ms does not change behaviour but stops the busy loop.
  delay(1);
}
