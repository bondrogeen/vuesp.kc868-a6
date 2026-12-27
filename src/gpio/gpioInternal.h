#pragma once

// Private declarations shared between the gpio translation units
// (gpio.cpp, gpioInterrupt.cpp, gpioButton.cpp, gpioDallas.cpp,
// gpioConfig.cpp). Not part of the public gpio.h interface.

#include "../config/ConfigStore.h"
#include "../const/features.h"
#include "./gpio.h"
#include "./gpioDebounce.h"
#if VUESP_SCRIPT
#include "../runner/bytecode/BytecodeService.h"
#endif

// Port table size per board, matching the ports[] definitions in gpio.cpp.
#if defined(ESP8266)
constexpr size_t PORTS_MAX = 12;
#elif defined(ARDUINO_ESP32C3_DEV)
constexpr size_t PORTS_MAX = 15;
#elif defined(ARDUINO_ESP32S3_DEV)
constexpr size_t PORTS_MAX = 33;
#elif defined(ESP32)
constexpr size_t PORTS_MAX = 29;
#else
constexpr size_t PORTS_MAX = 64;
#endif

// KC868-A6: PCF8574 interrupt input, debounce is always off.
constexpr uint8_t GPIO_BOARD_IRQ_PIN = 13;

// Per-pin interrupt runtime (gpioInterrupt.cpp); also read by gpioButton.cpp.
extern IGpioRuntime runtime[];

// Active button gesture mask (gpioInterrupt.cpp), scanned by gpioButton.cpp.
extern uint64_t gpioGestureActive;

// Port helpers (gpio.cpp).
uint8_t pinModeOf(uint8_t mode);
bool isInputMode(const Port& port);
bool isInterruptInput(const Port& port);
bool usesChangeInterrupt(const Port& input);
Port* findPortByGpio(uint8_t gpio);
bool isFixedGpio(uint8_t gpio);
void sanitizePort(uint8_t i);
void normalizeFixedPort(uint8_t i);
void sendPortState(uint8_t i);

// Interrupt runtime (gpioInterrupt.cpp).
void gpioInterruptReset();
void clearPortRuntimeState(uint8_t i);
void setupInterruptInput(uint8_t i);
void processInterrupts(uint32_t now);
void flushDirtyPorts(uint32_t now);

// Button gestures (gpioButton.cpp).
void loopInterrupt(uint32_t now);

// Dallas/OneWire (gpioDallas.cpp).
extern uint16_t dallasCount;
void clearOneWireBuses();
bool addOneWireBus(uint8_t gpio);
void processDallas(uint32_t now);
#if VUESP_SCRIPT
bool dsHandler(uint8_t paramCount, const Value* params, Value& result, void*);
bool dsCountHandler(uint8_t paramCount, const Value* params, Value& result, void*);
#endif

// Persistent port config (gpioConfig.cpp).
bool loadSavedPorts(TConfigStatus& status);
TConfigStatus savePorts(const Port* source);
