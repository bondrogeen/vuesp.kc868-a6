#ifndef VUESP_SCRIPT_EVENTS_TEXT_H
#define VUESP_SCRIPT_EVENTS_TEXT_H

#include <stdint.h>

// AUTO-GENERATED from vuesp.config.yaml — do not edit by hand.
// Run: node scripts/generators/config.mjs

static const char* const kScriptEventsPages[] = {
    "+btn:gpio,value\n+btn_c:gpio,value,count\n+btn_l:gpio,value\n+btn_r:gpio,value\n+port:gpio,value\n+time:hours,minutes\n+port_c:gpio,value,count\n+port_l:gpio,value\n+port_r:gpio,value\n+modbus_read:address,count,fc\n+modbus_write:address,count,fc\n+modbus_error:address,error\n",
};
static const uint8_t kScriptEventsPageCount =
    (uint8_t)(sizeof(kScriptEventsPages) / sizeof(kScriptEventsPages[0]));

#endif
