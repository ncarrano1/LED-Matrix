#ifndef EFFECTS_H
#define EFFECTS_H
#include <stdint.h>
/* Animations drawn pixel by pixel for the 64x64 panel. No hardware access: this file also builds on a
 * computer, which is how the pictures in docs/ were made (tools/effects_preview.sh). */
enum { FX_FIRE, FX_PARTICLES, FX_LIFE,
       FX_TREE, FX_SNOW, FX_LIGHTS, FX_PEPPERMINT, FX_SLEIGH, FX_HEARTH, FX_GREETING, FX_SNOWFLAKES,       /* Christmas: effects_xmas.c */
       FX_COUNT };          /* the numbers are stored in flash: add new ones at the end */
#define FX_FRAME_MS 33u
extern const char *const effect_names[FX_COUNT];
void effect_init(unsigned id, uint32_t seed);
void effect_frame(unsigned id, uint8_t *rgb);       /* advance by one frame and draw it: 64*64*3 bytes, sRGB */

/* shared between effects.c and effects_xmas.c */
#define FX_STATE_BYTES 12320u
void *fx_state(void);                               /* the one block of memory all animations share */
uint32_t fx_rnd(void);
void xmas_init(unsigned id);
void xmas_frame(unsigned id, uint8_t *rgb);
#endif
