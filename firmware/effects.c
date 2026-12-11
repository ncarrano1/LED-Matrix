#include "effects.h"

#define W 64
#define H 64

const char *const effect_names[FX_COUNT] = { "fire", "particles", "life",
                                             "tree", "snow", "lights", "peppermint", "sleigh", "hearth", "greeting", "snowflakes", "carol", "santa", "train",
                                             "globe", "frost", "sweater", "bauble", "aurora",
                                             "ski", "cats", "workshop", "nativity", "football", "weights", "cancan", "sax" };

float fx_dt = 1.0f;
static uint32_t rng_state = 0x1234567u;
static uint32_t rnd(void)
{
    uint32_t x = rng_state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return rng_state = x;
}
static float frand(void) { return (float)(rnd() & 0xFFFFu) / 65536.0f; }

/* One block of memory shared by the three animations: only one runs at a time. */
#define NP 22
static union {
    struct { uint8_t heat[H + 3][W]; uint8_t gust; int8_t lean; } fire;
    struct { float x[NP], y[NP], vx[NP], vy[NP], r[NP], flash[NP]; uint8_t col[NP][3]; } part;
    struct { uint8_t alive[H][W], next[H][W], age[H][W]; uint16_t hist[8]; uint16_t gen, stale; uint8_t tick, fadein; } life;
    uint32_t raw[FX_STATE_BYTES / 4];
} st;
typedef char state_fits[sizeof st == FX_STATE_BYTES ? 1 : -1];

void *fx_state(void) { return &st; }
uint32_t fx_rnd(void) { return rnd(); }

static inline uint8_t sat8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* ---------------------------------------------------------------- fire */
#ifndef FIRE_COOL_MIN
#define FIRE_COOL_MIN  2
#define FIRE_COOL_SPAN 9
#endif
static void fire_init(void)
{
    for (unsigned y = 0; y < H + 3; y++) for (unsigned x = 0; x < W; x++) st.fire.heat[y][x] = 0;
    st.fire.gust = 0; st.fire.lean = 0;
}

static void fire_frame(uint8_t *rgb)
{
    uint8_t (*h)[W] = st.fire.heat;
    /* The bed of embers sits just below the visible rows. It is not evenly hot: row H+2 holds a slowly
     * changing target for each 4-pixel stretch, so hot spots come and go and each throws up its own flame. */
    for (unsigned x = 0; x < W; x += 4) {
        uint32_t r = rnd();
        if ((r & 15) == 0) {
            uint8_t t = (r >> 4) % 10 < 7 ? (uint8_t)(200 + ((r >> 8) & 55)) : (uint8_t)(60 + ((r >> 8) & 63));
            for (unsigned k = 0; k < 4; k++) h[H + 2][x + k] = t;
        }
    }
    for (unsigned x = 0; x < W; x++) {
        unsigned xl = (x + W - 1) & (W - 1), xr = (x + 1) & (W - 1);
        int target = (h[H + 2][xl] + 2 * h[H + 2][x] + h[H + 2][xr]) / 4;
        int v = (h[H + 1][x] * 5 + target * 3) / 8 + (int)(rnd() & 31) - 16;       /* drift toward the target, with flicker */
        h[H + 1][x] = sat8(v);
        h[H][x] = sat8(v + (int)(rnd() & 31));
    }
    /* now and then a gust leans the flames */
    if ((rnd() & 63) == 0) st.fire.lean = (int8_t)((int)(rnd() % 3) - 1);
    /* each pixel takes the warmth of the pixels below it, and loses some on the way up */
    for (unsigned y = 0; y < H; y++) {
        for (unsigned x = 0; x < W; x++) {
            uint32_t r = rnd();
            int sx = (int)x + (int)((r & 3) % 3) - 1 + st.fire.lean * (int)((r >> 2) & 1);     /* sideways flicker */
            unsigned xl = (unsigned)(sx - 1) & (W - 1), xm = (unsigned)sx & (W - 1), xr = (unsigned)(sx + 1) & (W - 1);
            int v = (h[y + 1][xl] + 3 * h[y + 1][xm] + h[y + 1][xr] + 3 * h[y + 2][xm]) / 8;
            v -= FIRE_COOL_MIN + (int)((r >> 8) % FIRE_COOL_SPAN);                           /* cooling */
            h[y][x] = (uint8_t)(v < 0 ? 0 : v);
        }
    }
    for (unsigned y = 0; y < H; y++)
        for (unsigned x = 0; x < W; x++) {
            int v = h[y][x];
            uint8_t *p = rgb + (y * W + x) * 3;
            /* black, deep red, orange, yellow, white-hot */
            p[0] = sat8(v * 4);
            p[1] = sat8((v - 64) * 2);
            p[2] = sat8((v - 200) * 4);
        }
}

