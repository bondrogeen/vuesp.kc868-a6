#ifndef VUESP_USB_UART_BRIDGE_H
#define VUESP_USB_UART_BRIDGE_H

#include <stdint.h>

#include "../generated/vuespConfig.h"

class USBCDC;

#ifndef VUESP_USB_UART_TX
#define VUESP_USB_UART_TX 17
#endif
#ifndef VUESP_USB_UART_RX
#define VUESP_USB_UART_RX 18
#endif
#ifndef VUESP_USB_UART_EN
#define VUESP_USB_UART_EN 4
#endif
#ifndef VUESP_USB_UART_BOOT
#define VUESP_USB_UART_BOOT 5
#endif

static const uint8_t kUsbUartBridgeTxPin = VUESP_USB_UART_TX;
static const uint8_t kUsbUartBridgeRxPin = VUESP_USB_UART_RX;
static const uint8_t kUsbUartBridgeEnPin = VUESP_USB_UART_EN;
static const uint8_t kUsbUartBridgeBootPin = VUESP_USB_UART_BOOT;

bool usbUartBridgeBegin(USBCDC* cdc);
void usbUartBridgeLoop();

#endif
