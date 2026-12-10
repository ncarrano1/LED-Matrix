#ifndef DISPLAY_H
#define DISPLAY_H
#include "hw.h"
void display_init(void);
/* Show a 64x64 image: 3 bytes per pixel (R, G, B, sRGB), row by row from the top-left as seen from the front.
 * Returns once the new picture is on the panel. */
void display_show(const uint8_t *rgb);
/* The same in two steps, for animations that want every frame up for exactly the same time:
 * prepare the picture out of sight, then put it up when the panel's refresh count reaches `refresh`. */
void display_prepare(const uint8_t *rgb);
void display_present(uint32_t refresh);                              /* returns one refresh before it appears */
const uint8_t *display_selftest(void);                              /* 4 bytes: see display.c */
int display_uses_dma(void);                                         /* 1 if rows are clocked out by timer and DMA, 0 if by hand */
uint32_t display_refresh_count(void);                               /* one refresh is about 6.94 ms */
#define REFRESH_MS 6.944f
/* These take effect at the next display_show */
void display_set_brightness(uint8_t percent);                       /* 0..100 */
void display_set_balance(uint8_t r, uint8_t g, uint8_t b);          /* each 0..100: per-colour gain */
void display_set_flip(uint8_t flip);                                /* bit 0: mirror left-right, bit 1: top-bottom */
#endif