/* ---------------------------------------------------------------- particles */
static void hue(unsigned k, uint8_t *c)
{
    unsigned h6 = (k * 6 * 256) / NP, seg = h6 >> 8, f = h6 & 255;
    uint8_t up = (uint8_t)f, dn = (uint8_t)(255 - f);
    switch (seg % 6) {
    case 0: c[0] = 255; c[1] = up;  c[2] = 0;   break;
    case 1: c[0] = dn;  c[1] = 255; c[2] = 0;   break;
    case 2: c[0] = 0;   c[1] = 255; c[2] = up;  break;
    case 3: c[0] = 0;   c[1] = dn;  c[2] = 255; break;
    case 4: c[0] = up;  c[1] = 0;   c[2] = 255; break;
    default: c[0] = 255; c[1] = 0;  c[2] = dn;  break;
    }
}

static float fsqrt(float v)
{
#if defined(__arm__) && defined(__ARM_FP)
    float r;                                 /* the STM32F411 has a square-root instruction */
    __asm volatile("vsqrt.f32 %0, %1" : "=t"(r) : "t"(v));
    return r;
#endif
    if (v <= 0) return 0;
    float g = v > 1 ? v * 0.5f : 1.0f;
    for (int i = 0; i < 6; i++) g = 0.5f * (g + v / g);
    return g;
}

static void part_init(void)
{
    for (unsigned i = 0; i < NP; i++) {
        st.part.r[i] = 1.4f + 2.2f * frand() * frand();
        /* spread over a grid so none start inside each other */
        st.part.x[i] = 6.0f + (float)(i % 5) * 12.5f + 3.0f * frand();
        st.part.y[i] = 6.0f + (float)(i / 5) * 12.0f + 3.0f * frand();
        float sp = 0.25f + 0.55f * frand();          /* pixels per frame */
        float ang = frand() * 6.2832f, c = 1.0f, s = 0.0f;
        /* cosine and sine by a few terms of their series, good enough for a random direction */
        float a = ang > 3.1416f ? ang - 6.2832f : ang, a2 = a * a;
        c = 1 - a2 / 2 + a2 * a2 / 24 - a2 * a2 * a2 / 720; s = a - a * a2 / 6 + a * a2 * a2 / 120 - a * a2 * a2 * a2 / 5040;
        st.part.vx[i] = sp * c; st.part.vy[i] = sp * s;
        st.part.flash[i] = 0;
        hue(i, st.part.col[i]);
    }
}

static void part_step(void)
{
    for (unsigned i = 0; i < NP; i++) {
        float r = st.part.r[i];
        st.part.x[i] += st.part.vx[i] * 0.5f; st.part.y[i] += st.part.vy[i] * 0.5f;
        if (st.part.x[i] < r)          { st.part.x[i] = r;          if (st.part.vx[i] < 0) st.part.vx[i] = -st.part.vx[i]; }
        if (st.part.x[i] > W - r)      { st.part.x[i] = W - r;      if (st.part.vx[i] > 0) st.part.vx[i] = -st.part.vx[i]; }
        if (st.part.y[i] < r)          { st.part.y[i] = r;          if (st.part.vy[i] < 0) st.part.vy[i] = -st.part.vy[i]; }
        if (st.part.y[i] > H - r)      { st.part.y[i] = H - r;      if (st.part.vy[i] > 0) st.part.vy[i] = -st.part.vy[i]; }
    }
    for (unsigned i = 0; i < NP; i++)
        for (unsigned j = i + 1; j < NP; j++) {
            float dx = st.part.x[j] - st.part.x[i], dy = st.part.y[j] - st.part.y[i], rr = st.part.r[i] + st.part.r[j];
            float d2 = dx * dx + dy * dy;
            if (d2 >= rr * rr || d2 < 1e-6f) continue;
            float d = fsqrt(d2), nx = dx / d, ny = dy / d;
            float mi = st.part.r[i] * st.part.r[i], mj = st.part.r[j] * st.part.r[j];
            float rel = (st.part.vx[j] - st.part.vx[i]) * nx + (st.part.vy[j] - st.part.vy[i]) * ny;
            if (rel < 0) {                               /* moving toward each other: elastic bounce along the line of centres */
                float k = 2.0f * rel / (mi + mj);
                st.part.vx[i] += k * mj * nx; st.part.vy[i] += k * mj * ny;
                st.part.vx[j] -= k * mi * nx; st.part.vy[j] -= k * mi * ny;
                st.part.flash[i] = 1.0f; st.part.flash[j] = 1.0f;
            }
            float push = (rr - d) * 0.5f;                /* and never leave them overlapping */
            st.part.x[i] -= nx * push; st.part.y[i] -= ny * push;
            st.part.x[j] += nx * push; st.part.y[j] += ny * push;
        }
}

