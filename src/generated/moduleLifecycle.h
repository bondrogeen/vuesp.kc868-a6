#ifndef VUESP_GENERATED_MODULE_LIFECYCLE_H
#define VUESP_GENERATED_MODULE_LIFECYCLE_H

#include <stdint.h>

#include "../const/features.h"

// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/config.mjs
//
// Lifecycle stages are called from main.cpp at fixed points. Each call keeps
// the preprocessor guard so build flags can disable a module at compile time.

#if VUESP_DISCOVERY
#include "../discovery/discovery.h"
#endif
#if VUESP_I2C
#include "../i2c/i2c_service.h"
#endif
#if VUESP_MODBUS
#include "../modbus/modbus.h"
#endif
#if VUESP_SCRIPT
#include "../runner/runner.h"
#endif
#if VUESP_SERIAL
#include "../serial/serial.h"
#endif
#if VUESP_STORAGE
#include "../storage/sd_manager.h"
#endif

static inline void moduleFirstSetupBeforeDevice() {
}

static inline void moduleFirstSetup() {
#if VUESP_MODBUS
  setupFirstModbus();
#endif
}

static inline void moduleSetupBeforeDevice() {
#if VUESP_I2C
  setupI2cModule();
#endif
}

static inline void moduleSetup() {
#if VUESP_STORAGE
  setupStorage();
#endif
#if VUESP_MODBUS
  setupModbus();
#endif
#if VUESP_I2C
  setupI2cScriptModule();
#endif
#if VUESP_SERIAL
  setupSerial();
#endif
}

static inline void moduleSetupAfterServer() {
#if VUESP_DISCOVERY
  setupDiscovery();
#endif
#if VUESP_SCRIPT
  setupScript();
#endif
}

static inline void moduleLoopBeforeServer(uint32_t now) {
#if VUESP_DISCOVERY
  loopDiscovery(now);
#endif
}

static inline void moduleLoop(uint32_t now) {
#if VUESP_MODBUS
  loopModbus(now);
#endif
#if VUESP_I2C
  loopI2c(now);
#endif
#if VUESP_SERIAL
  loopSerial(now);
#endif
}

static inline void moduleLoopAfterWifi(uint32_t now) {
#if VUESP_SCRIPT
  loopScript(now);
#endif
}

static inline void moduleTimeEvent(uint32_t seconds) {
#if VUESP_SCRIPT
  emitScriptTimeEvent(seconds);
#endif
}

#endif
