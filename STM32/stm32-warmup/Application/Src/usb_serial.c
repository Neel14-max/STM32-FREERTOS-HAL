/**
 * usb_serial.c — Wrapper around CubeMX-generated USB CDC.
 *
 * CubeMX generates usbd_cdc_if.c with the function:
 *   uint8_t CDC_Transmit_FS(uint8_t *Buf, uint16_t Len)
 *
 * We wrap it here so application code never calls CDC directly.
 */
#include "usb_serial.h"
#include "usbd_cdc_if.h"   /* CubeMX-generated — provides CDC_Transmit_FS */
#include <string.h>

void usb_serial_init(void) {
    /* USB init is done by CubeMX-generated MX_USB_DEVICE_Init() in main.c.
     * Nothing to do here. This function exists for API symmetry. */
}

bool usb_serial_write(const uint8_t *data, uint32_t len) {
    if (data == NULL || len == 0) return false;

    /* CDC_Transmit_FS returns USBD_OK (0) on success.
     * It may return USBD_BUSY if the previous transmission hasn't finished.
     * We retry a few times with a tiny delay. */
    for (int retry = 0; retry < 50; retry++) {
        uint8_t res = CDC_Transmit_FS((uint8_t *)data, (uint16_t)len);
        if (res == USBD_OK) return true;
        /* Busy — wait briefly. HAL_Delay is too coarse (1ms min), so use
         * a tight loop. In a real system, you'd use a proper RTOS delay. */
        for (volatile int i = 0; i < 1000; i++) { /* ~microsecond spin */ }
    }
    return false;
}

bool usb_serial_print(const char *str) {
    if (str == NULL) return false;
    return usb_serial_write((const uint8_t *)str, (uint32_t)strlen(str));
}
