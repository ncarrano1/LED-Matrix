#ifndef EFFECTS_H
#define EFFECTS_H
#include <stdint.h>
/* Animations drawn pixel by pixel for the 64x64 panel. No hardware access: this file also builds on a
 * computer, which is how the pictures in docs/ were made (tools/effects_preview.sh). */
enum { FX_FIRE, FX_PARTICLES, FX_LIFE, FX_COUNT };
#define FX_FRAME_MS 33u
extern const char *const effect_names[FX_COUNT];
void effect_init(unsigned id, uint32_t seed);
void effect_frame(unsigned id, uint8_t *rgb);       /* advance by one frame and draw it: 64*64*3 bytes, sRGB */
#endif