static void part_frame(uint8_t *rgb)
{
    part_step(); part_step();
    /* the last frame fades instead of vanishing, which leaves short trails */
    for (unsigned i = 0; i < W * H * 3; i++) rgb[i] = (uint8_t)((rgb[i] * 150u) >> 8);
    for (unsigned i = 0; i < NP; i++) {
        float r = st.part.r[i], fl = st.part.flash[i];
        int x0 = (int)(st.part.x[i] - r - 1.5f), x1 = (int)(st.part.x[i] + r + 2.5f);
        int y0 = (int)(st.part.y[i] - r - 1.5f), y1 = (int)(st.part.y[i] + r + 2.5f);
        for (int y = y0 < 0 ? 0 : y0; y < (y1 > H ? H : y1); y++)
            for (int x = x0 < 0 ? 0 : x0; x < (x1 > W ? W : x1); x++) {
                float dx = (float)x + 0.5f - st.part.x[i], dy = (float)y + 0.5f - st.part.y[i];
                float a = r + 0.5f - fsqrt(dx * dx + dy * dy);       /* 1 inside, 0 outside, a soft pixel-wide edge */
                if (a <= 0) continue;
                if (a > 1) a = 1;
                uint8_t *p = rgb + (y * W + x) * 3;
                for (int c = 0; c < 3; c++) {
                    float v = (float)st.part.col[i][c] * (0.75f + 0.25f * fl) + 255.0f * 0.6f * fl;     /* a bump flashes white */
                    int out = (int)((float)p[c] * (1 - a) + v * a);
                    p[c] = sat8(out);
                }
            }
        st.part.flash[i] = fl * 0.82f;
    }
}

/* ---------------------------------------------------------------- game of life */
static void life_seed(void)
{
    for (unsigned y = 0; y < H; y++)
        for (unsigned x = 0; x < W; x++) { st.life.alive[y][x] = (rnd() % 100) < 28; st.life.age[y][x] = 0; }
    for (unsigned i = 0; i < 8; i++) st.life.hist[i] = 0;
    st.life.gen = 0; st.life.stale = 0; st.life.fadein = 0;
}

static void life_init(void) { life_seed(); st.life.tick = 0; }

static void life_step(void)
{
    unsigned pop = 0; uint32_t hash = 2166136261u;
    for (unsigned y = 0; y < H; y++) {
        unsigned yu = (y + H - 1) & (H - 1), yd = (y + 1) & (H - 1);
        for (unsigned x = 0; x < W; x++) {
            unsigned xl = (x + W - 1) & (W - 1), xr = (x + 1) & (W - 1);
            unsigned n = st.life.alive[yu][xl] + st.life.alive[yu][x] + st.life.alive[yu][xr] + st.life.alive[y][xl] +
                         st.life.alive[y][xr] + st.life.alive[yd][xl] + st.life.alive[yd][x] + st.life.alive[yd][xr];
            uint8_t a = st.life.alive[y][x], b = (uint8_t)(n == 3 || (a && n == 2));
            st.life.next[y][x] = b;
            pop += b; hash = (hash ^ b) * 16777619u;
        }
    }
    for (unsigned y = 0; y < H; y++)
        for (unsigned x = 0; x < W; x++) {
            uint8_t was = st.life.alive[y][x], now = st.life.next[y][x];
            if (now) st.life.age[y][x] = was ? (uint8_t)(st.life.age[y][x] < 250 ? st.life.age[y][x] + 1 : 250) : 0;
            else if (was) st.life.age[y][x] = 0;         /* for a dead cell, age counts the frames since it died */
            st.life.alive[y][x] = now;
        }
    /* a board that repeats (still, or blinking with a short period) has stopped being interesting */
    uint16_t h16 = (uint16_t)(hash ^ (hash >> 16));
    unsigned repeat = 0;
    for (unsigned i = 0; i < 8; i++) repeat |= st.life.hist[i] == h16;
    st.life.hist[st.life.gen & 7] = h16;
    st.life.stale = repeat ? (uint16_t)(st.life.stale + 1) : 0;
    st.life.gen++;
    if (st.life.stale > 40 || pop < 6 || st.life.gen > 3000) life_seed();
}

