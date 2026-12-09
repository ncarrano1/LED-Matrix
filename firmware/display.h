#ifndef DISPLAY_H
#define DISPLAY_H
#include "hw.h"
void display_init(void);
/* Show a 64x64 image: 3 bytes per pixel (R, G, B), row by row from the top-left as seen from the front.
 * Returns once the new picture is on the panel. */
void display_show(const uint8_t *rgb);
void display_set_brightness(uint8_t b);     /* 0..255 */
void display_set_flip(uint8_t flip);        /* bit 0: mirror left-right, bit 1: mirror top-bottom */
#endif
