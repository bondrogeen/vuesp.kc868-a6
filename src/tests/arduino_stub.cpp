#include "arduino_stub.h"

uint32_t stub_millis = 0;
uint32_t stub_micros_offset = 0;
uint32_t stub_free_heap = 0;
uint32_t stub_esp_restart_count = 0;
uint32_t stub_string_constructions = 0;
StubSerial Serial;
StubEsp ESP;