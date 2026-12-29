#ifndef RUNNER_H
#define RUNNER_H

#include <stdint.h>

void setupRunner();
void setupScript();
void loopScript(uint32_t now);
void emitScriptTimeEvent(uint32_t seconds);

#endif
