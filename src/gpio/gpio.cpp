#include "./gpioInternal.h"

#include "../generated/gpioConfig.h"
#include "../tasks/tasks.h"
#include "../utils/log.h"
#include "./servicePins.h"

// GPIO lifecycle: boot setup/apply saved config, ScriptRunner/Fade wiring,
// port command dispatch and the periodic loop.
Fade fade;

static uint32_t lastLoopInterrupt = 0;

#if VUESP_SCRIPT
bool fadeHandler(uint8_t paramCount, const Value* params, Value& result, void* userData) {
  if (paramCount < 3) return false;
  const uint32_t port = params[0].uintVal;
  const uint32_t value = params[1].uintVal;
  const uint32_t time = params[2].uintVal;
  result.type = VAL_INT;
  result.intVal = fade.start(port, value, time);
  return true;
}
#endif

void setupGPIO() {
#if VUESP_SCRIPT
  bytecodeService.vm().setStateChangeProvider(stateChangeProvider);
  bytecodeService.vm().setPortProvider(portProvider);
  bytecodeService.vm().registerFunction(1, fadeHandler);
  bytecodeService.vm().registerFunction(14, dsHandler);
  bytecodeService.vm().registerFunction(15, dsCountHandler);
#endif

  fade.init(5, 3);
  fade.setDataProvider(portProvider);
  fade.setStateChangeProvider(stateChangeProvider);
}

static void applyPinOverrides() {
  for (uint8_t i = 0; i < kPinOverrideCount; i++) {
    const PinOverride& override = kPinOverrides[i];
    for (int j = 0; j < ports_len; j++) {
      if (ports[j].gpio != override.gpio) continue;
      if (isFixedGpio(ports[j].gpio)) break;
      ports[j].mode = override.mode;
      ports[j].interrupt = override.interrupt;
      ports[j].disabled = override.disabled;
      ports[j].isButton = override.isButton;
      if (override.hasValue) ports[j].value = override.value;
      break;
    }
  }
}

void setupFirstGPIO() {
  applyPinOverrides();
  for (int i = 0; i < ports_len; i++) {
    ports[i].debounce = (ports[i].gpio == GPIO_BOARD_IRQ_PIN) ? 0 : 1;
  }
  TConfigStatus status = TConfigStatus::NotFound;
  const bool savedApplied = loadSavedPorts(status);
  const bool applyDefaults = !savedApplied;
  if (applyDefaults) {
#if VUESP_LOG_LEVEL >= 1
    if (status != TConfigStatus::NotFound) {
      VUESP_LOG(1, "[config] ports read: %d\n", (int)status);
    }
#endif
  }

  markUsbBridgePins();
  if (applyDefaults) applyDefaultServicePins();

  for (int i = 0; i < ports_len; i++) {
    if (isFixedGpio(ports[i].gpio)) {
      normalizeFixedPort(i);
    } else if (servicePinIsService(ports[i])) {
      servicePinNormalize(ports[i]);
    }
  }

  const char* error = nullptr;
  if (!servicePinsValidate(ports, (uint8_t)ports_len, servicePinsCurrentBoard(), &error)) {
#if VUESP_LOG_LEVEL >= 1
    VUESP_LOG(1, "[ports] invalid config: %s\n", error ? error : "unknown");
#endif
  }
  initGPIO();
}

static void handlePortCommand() {
  if (port.command == CMD_SAVE) {
    // Unedited entries mirror the active table; edited ones keep the pending
    // config but refresh the live value while the mode is unchanged.
    const Port* draft = prepareDraftForSave();
    const char* error = nullptr;
    if (!servicePinsValidate(draft, (uint8_t)ports_len, servicePinsCurrentBoard(),
                             &error)) {
#if VUESP_LOG_LEVEL >= 1
      VUESP_LOG(1, "[ports] save rejected: %s\n", error ? error : "unknown");
#endif
    } else {
      const TConfigStatus status = savePorts(draft);
      if (status == TConfigStatus::Ok) {
        setRebootAfterSave(true);
      }
#if VUESP_LOG_LEVEL >= 1
      if (status != TConfigStatus::Ok) {
        VUESP_LOG(1, "[config] ports write: %d\n", (int)status);
      }
#endif
    }
  }
  if (port.command == CMD_SET) setValueUpdate();
  if (port.command == CMD_GET_ALL) getAll();
  if (port.command == CMD_CHANGE) updatePort();
  port.command = 0;
  tasks[KEY_PORT] = 0;
}

void loopGPIO(uint32_t now) {
  // Reboot once the saved config is durably flushed (main.cpp retries the
  // flush); rejected saves never reach this point.
  if (rebootAfterSavePending() && !configStore.dirty()) {
    tasks[KEY_REBOOT] = true;
    setRebootAfterSave(false);
  }

  fade.loop(now);
  processInterrupts(now);

  if (now - lastLoopInterrupt > REPEAT_INTERVAL) {
    lastLoopInterrupt = now;
    loopInterrupt(now);
  }

  flushDirtyPorts(now);
  processDallas(now);
  processADC(now);

  if (tasks[KEY_PORT]) handlePortCommand();
}
