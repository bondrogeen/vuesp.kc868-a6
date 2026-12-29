#include "./runner.h"

#include "../const/define.h"
#include "../tasks/tasks.h"
#include "../utils/log.h"
#include "./bytecode/BytecodeService.h"
#include "./bytecode/ScriptProtocol.h"

void onScriptComplete(uint8_t slot, uint8_t id) {
#if VUESP_LOG_LEVEL >= 2
  VUESP_LOG(2, "Script %u completed in slot %u\r\n", (unsigned)id, (unsigned)slot);
#else
  (void)slot;
#endif

  scriptProtocol.sendState(id);
}

void setupRunner() {
  bytecodeService.vm().setLogProvider(sendLog);
  bytecodeService.vm().setCompleteCallback(onScriptComplete);
}

void setupScript() {
  setupRunner();
  bytecodeService.begin();
  scriptProtocol.begin();
}

void loopScript(uint32_t now) {
  bytecodeService.loop(now);
  scriptProtocol.loop();
}

void emitScriptTimeEvent(uint32_t seconds) {
  const int32_t hours = (int32_t)((seconds / 3600) % 24);
  const int32_t minutes = (int32_t)((seconds / 60) % 60);
  bytecodeService.vm().emitEvent("time", 2, hours, minutes);
}
