#ifndef EFFECTS_H
#define EFFECTS_H
#include <stdint.h>
/* Animations drawn pixel by pixel for the 64x64 panel. No hardware access: this file also builds on a
 * computer, which is how the pictures in docs/ were made (tools/effects_preview.sh). */
enum { FX_FIRE, FX_PARTICLES, FX_LIFE,
       FX_TREE, FX_SNOW, FX_LIGHTS, FX_PEPPERMINT, FX_SLEIGH, FX_HEARTH, FX_GREETING, FX_SNOWFLAKES,       /* Christmas: effects_xmas.c */
       FX_CAROL, FX_SANTA,                                                                  /* effects_carol.c */
       FX_TRAIN,                                                                            /* effects_train.c */
       FX_GLOBE, FX_FROST, FX_SWEATER, FX_BAUBLE, FX_AURORA,                                /* effects_winter.c */
       FX_SKI,                                                                              /* effects_ski.c */
       FX_CATS,                                                                             /* effects_antics.c */
       FX_WORKSHOP, FX_NATIVITY,                                                            /* effects_scenes.c */
       FX_FOOTBALL, FX_WEIGHTS, FX_CANCAN,                                                  /* effects_antics.c */
       FX_SAX,                                                                              /* effects_scenes.c */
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
void carol_init(void);
void carol_frame(uint8_t *rgb);
void santa_init(void);
void santa_frame(uint8_t *rgb);
void train_init(void);
void train_frame(uint8_t *rgb);
void winter_init(unsigned id);
void winter_frame(unsigned id, uint8_t *rgb);
void ski_init(void);
void ski_frame(uint8_t *rgb);
void antics_init(unsigned id);
void antics_frame(unsigned id, uint8_t *rgb);
void scenes_init(unsigned id);
void scenes_frame(unsigned id, uint8_t *rgb);
extern float fx_dt;                                 /* set by the caller: time since the last frame, in units of FX_FRAME_MS */
unsigned effect_cadence(unsigned id);               /* panel refreshes each frame stays up */
uint32_t effect_min_ms(unsigned id);                /* shortest time worth showing it for, or 0 */
#endif
