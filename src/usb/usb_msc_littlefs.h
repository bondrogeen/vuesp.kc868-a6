#ifndef VUESP_USB_MSC_LITTLEFS_H
#define VUESP_USB_MSC_LITTLEFS_H

#include <stdint.h>

static const uint32_t kUsbMscLittlefsSectors = 8192;  // 8192 * 512 = 4 MiB
static const uint16_t kUsbMscLittlefsSectorSize = 512;

bool usbMscLittlefsInit();
bool usbMscLittlefsReady();
bool usbMscLittlefsSync();
void usbMscLittlefsLoop();
void usbMscLittlefsRequestSync();

int32_t usbMscLittlefsRead(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize);
int32_t usbMscLittlefsWrite(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize);
bool usbMscLittlefsOnStartStop(uint8_t powerCondition, bool start, bool loadEject);

#endif