static void life_frame(uint8_t *rgb)
{
    if (++st.life.tick >= 4) { st.life.tick = 0; life_step(); }         /* about 7.5 generations a second */
    if (st.life.fadein < 255) st.life.fadein = (uint8_t)(st.life.fadein > 235 ? 255 : st.life.fadein + 20);
    for (unsigned y = 0; y < H; y++)
        for (unsigned x = 0; x < W; x++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            unsigned age = st.life.age[y][x];
            int r, g, b;
            if (st.life.alive[y][x]) {
                /* newborn cells are pale green, then cool through green and teal to a steady blue */
                if (age < 6)       { r = 190 - (int)age * 32; g = 255; b = 170 - (int)age * 18; }
                else if (age < 30) { r = 0; g = 255 - (int)(age - 6) * 8; b = 80 + (int)(age - 6) * 7; }
                else               { r = 10; g = 60; b = 250; }
                r = r < 0 ? 0 : r;
            } else {
                /* a cell that just died leaves a violet glow that fades over a few frames */
                int e = 110 - (int)age * 11;
                r = e > 0 ? e / 2 : 0; g = 0; b = e > 0 ? e : 0;
                if (st.life.age[y][x] < 250) st.life.age[y][x]++;
            }
            p[0] = sat8(r * st.life.fadein / 255); p[1] = sat8(g * st.life.fadein / 255); p[2] = sat8(b * st.life.fadein / 255);
        }
}

/* ---------------------------------------------------------------- */
void effect_init(unsigned id, uint32_t seed)
{
    rng_state = seed ? seed : 0x9E3779B9u;
    for (int i = 0; i < 8; i++) rnd();
    if (id == FX_FIRE) fire_init();
    else if (id == FX_PARTICLES) part_init();
    else if (id == FX_LIFE) life_init();
    else if (id == FX_CAROL) carol_init();
    else if (id == FX_SANTA) santa_init();
    else if (id == FX_TRAIN) train_init();
    else if (id >= FX_GLOBE && id <= FX_AURORA) winter_init(id);
    else if (id == FX_SKI) ski_init();
    else if (id == FX_CATS || id == FX_FOOTBALL || id == FX_WEIGHTS || id == FX_CANCAN) antics_init(id);
    else if (id == FX_WORKSHOP || id == FX_NATIVITY || id == FX_SAX) scenes_init(id);
    else xmas_init(id);
}

void effect_frame(unsigned id, uint8_t *rgb)
{
    if (id == FX_FIRE) fire_frame(rgb);
    else if (id == FX_PARTICLES) part_frame(rgb);
    else if (id == FX_LIFE) life_frame(rgb);
    else if (id == FX_CAROL) carol_frame(rgb);
    else if (id == FX_SANTA) santa_frame(rgb);
    else if (id == FX_TRAIN) train_frame(rgb);
    else if (id >= FX_GLOBE && id <= FX_AURORA) winter_frame(id, rgb);
    else if (id == FX_SKI) ski_frame(rgb);
    else if (id == FX_CATS || id == FX_FOOTBALL || id == FX_WEIGHTS || id == FX_CANCAN) antics_frame(id, rgb);
    else if (id == FX_WORKSHOP || id == FX_NATIVITY || id == FX_SAX) scenes_frame(id, rgb);
    else xmas_frame(id, rgb);
}

/* Every frame of an animation stays on the panel for a whole number of refreshes, the same number each
 * time, so motion is even. Five refreshes is 34.7 ms, about 29 frames a second. */
unsigned effect_cadence(unsigned id) { (void)id; return 5u; }

/* Some of them tell a story with a beginning and an end, and should not be cut off part-way. */
uint32_t effect_min_ms(unsigned id)
{
    if (id == FX_CAROL) return 54000u;          /* one full circuit of the flight */
    if (id == FX_SANTA) return 45500u;          /* the whole ride, from the sack to the moon */
    if (id == FX_TRAIN) return 41000u;          /* one lap of the track */
    if (id == FX_GREETING) return 13500u;       /* the whole message once */
    if (id == FX_GLOBE) return 14000u;          /* long enough to see it shaken and the snow begin to settle */
    if (id == FX_FROST) return 27000u;          /* the window freezing over and thawing again */
    if (id == FX_SKI) return 46500u;            /* one run, from the top to the lodge */
    if (id == FX_CATS) return 26000u;           /* until both cats are looking out of the fallen tree */
    if (id == FX_NATIVITY) return 40000u;       /* until everyone has arrived */
    if (id == FX_FOOTBALL) return 16000u;       /* the run-up, the miss and the snowbank */
    if (id == FX_WEIGHTS) return 28000u;        /* all four lifts */
    if (id == FX_CANCAN) return 20000u;         /* from curtain up to curtain down */
    return 0;
}
