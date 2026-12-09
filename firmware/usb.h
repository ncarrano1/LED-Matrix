#ifndef USB_H
#define USB_H
#include "hw.h"
/* USB full-speed device, CDC-ACM (virtual serial port) */
void usb_init(void);
int  usb_configured(void);
uint32_t usb_available(void);                           /* bytes waiting to be read */
uint32_t usb_read(uint8_t *dst, uint32_t max);          /* returns the number copied, never blocks */
int  usb_write(const uint8_t *src, uint32_t len);       /* blocks until sent; 0 on success, -1 if the host stopped listening */
#endif
