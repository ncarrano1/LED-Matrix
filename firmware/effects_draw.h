/* Small drawing and arithmetic helpers shared by the heavier animations (effects_carol.c, effects_train.c).
 * All are static inline, so each file gets its own copy and the compiler can fold them into its loops. */
#ifndef EFFECTS_DRAW_H
#define EFFECTS_DRAW_H
#include <stdint.h>
#ifndef W
#define W 64
#define H 64
#endif

/* For the few loops that run over the whole picture in a file that is otherwise built small: see the Makefile. */
#if defined(__GNUC__) && !defined(__clang__)
#define HOT __attribute__((optimize("O3")))
#else
#define HOT
#endif

/* ---------------------------------------------------------------- small maths */
static inline uint8_t sat8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

static inline float fabs_(float v) { return v < 0 ? -v : v; }

static inline float fmax_(float a, float b) { return a > b ? a : b; }

static inline uint32_t hash2(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

static inline float fsin(float x)
{
    const float pi = 3.14159265f;
    while (x > pi) x -= 2 * pi;
    while (x < -pi) x += 2 * pi;
    if (x > pi / 2) x = pi - x;
    if (x < -pi / 2) x = -pi - x;
    float x2 = x * x;
    return x * (1.0f - x2 * (1.0f / 6.0f) * (1.0f - x2 * (1.0f / 20.0f) * (1.0f - x2 * (1.0f / 42.0f))));
}

static inline float fcos(float x) { return fsin(x + 1.57079633f); }

static inline float fatan2(float y, float x)
{
    float ax = fabs_(x), ay = fabs_(y), mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
    if (mx < 1e-9f) return 0;
    float a = mn / mx, s = a * a;
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = 1.57079637f - r;
    if (x < 0) r = 3.14159274f - r;
    return y < 0 ? -r : r;
}

/* ---------------------------------------------------------------- drawing helpers */
static inline void put(uint8_t *rgb, int x, int y, int r, int g, int b)
{
    if ((unsigned)x >= W || (unsigned)y >= H) return;
    uint8_t *p = rgb + (y * W + x) * 3;
    p[0] = sat8(r); p[1] = sat8(g); p[2] = sat8(b);
}

static inline void glow(uint8_t *rgb, int x, int y, int r, int g, int b, int k)
{
    if ((unsigned)x >= W || (unsigned)y >= H) return;
    uint8_t *p = rgb + (y * W + x) * 3;
    p[0] = sat8(p[0] + r * k / 256); p[1] = sat8(p[1] + g * k / 256); p[2] = sat8(p[2] + b * k / 256);
}

static inline void blend(uint8_t *rgb, int x, int y, int r, int g, int b, int k)      /* k/256 of the new colour over the old */
{
    if ((unsigned)x >= W || (unsigned)y >= H) return;
    uint8_t *p = rgb + (y * W + x) * 3;
    p[0] = sat8((p[0] * (256 - k) + r * k) / 256); p[1] = sat8((p[1] * (256 - k) + g * k) / 256); p[2] = sat8((p[2] * (256 - k) + b * k) / 256);
}

static inline void soft_disc(uint8_t *rgb, float cx, float cy, float rad, int r, int g, int b, int k, int additive)
{
    /* only the part of it that is on the picture: a big disc mostly off the edge costs next to nothing */
    float inv = 1.0f / (rad * rad), fy0 = cy - rad - 1, fy1 = cy + rad + 1, fx0 = cx - rad - 1, fx1 = cx + rad + 1;
    if (fy1 < 0 || fx1 < 0 || fy0 > (float)(H - 1) || fx0 > (float)(W - 1)) return;
    int ya = fy0 < 0 ? 0 : (int)fy0, yb = fy1 > (float)(H - 1) ? H - 1 : (int)fy1, xa = fx0 < 0 ? 0 : (int)fx0, xb = fx1 > (float)(W - 1) ? W - 1 : (int)fx1;
    for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d2 = (dx * dx + dy * dy) * inv;
            if (d2 >= 1.0f) continue;
            int a = (int)((1.0f - d2) * (float)k);
            if (additive) glow(rgb, x, y, r, g, b, a); else blend(rgb, x, y, r, g, b, a > 256 ? 256 : a);
        }
}

/* Which part of the line from (x0, y0) to (x1, y1) lies within `margin` of the picture, as the range t0..t1
 * of the way along it. Returns 0 if none of it does. Lines often run far off the edge, and stepping along
 * all of that would be wasted. */
static inline int line_on_picture(float x0, float y0, float x1, float y1, float margin, float *t0, float *t1)
{
    float dx = x1 - x0, dy = y1 - y0, a = 0.0f, b = 1.0f;
    float p[4] = { -dx, dx, -dy, dy }, q[4] = { x0 + margin, (float)W + margin - x0, y0 + margin, (float)H + margin - y0 };
    for (int i = 0; i < 4; i++) {
        if (p[i] > -1e-6f && p[i] < 1e-6f) { if (q[i] < 0) return 0; continue; }
        float t = q[i] / p[i];
        if (p[i] < 0) { if (t > a) a = t; } else if (t < b) b = t;
    }
    if (a > b) return 0;
    *t0 = a; *t1 = b;
    return 1;
}

static inline void thick_line(uint8_t *rgb, float x0, float y0, float x1, float y1, float w0, float w1, int r, int g, int b, int k)
{
    float len = fmax_(fabs_(x1 - x0), fabs_(y1 - y0)), ta, tb;
    if (!(len < 1e6f) || !line_on_picture(x0, y0, x1, y1, fmax_(w0, w1) * 0.5f + 2.0f, &ta, &tb)) return;
    int n = (int)len + 1, ia = (int)(ta * (float)n), ib = (int)(tb * (float)n) + 1;
    if (ib > n) ib = n;
    for (int i = ia; i <= ib; i++) {
        float f = (float)i / (float)n;
        soft_disc(rgb, x0 + (x1 - x0) * f, y0 + (y1 - y0) * f, (w0 + (w1 - w0) * f) * 0.5f + 0.4f, r, g, b, k * 3, 0);
    }
}

static inline float fsqrt(float v)
{
#if defined(__arm__) && defined(__ARM_FP)
    float r;
    __asm volatile("vsqrt.f32 %0, %1" : "=t"(r) : "t"(v));
    return r;
#else
    if (v <= 0) return 0;
    float g = v > 1 ? v * 0.5f : 1.0f;
    for (int i = 0; i < 8; i++) g = 0.5f * (g + v / g);
    return g;
#endif
}

static inline float smooth(float x) { return x <= 0 ? 0 : x >= 1 ? 1 : x * x * (3.0f - 2.0f * x); }

static inline float bump(float x) { return x <= -1 || x >= 1 ? 0 : (1 - x * x) * (1 - x * x); }

static inline void thin_line(uint8_t *rgb, float x0, float y0, float x1, float y1, int r, int g, int b, int k)
{
    float len = fmax_(fabs_(x1 - x0), fabs_(y1 - y0)), ta, tb;
    if (!(len < 1e6f) || !line_on_picture(x0, y0, x1, y1, 2.0f, &ta, &tb)) return;
    int n = (int)len + 1, ia = (int)(ta * (float)n), ib = (int)(tb * (float)n) + 1;
    float dx = (x1 - x0) / (float)n, dy = (y1 - y0) / (float)n;
    if (ib > n) ib = n;
    for (int i = ia; i <= ib; i++) blend(rgb, (int)(x0 + dx * (float)i), (int)(y0 + dy * (float)i), r, g, b, k);
}

#endif
