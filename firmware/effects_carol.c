/* "A Christmas Carol": the Ghost of Christmas Past pulls Scrooge by the hand over the rooftops and
 * through the streets of an industrial-age English city, seen through Scrooge's eyes.
 *
 * The city is never stored. It is a rule: streets every 20 units, a building in every block, and a
 * few numbers hashed from the block's position to decide its height, roof and kind. The picture is
 * made column by column by walking outward from the eye and asking the rule how high the city is at
 * each step (the "voxel space" method of early 1990s flight games), with one addition: a step up in
 * height is drawn as a wall with windows rather than as more roof.
 *
 * Like the other animations this has no hardware access and also builds on a computer.
 */
#include "effects.h"

#define W 64
#define H 64
#define P 20                    /* distance between streets */
#define ST 6                    /* width of a street */
#define ORG 2000                /* the flight happens around here, well away from zero */
#define SCALE 40.0f             /* pixels per unit of height at distance 1 */
#ifndef REFINE_Z
#define REFINE_Z 60.0f        /* building edges nearer than this are located exactly */
#define REFINE_FALL 1        /* ... including the far edges of roofs */
#define HALF_Z 90.0f         /* beyond this, every other column borrows its neighbour's sample */
#define GROW 0.085f          /* each step is this fraction of the distance already covered */
#endif
#define FAR 120.0f
#define AZ 40.743665f           /* sky pixels per radian: 256 to the full turn */
#define NSNOW 36
#define NSPARK 18
#define SPEED 0.26f             /* units flown per frame of FX_FRAME_MS: about 8 a second */
#define LOOK_AHEAD 7.0f         /* the eye is turned toward the point this far along the path */

enum { HOUSE, CHURCH, FACTORY, SQUARE };
enum { K_STREET, K_ROOF, K_CHIMNEY, K_STONE, K_SNOW, K_FLAT };

typedef struct { int bx, bz; uint32_t h; float base, base2; uint8_t type, ridge; } block;
typedef struct { float h, base, lx, lz; const block *b; uint8_t kind; } sample;

typedef struct {
    uint8_t zbuf[W * H];        /* how far away each pixel is, for the lamps and smoke drawn afterwards */
    block cache[16];
    float snow[NSNOW][2];
    float spark[NSPARK][2]; uint8_t spark_life[NSPARK];
    float u, yaw, roll, hor;    /* place along the path, and where the eye is turned */
    uint32_t t;
    int16_t moon_az, moon_el, moon_r2;      /* where the moon hangs (sky pixels) and how big it is */
    float eye_x, eye_z, eye_h;              /* where the eye last was, for the collision check on a computer */
    /* Santa's ride only */
    float clock, sx, sz, alt, pitch, heading;
} cstate;
typedef char cstate_fits[sizeof(cstate) <= FX_STATE_BYTES ? 1 : -1];
#define C ((cstate *)fx_state())

/* ---------------------------------------------------------------- small maths */
static inline uint8_t sat8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
static inline float fabs_(float v) { return v < 0 ? -v : v; }
static inline float fmax_(float a, float b) { return a > b ? a : b; }
static uint32_t hash2(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static float frnd(void) { return (float)(fx_rnd() & 0xFFFFu) / 65536.0f; }

static float fsin(float x)
{
    const float pi = 3.14159265f;
    while (x > pi) x -= 2 * pi;
    while (x < -pi) x += 2 * pi;
    if (x > pi / 2) x = pi - x;
    if (x < -pi / 2) x = -pi - x;
    float x2 = x * x;
    return x * (1.0f - x2 * (1.0f / 6.0f) * (1.0f - x2 * (1.0f / 20.0f) * (1.0f - x2 * (1.0f / 42.0f))));
}
static float fcos(float x) { return fsin(x + 1.57079633f); }

static float fatan2(float y, float x)
{
    float ax = fabs_(x), ay = fabs_(y), mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
    if (mx < 1e-9f) return 0;
    float a = mn / mx, s = a * a;
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = 1.57079637f - r;
    if (x < 0) r = 3.14159274f - r;
    return y < 0 ? -r : r;
}

/* ---------------------------------------------------------------- the city */
static const block *get_block(int bx, int bz)
{
    block *b = &C->cache[(unsigned)(bx * 7 + bz * 3) & 15u];
    if (b->bx == bx && b->bz == bz && b->h) return b;
    uint32_t h = hash2(bx, bz) | 1u;
    b->bx = bx; b->bz = bz; b->h = h;
    b->type = HOUSE;
    if ((h >> 4) % 17 == 0) b->type = SQUARE;
    if ((h >> 9) % 23 == 0) b->type = FACTORY;
    /* landmarks placed on purpose, relative to the flight path */
    int rx = bx - ORG / P, rz = bz - ORG / P;
    if (rx == 0 && rz == 5) b->type = CHURCH;           /* on the corner where the flight turns */
    if (rx == 3 && rz == 3) b->type = FACTORY;          /* passed at chimney height on the way back */
    if (rx == 1 && rz == 0) b->type = CHURCH;           /* its spire stands beside the dive into the street */
    if ((rx >= -1 && rx <= 0 && rz >= 0 && rz <= 4) || (rz >= 4 && rz <= 5 && rx >= 1 && rx <= 3)) {
        if (b->type != CHURCH) b->type = HOUSE;         /* the streets flown along are lined with houses */
    }
    b->ridge = (uint8_t)((h >> 13) & 1u);
    b->base = 9.0f + (float)((h >> 16) % 11);
    b->base2 = b->base + (float)((h >> 21) % 6) - 2.5f;
    if (b->type == CHURCH) { b->base = 13.0f; b->base2 = 13.0f; b->ridge = 1; }
    if (b->type == FACTORY) { b->base = 9.0f; b->base2 = 9.0f; }
    return b;
}

/* How high the city is at (wx, wz), and what is there. */
static void city(float wx, float wz, sample *s)
{
    int bx = (int)(wx * (1.0f / P)), bz = (int)(wz * (1.0f / P));
    float lx = wx - (float)(bx * P), lz = wz - (float)(bz * P);
    s->lx = lx; s->lz = lz; s->h = 0; s->base = 0; s->kind = K_STREET; s->b = 0;
    if (lx < ST || lz < ST) return;
    const block *b = get_block(bx, bz);
    s->b = b;
    if (b->type == SQUARE) { s->kind = K_SNOW; return; }
    float across = b->ridge ? lx : lz, along = b->ridge ? lz : lx;
    if (b->type == FACTORY) {
        if (lx >= 14.5f && lx < 17.0f && lz >= 14.5f && lz < 17.0f) { s->h = 36.0f; s->base = 36.0f; s->kind = K_CHIMNEY; return; }
        float saw = lz - (float)((int)(lz * 0.25f)) * 4.0f;        /* north-light roof: a row of little ridges */
        s->base = 9.0f; s->h = 9.0f + saw * 0.7f; s->kind = K_FLAT;
        return;
    }
    if (b->type == CHURCH) {
        float dx = fabs_(lx - 9.0f), dz = fabs_(lz - 9.0f), d = dx > dz ? dx : dz;
        if (d < 3.0f) {                                             /* tower, with a spire that narrows to a point */
            s->base = 30.0f; s->h = 30.0f + (d < 2.4f ? (2.4f - d) * 9.0f : 0.0f); s->kind = K_STONE;
            return;
        }
        if (lz < 9.0f) { s->kind = K_SNOW; return; }                /* churchyard */
        float rise = (7.0f - fabs_(across - 13.0f)) * 1.25f;
        s->base = 13.0f; s->h = 13.0f + (rise > 0 ? rise : 0); s->kind = K_ROOF;
        return;
    }
    float base = along < 13.0f ? b->base : b->base2;                /* two houses to a block, of different heights */
    float rise = (7.0f - fabs_(across - 13.0f)) * 0.75f;
    s->base = base; s->h = base + (rise > 0 ? rise : 0); s->kind = K_ROOF;
    if (fabs_(across - 13.0f) < 0.9f && (fabs_(along - 9.0f) < 0.9f || fabs_(along - 17.0f) < 0.9f)) { s->h += 3.0f; s->kind = K_CHIMNEY; }
}

/* warm light on the ground and walls from the two gas lamps of each block */
static float lamp_light(float lx, float lz)
{
    float ax = lx - 5.4f, az = lz - 12.5f, bx = lx - 12.5f, bz = lz - 5.4f;
    float d1 = ax * ax + az * az, d2 = bx * bx + bz * bz, d = d1 < d2 ? d1 : d2;
    return d > 60.0f ? 0.0f : 110.0f / (1.0f + d * 0.35f);
}

/* colour of the top of whatever is at a sample: street, snowy roof, chimney */
static void top_colour(const sample *s, float wx, float wz, int *rgb)
{
    int n = 0;
    switch (s->kind) {
    case K_STREET: case K_SNOW: {
        n = (int)(hash2((int)(wx * 2.0f), (int)(wz * 2.0f)) & 7u);
        float lx = s->lx, lz = s->lz;
        int r = 30 + n, g = 29 + n, b = 37 + n;                     /* wet cobbles */
        float edge = lx < ST ? (lx < 3.0f ? lx : ST - lx) : (lz < 3.0f ? lz : ST - lz);
        if (s->kind == K_SNOW || edge < 0.9f) { r = 118 + n * 2; g = 126 + n * 2; b = 150 + n * 2; }      /* snow swept to the sides */
        int l = (int)lamp_light(lx, lz);
        rgb[0] = r + l; rgb[1] = g + l * 7 / 10; rgb[2] = b + l * 3 / 10;
        break; }
    case K_ROOF: {
        float across = s->b->ridge ? s->lx : s->lz, d = across - 13.0f;
        if (fabs_(d) < 0.7f) { rgb[0] = 150; rgb[1] = 160; rgb[2] = 186; }      /* snow along the ridge */
        else if (d < 0) { rgb[0] = 112; rgb[1] = 122; rgb[2] = 152; }           /* snow on the side the moon is on */
        else { rgb[0] = 54; rgb[1] = 60; rgb[2] = 86; }                          /* and in shadow on the other */
        (void)n;
        break; }
    case K_FLAT:    rgb[0] = 62 + n; rgb[1] = 62 + n; rgb[2] = 78 + n; break;
    case K_STONE:   rgb[0] = 96; rgb[1] = 100; rgb[2] = 118; break;
    default:        rgb[0] = 62; rgb[1] = 40; rgb[2] = 34; break;               /* chimney pots */
    }
}

/* A strip of wall, one pixel wide. wall_setup works out what is the same all the way up it (which face,
 * which window column, the brick, the lamplight); wall_pixel then gives the colour at height wy. */
typedef struct { int r, g, b, shade, lamp, iu, snow_foot; float inv_storey, storey; uint32_t seed; uint8_t window_col, church, plain; } wall;

static void wall_setup(const sample *s, float wx, float wz, wall *w)
{
    const block *b = s->b;
    float lx = s->lx, lz = s->lz;
    /* which face of the block this is, from which edge is nearest; u runs along the wall */
    float dw = lx - ST, de = P - lx, ds = lz - ST, dn = P - lz, m = dw;
    int xface = 1;
    if (de < m) m = de;
    if (ds < m) { m = ds; xface = 0; }
    if (dn < m) { m = dn; xface = 0; }
    float u = xface ? wz : wx;
    int iu = (int)u, col = iu % 3;
    float fu = u - (float)iu;
    w->shade = xface ? 190 : 256;                                   /* walls facing along the street are darker */
    if (s->kind == K_CHIMNEY) { w->r = 70; w->g = 42; w->b = 36; }
    else if (b->type == CHURCH) { w->r = 84; w->g = 86; w->b = 100; }
    else if (b->type == FACTORY) { w->r = 78; w->g = 38; w->b = 32; }
    else { w->r = 62 + (int)(b->h & 15u); w->g = 40 + (int)((b->h >> 4) & 7u); w->b = 34; }      /* sooty brick, each block its own shade */
    w->church = b->type == CHURCH;
    w->plain = s->kind == K_CHIMNEY;
    w->storey = w->church ? 9.0f : 3.4f; w->inv_storey = 1.0f / w->storey;
    /* windows stand in a grid along the wall and up it: is this strip in a column of them? */
    w->window_col = w->church ? col == 1 : (col != 0 && (col == 1 ? fu > 0.25f : fu < 0.75f));
    w->iu = iu;
    w->seed = (uint32_t)(b->bx * 131 + iu / 3 + (xface ? 7777 : 0));
    w->lamp = (int)lamp_light(lx, lz);
    w->snow_foot = xface ? (dw < 1.0f || de < 1.0f) : 1;
}

static inline void wall_pixel(const sample *s, const wall *w, float wy, int *rgb)
{
    int r = w->r, g = w->g, bl = w->b, shade = w->shade;
    if (wy > s->base) { r = r * 3 / 4; g = g * 3 / 4; bl = bl * 3 / 4; }                 /* gable end above the eaves */
    else if (w->window_col && !w->plain) {
        int floor_ = (int)(wy * w->inv_storey);
        float fy = wy - (float)floor_ * w->storey;
        if (w->church ? (fy > 2.0f && fy < 7.5f) : (fy > 1.0f && fy < 2.7f)) {            /* lancets are tall and narrow */
            uint32_t h = hash2((int)w->seed, s->b->bz * 17 + floor_);
            int lit = (int)(h % 100u) < (w->church ? 85 : floor_ == 0 ? 55 : 30);
            if (lit) { r = 255; g = 186 + (int)(h >> 8 & 31u); bl = 70 + (int)(h >> 13 & 63u); shade = 256; }      /* candle and gas light */
            else { r = 20; g = 24; bl = 40; }
        }
    }
    if (wy < 7.0f && w->lamp) {                                     /* lamplight on the lower wall */
        int l = (int)((float)w->lamp * (1.0f - wy * (1.0f / 7.0f)));
        r += l; g += l * 7 / 10; bl += l / 4;
    }
    if (wy < 0.6f && w->snow_foot) { r = 100; g = 106; bl = 128; }                       /* snow drifted against the foot of the wall */
    rgb[0] = r * shade >> 8; rgb[1] = g * shade >> 8; rgb[2] = bl * shade >> 8;
}

/* ---------------------------------------------------------------- the flight */
/* (x, z, height) relative to ORG: down into a street, along it, round a corner, up over the roofs and back */
static const float path[][3] = {
    {3, 0, 17}, {3, 25, 6.5f}, {3, 55, 5.5f}, {3, 84, 6}, {4, 98, 6.5f}, {13, 103, 7}, {40, 103, 6}, {62, 103, 9},
    {80, 104, 23}, {96, 96, 34}, {101, 70, 39}, {97, 40, 37}, {84, 14, 34}, {60, -6, 34}, {34, -22, 33}, {12, -30, 30}, {3, -18, 25},
};
#define NPATH ((int)(sizeof path / sizeof path[0]))

static void path_at(float u, float *out)
{
    int i = (int)u;
    float f = u - (float)i, f2 = f * f, f3 = f2 * f;
    const float *p0 = path[(i + NPATH - 1) % NPATH], *p1 = path[i % NPATH], *p2 = path[(i + 1) % NPATH], *p3 = path[(i + 2) % NPATH];
    for (int k = 0; k < 3; k++)                                     /* a smooth curve through the waypoints */
        out[k] = 0.5f * (2.0f * p1[k] + (p2[k] - p0[k]) * f + (2.0f * p0[k] - 5.0f * p1[k] + 4.0f * p2[k] - p3[k]) * f2
                         + (3.0f * p1[k] - p0[k] - 3.0f * p2[k] + p3[k]) * f3);
    out[0] += (float)ORG; out[1] += (float)ORG;
}

void carol_init(void)
{
    for (unsigned i = 0; i < 16; i++) C->cache[i].h = 0;
    for (unsigned i = 0; i < NSNOW; i++) { C->snow[i][0] = (frnd() - 0.5f) * 60.0f; C->snow[i][1] = (frnd() - 0.5f) * 60.0f; }
    for (unsigned i = 0; i < NSPARK; i++) C->spark_life[i] = 0;
    float a[3], b[3];
    path_at(0.0f, a); path_at(0.05f, b);
    C->u = 0; C->yaw = fatan2(b[0] - a[0], b[1] - a[1]); C->roll = 0; C->hor = 26; C->t = 0;
    C->moon_az = 40; C->moon_el = 27; C->moon_r2 = 30;
}

#ifdef FX_HOST
/* for the preview program: how far the eye was above the city in the last frame, to check a flight never
 * clips a building */
float carol_u(void) { return C->u; }
float flight_clearance(void)
{
    sample s;
    city(C->eye_x, C->eye_z, &s);
    return C->eye_h - s.h;
}
float flight_clock(void) { return C->clock; }
#endif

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
static void soft_disc(uint8_t *rgb, float cx, float cy, float rad, int r, int g, int b, int k, int additive)
{
    float inv = 1.0f / (rad * rad);
    for (int y = (int)(cy - rad - 1); y <= (int)(cy + rad + 1); y++)
        for (int x = (int)(cx - rad - 1); x <= (int)(cx + rad + 1); x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d2 = (dx * dx + dy * dy) * inv;
            if (d2 >= 1.0f) continue;
            int a = (int)((1.0f - d2) * (float)k);
            if (additive) glow(rgb, x, y, r, g, b, a); else blend(rgb, x, y, r, g, b, a > 256 ? 256 : a);
        }
}
static void thick_line(uint8_t *rgb, float x0, float y0, float x1, float y1, float w0, float w1, int r, int g, int b, int k)
{
    int n = (int)fmax_(fabs_(x1 - x0), fabs_(y1 - y0)) + 1;
    for (int i = 0; i <= n; i++) {
        float f = (float)i / (float)n;
        soft_disc(rgb, x0 + (x1 - x0) * f, y0 + (y1 - y0) * f, (w0 + (w1 - w0) * f) * 0.5f + 0.4f, r, g, b, k * 3, 0);
    }
}

/* the sky behind everything in one column: smoky glow at the horizon, stars, the moon and a far skyline */
static void sky_column(uint8_t *rgb, int x, int y1, float az, float hor)
{
    int azi = (int)(az * AZ) & 255;
    /* a distant skyline: rooftops, spires, factory chimneys and one great dome */
    uint32_t sh = hash2(azi / 3, 4242);
    int top = 2 + (int)(sh % 4u), smoke = (sh >> 5) % 11u == 0;
    if (sh % 9u == 0 && azi % 3 == 1) top += 6;                     /* spire */
    if (smoke && azi % 3 == 0) top = 10;                            /* chimney */
    int ddx = ((azi - 150 + 128) & 255) - 128;
    if (ddx > -7 && ddx < 7) { int dome = 6 + (ddx * ddx < 36 ? (int)(6 - ddx * ddx / 6) : 0); if (ddx == 0) dome += 3; if (dome > top) top = dome; }
    const cstate *c = C;
    int mdx = ((azi - c->moon_az + 128) & 255) - 128;               /* the moon is this many pixels to the side */
    int r2 = c->moon_r2, halo = r2 * 6 + 20;
    for (int y = 0; y < y1; y++) {
        int e = (int)(hor - (float)y);
        int t = e > 40 ? 40 : e < 0 ? 0 : e;
        int r = 66 - 61 * t / 40, g = 40 - 33 * t / 40, b = 34 - 12 * t / 40;        /* furnace glow fading up into night */
        if (e < top) {
            r = 15; g = 13; b = 20;
            if (e > 0 && hash2(azi, e + 900) % 19u == 0) { r = 150; g = 100; b = 40; }      /* far windows */
        } else {
            if (e > 7) { uint32_t h = hash2(azi, e); if (h % 61u == 0) { int st = 90 + (int)(h >> 8 & 127u); r += st; g += st; b += st; } }     /* stars */
            if (mdx > -28 && mdx < 28) {
                int mdy = e - c->moon_el, md = mdx * mdx + mdy * mdy;
                if (md < r2) {
                    r = 236; g = 230; b = 196;
                    /* seas: darker patches, scaled with the moon */
                    if ((mdx + 2) * (mdx + 2) * 5 + (mdy - 1) * (mdy - 1) * 5 < r2
                        || (mdx - 3) * (mdx - 3) * 14 + (mdy + 3) * (mdy + 3) * 14 < r2) { r = 212; g = 206; b = 170; }
                } else if (md < halo) { int k = (halo - md) * 50 / halo; r += k; g += k; b += k * 3 / 4; }
            }
            if (smoke && e < top + 9 && ((azi + e / 2) % 3) == 0) { r += 16; g += 12; b += 12; }      /* smoke leaning in the wind */
        }
        put(rgb, x, y, r, g, b);
    }
}

static float fsqrt(float v)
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

/* Scrooge's arm in the wide sleeve of his nightshirt: a tapering band from (x0, y0), w0 wide, to the wrist
 * at (x1, y1), w1 wide. Drawn in one pass: lit along its upper edge, shaded below, with folds and a cuff. */
static void sleeve(uint8_t *rgb, float x0, float y0, float x1, float y1, float w0, float w1, const uint8_t *cloth, const uint8_t *cuff, float cuff_from)
{
    float dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy, inv = 1.0f / len2, invlen = 1.0f / fsqrt(len2);
    int xa = (int)((x0 < x1 ? x0 : x1) - w0 * 0.5f), xb = (int)((x0 > x1 ? x0 : x1) + w0 * 0.5f) + 1;
    int ya = (int)((y0 < y1 ? y0 : y1) - w0 * 0.5f), yb = (int)((y0 > y1 ? y0 : y1) + w0 * 0.5f) + 1;
    if (xa < 0) xa = 0;
    if (ya < 0) ya = 0;
    if (xb > W) xb = W;
    if (yb > H) yb = H;
    for (int y = ya; y < yb; y++)
        for (int x = xa; x < xb; x++) {
            float px = (float)x + 0.5f - x0, py = (float)y + 0.5f - y0;
            float f = (px * dx + py * dy) * inv;
            if (f < -0.05f || f > 1.0f) continue;
            float d = (px * dy - py * dx) * invlen, half = (w0 + (w1 - w0) * f) * 0.5f, ad = d < 0 ? -d : d;
            if (ad > half) continue;
            float e = d / half;                                     /* +1 on the upper edge, -1 on the lower */
            int lt = (int)(e * 44.0f);
            int r = cloth[0] + lt * cloth[0] / 150, g = cloth[1] + lt * cloth[1] / 150, b = cloth[2] + lt * cloth[2] / 150;
            float fold = f * 5.0f - (float)(int)(f * 5.0f);
            if (fold < 0.13f && f < cuff_from - 0.02f) { r = r * 2 / 3; g = g * 2 / 3; b = b * 2 / 3; }      /* folds across the cloth */
            if (f > cuff_from) { r = cuff[0] + lt / 3; g = cuff[1] + lt / 3; b = cuff[2] + lt / 3; }
            int a = (int)((half - ad) * 300.0f);
            blend(rgb, x, y, r, g, b, a > 256 ? 256 : a);
        }
}

/* ---------------------------------------------------------------- the walk outward, one column at a time */
typedef struct {
    uint8_t *rgb, *zbuf;
    float cam_h;
    /* per column: how far up the picture is filled, the height at the last step, and what stood there
     * (its colour is only worked out if some of it turns out to be visible) */
    float ybuf[W], hprev[W], pwx[W], pwz[W];
    sample prev[W];
} walk;

/* Take one step in a column: s is what stands at (wx, wz), a distance z out along the line of sight. */
static void column_step(walk *k, int col, const sample *s, float wx, float wz, float z, float hor)
{
    float invz = SCALE / z, zs = z * (1.0f / SCALE), yb = k->ybuf[col];
    int fog = (int)(z * (256.0f / FAR)), clear = 256 - fog, fr = 30 * fog, fg = 24 * fog, fb = 30 * fog, zq = (int)(z * 1.8f);
    if (zq > 254) zq = 254;
    /* 1: more of the surface we were already over (street or roof), as it stretches away */
    float ya = hor + (k->cam_h - k->hprev[col]) * invz;
    if (ya < yb) {
        int y0 = ya < 0 ? 0 : (int)ya, y1 = (int)yb, pc[3];
        if (y0 < y1) {
            top_colour(&k->prev[col], k->pwx[col], k->pwz[col], pc);
            uint8_t r = sat8((pc[0] * clear + fr) >> 8), g = sat8((pc[1] * clear + fg) >> 8), b = sat8((pc[2] * clear + fb) >> 8);
            uint8_t *px = k->rgb + (y0 * W + col) * 3, *zb = k->zbuf + y0 * W + col;
            for (int y = y0; y < y1; y++, px += W * 3, zb += W) { px[0] = r; px[1] = g; px[2] = b; *zb = (uint8_t)zq; }
        }
        yb = ya;
    }
    /* 2: a step up is a wall */
    if (s->h > k->hprev[col]) {
        float yt = hor + (k->cam_h - s->h) * invz;
        if (yt < yb) {
            int y0 = yt < 0 ? 0 : (int)yt, y1 = (int)yb;
            /* a roof rising gently away from the eye is roof, not a row of tiny walls */
            int slope = (s->kind == K_ROOF || s->kind == K_FLAT) && k->hprev[col] >= s->base - 0.05f;
            uint8_t *px = k->rgb + (y0 * W + col) * 3, *zb = k->zbuf + y0 * W + col;
            if (slope || !s->b) {
                int pc[3];
                top_colour(s, wx, wz, pc);
                uint8_t r = sat8((pc[0] * clear + fr) >> 8), g = sat8((pc[1] * clear + fg) >> 8), b = sat8((pc[2] * clear + fb) >> 8);
                for (int y = y0; y < y1; y++, px += W * 3, zb += W) { px[0] = r; px[1] = g; px[2] = b; *zb = (uint8_t)zq; }
            } else {
                wall wl;
                int c3[3], roofc[3], have_roof = 0;
                wall_setup(s, wx, wz, &wl);
                float wy = k->cam_h - ((float)y0 + 0.5f - hor) * zs;
                for (int y = y0; y < y1; y++, px += W * 3, zb += W, wy -= zs) {
                    if (wy <= s->h) wall_pixel(s, &wl, wy, c3);
                    else { if (!have_roof) { top_colour(s, wx, wz, roofc); have_roof = 1; } c3[0] = roofc[0]; c3[1] = roofc[1]; c3[2] = roofc[2]; }
                    px[0] = sat8((c3[0] * clear + fr) >> 8); px[1] = sat8((c3[1] * clear + fg) >> 8); px[2] = sat8((c3[2] * clear + fb) >> 8);
                    *zb = (uint8_t)zq;
                }
            }
            yb = yt;
        }
    }
    k->ybuf[col] = yb;
    k->hprev[col] = s->h;
    k->prev[col] = *s; k->pwx[col] = wx; k->pwz[col] = wz;
}

/* ---------------------------------------------------------------- the world from one eye point */
/* Draws the city, sky, lamps and smoke as seen from (cx, cz) at height cam_h, turned as c->yaw, c->roll and
 * c->hor say. `low`, if given, is the lowest row worth drawing in each column: whatever is below it will be
 * covered by something in the foreground, so the work is skipped. */
static void render_world(cstate *c, uint8_t *rgb, float cx, float cz, float cam_h, uint32_t t, const float *low)
{
    c->eye_x = cx; c->eye_z = cz; c->eye_h = cam_h;
    float fx = fsin(c->yaw), fz = fcos(c->yaw), rx = fz, rz = -fx;
    const float T = 32.0f / SCALE;                                  /* half the width of the view at distance 1 */

    walk w;
    w.rgb = rgb; w.zbuf = c->zbuf; w.cam_h = cam_h;
    for (int i = 0; i < W; i++) {
        w.ybuf[i] = low ? low[i] : (float)H; w.hprev[i] = 0; w.pwx[i] = cx; w.pwz[i] = cz;
        w.prev[i].kind = K_STREET; w.prev[i].lx = 3; w.prev[i].lz = 3; w.prev[i].b = 0; w.prev[i].h = 0; w.prev[i].base = 0;
    }
    for (unsigned i = 0; i < W * H; i++) c->zbuf[i] = 255;

    /* walk outward: fine steps close by, where a street is many pixels wide, longer ones far off in the murk */
    /* High over the roofs nothing can be in view for the first stretch: even the lowest line of sight has
     * not come down to rooftop height yet. Start the walk where it first could. */
    float z0 = (cam_h - 30.0f) * 0.85f;
    if (z0 < 0.6f) z0 = 0.6f;
    float zprev = z0 * 0.5f;
    for (float z = z0, dz = 0.45f; z < FAR; zprev = z, z += dz, dz = z * GROW > 0.45f ? z * GROW : 0.45f) {
        float ex = fx - rx * T, ez = fz - rz * T, kx = rx * T * (2.0f / W), kz = rz * T * (2.0f / W);
        int open = 0, fresh = 0;
        sample s;
        for (int col = 0; col < W; col++) {
            if (w.ybuf[col] <= 0) { fresh = 0; continue; }
            open = 1;
            float dirx = ex + kx * (float)col, dirz = ez + kz * (float)col;       /* this column's line of sight */
            float hor = c->hor + c->roll * (float)(col - 32);
            /* far off, where a building is only a few pixels wide and half lost in fog, every other column
             * borrows its neighbour's answer */
            if (z > HALF_Z && (col & 1) && fresh) fresh = 0;
            else { city(cx + dirx * z, cz + dirz * z, &s); fresh = 1; }
            /* A building's edge lies somewhere between the last step and this one. Near by, where a step is
             * several pixels, find it properly by halving the gap a few times: otherwise walls and roof edges
             * would jump from step to step as we move. */
            float diff = s.h - w.hprev[col];
            if ((diff > 0.7f || diff < -0.7f) && z < REFINE_Z && (diff > 0 || REFINE_FALL) && s.kind != K_CHIMNEY && w.prev[col].kind != K_CHIMNEY) {
                float lo = zprev, hi = z, was = w.hprev[col];
                sample m, edge = s;
                for (int i = z < 20.0f ? 4 : 2; i > 0; i--) {
                    float mid = (lo + hi) * 0.5f;
                    city(cx + dirx * mid, cz + dirz * mid, &m);
                    float dm = m.h - was;
                    if (diff > 0 ? dm > 0.35f : dm < -0.35f) { hi = mid; edge = m; } else lo = mid;
                }
                column_step(&w, col, &edge, cx + dirx * hi, cz + dirz * hi, hi, hor);
            }
            column_step(&w, col, &s, cx + dirx * z, cz + dirz * z, z, hor);
        }
        if (!open) break;
    }
    float *ybuf = w.ybuf;
    for (int col = 0; col < W; col++) {
        float hor = c->hor + c->roll * (float)(col - 32);
        float az = c->yaw + (float)(col - 32) * (T / 32.0f);
        if (az < 0) az += 6.2831853f * 4.0f;
        int y1 = ybuf[col] > (float)H ? H : (int)ybuf[col];
        sky_column(rgb, col, y1, az, hor);
    }

    /* gas lamps and factory smoke, hidden where a building stands in front */
    int bx0 = (int)cx / P, bz0 = (int)cz / P;
    for (int j = -3; j <= 3; j++)
        for (int i = -3; i <= 3; i++) {
            int bx = bx0 + i, bz = bz0 + j;
            const block *b = get_block(bx, bz);
            for (int k = 0; k < 2; k++) {
                float wx = (float)(bx * P) + (k ? 12.5f : 5.4f), wz = (float)(bz * P) + (k ? 5.4f : 12.5f);
                float ddx = wx - cx, ddz = wz - cz, zc = ddx * fx + ddz * fz, xc = ddx * rx + ddz * rz;
                if (zc < 0.8f || zc > 70.0f) continue;
                float px = 32.0f + xc * SCALE / zc, hor = c->hor + c->roll * (px - 32.0f), py = hor + (cam_h - 4.6f) * SCALE / zc;
                int ix = (int)px, iy = (int)py;
                if ((unsigned)ix >= W || (unsigned)iy >= H || c->zbuf[iy * W + ix] < (uint8_t)(zc * 1.8f - 1.0f)) continue;
                float rad = 9.0f / zc + 0.9f;
                if (rad > 5.0f) rad = 5.0f;
                int fade = 256 - (int)(zc * 2.4f);
                soft_disc(rgb, px, py, rad, 255, 196, 110, fade, 1);
                glow(rgb, ix, iy, 255, 230, 170, fade);
                float ground = hor + cam_h * SCALE / zc;            /* the post, down to the pavement */
                if (zc < 26.0f) for (int y = iy + 1; y < (int)ground && y < H; y++) blend(rgb, ix, y, 12, 12, 16, 200);
            }
            if (b->type == FACTORY) {                               /* smoke from the tall chimney, lit from below */
                for (int k = 0; k < 7; k++) {
                    float age = (float)k + (float)(t % 24u) * (1.0f / 24.0f);
                    float wx = (float)(bx * P) + 15.7f + age * 2.2f, wz = (float)(bz * P) + 15.7f + age * 0.6f, wy = 37.0f + age * 2.6f;
                    float ddx = wx - cx, ddz = wz - cz, zc = ddx * fx + ddz * fz, xc = ddx * rx + ddz * rz;
                    if (zc < 1.5f || zc > 110.0f) continue;
                    float px = 32.0f + xc * SCALE / zc, py = c->hor + c->roll * (px - 32.0f) + (cam_h - wy) * SCALE / zc;
                    int ix = (int)px, iy = (int)py;
                    if ((unsigned)ix >= W || (unsigned)iy >= H || c->zbuf[iy * W + ix] < (uint8_t)(zc * 1.8f - 2.0f)) continue;
                    float rad = (1.6f + age * 0.9f) * SCALE / zc * 0.55f + 0.8f;
                    int a = 150 - (int)(age * 18.0f);
                    soft_disc(rgb, px, py, rad > 9.0f ? 9.0f : rad, k < 2 ? 120 : 74, k < 2 ? 66 : 68, k < 2 ? 40 : 76, a, 0);
                }
            }
        }
}

/* ---------------------------------------------------------------- one frame */
void carol_frame(uint8_t *rgb)
{
    cstate *c = C;
    uint32_t t = c->t++;

    /* Where the eye is. The path is flown at a steady speed: `rate` is how many units of ground one unit
     * of the path's own measure covers here, and dividing by it evens out the long and short stretches. */
    float p[3], q[3];
    path_at(c->u, p); path_at(c->u + 0.02f, q);
    float rate = fsqrt((q[0] - p[0]) * (q[0] - p[0]) + (q[1] - p[1]) * (q[1] - p[1]) + (q[2] - p[2]) * (q[2] - p[2])) * 50.0f;
    if (rate < 4.0f) rate = 4.0f;
    float dt = fx_dt > 0.2f && fx_dt < 4.0f ? fx_dt : 1.0f;
    c->u += SPEED * dt / rate;
    if (c->u >= (float)NPATH) c->u -= (float)NPATH;
    path_at(c->u, p); path_at(c->u + LOOK_AHEAD / rate, q);          /* look toward where we are going */
    float want = fatan2(q[0] - p[0], q[1] - p[1]), dyaw = want - c->yaw;
    while (dyaw > 3.14159265f) dyaw -= 6.2831853f;
    while (dyaw < -3.14159265f) dyaw += 6.2831853f;
    c->yaw += dyaw * 0.16f * dt;
    c->roll += (dyaw * 1.0f - c->roll) * 0.08f * dt;                 /* bank into the turns, easing in and out */
    float climb = (q[2] - p[2]) / (fabs_(q[0] - p[0]) + fabs_(q[1] - p[1]) + 0.5f);
    float hor_want = 27.0f + climb * 26.0f - (p[2] - 6.0f) * 0.30f; /* look down when high, and along the dive or climb */
    c->hor += (hor_want - c->hor) * 0.10f * dt;

    float cx = p[0], cz = p[1], cam_h = p[2] + fsin((float)t * 0.07f) * 0.18f;
    render_world(c, rgb, cx, cz, cam_h, t, 0);

    /* snow rushing past: flakes spread outward from the point being flown toward */
    for (unsigned i = 0; i < NSNOW; i++) {
        float *f = c->snow[i], ox = f[0], oy = f[1];
        f[0] = f[0] * 1.075f - c->roll * 22.0f; f[1] = f[1] * 1.075f + 0.12f;
        float d2 = f[0] * f[0] + f[1] * f[1];
        if (d2 > 46.0f * 46.0f || d2 < 0.5f) { float a = frnd() * 6.2831853f, r0 = 2.0f + frnd() * 9.0f; f[0] = fsin(a) * r0; f[1] = fcos(a) * r0; continue; }
        int k = 40 + (int)(d2 * 0.14f);
        if (k > 230) k = 230;
        glow(rgb, 32 + (int)f[0], (int)c->hor + (int)f[1], 255, 255, 255, k);
        if (d2 > 300.0f) glow(rgb, 32 + (int)ox, (int)c->hor + (int)oy, 255, 255, 255, k / 3);        /* a short streak for the near ones */
    }

    /* the Ghost of Christmas Past, ahead and a little to the left, drawing us on */
    float gx = 24.0f + c->roll * 55.0f + fsin((float)t * 0.045f) * 1.5f, gy = 26.0f + fsin((float)t * 0.09f) * 1.6f - (c->hor - 26.0f) * 0.15f;
    float flick = 0.85f + 0.15f * fsin((float)t * 0.7f) * fsin((float)t * 0.23f);
    soft_disc(rgb, gx, gy - 10.0f, 8.0f, 255, 232, 180, (int)(120.0f * flick), 1);        /* the clear jet of light from its head */
    soft_disc(rgb, gx, gy + 1.0f, 10.0f, 150, 185, 255, 38, 1);                           /* and a paler shine all round it */
    for (int y = -6; y <= 10; y++) {                                                      /* robe: narrow at the shoulders, wide and wavering at the hem */
        float fr = (float)(y + 6) / 16.0f, half = 2.0f + fr * fr * 5.0f + (y > 6 ? fsin((float)t * 0.3f + (float)y) * 0.8f : 0.0f);
        float lean = fr * fr * 2.5f;                                                      /* streaming back toward us on the right */
        for (int x = (int)(gx - half + lean); x <= (int)(gx + half + lean); x++) {
            float e = fabs_(((float)x - gx - lean) / half);
            int hem = y > 7 ? 110 + (int)(fsin((float)x * 1.7f + (float)t * 0.4f) * 60.0f) : 215;
            int a = (int)((1.0f - e * e * 0.6f) * (float)hem);
            blend(rgb, x, (int)gy + y, 226 - (int)(e * 50.0f), 236 - (int)(e * 34.0f), 255, a > 256 ? 256 : a);
        }
    }
    thick_line(rgb, gx - 2.0f, gy - 0.5f, gx + 2.5f, gy - 0.5f, 1.0f, 1.0f, 255, 214, 110, 80);        /* its shining belt */
    soft_disc(rgb, gx, gy - 8.5f, 2.6f, 255, 250, 235, 330, 0);                                         /* head, seen from behind */
    thick_line(rgb, gx - 1.0f, gy - 7.5f, gx + 2.2f, gy - 3.0f, 2.2f, 1.0f, 244, 244, 255, 70);         /* long white hair */
    thick_line(rgb, gx - 2.0f, gy - 5.0f, gx - 6.0f, gy - 1.5f, 1.2f, 1.0f, 236, 242, 255, 80);         /* left arm, holding a sprig of holly */
    put(rgb, (int)gx - 7, (int)gy - 3, 30, 150, 60); put(rgb, (int)gx - 8, (int)gy - 2, 30, 150, 60); put(rgb, (int)gx - 7, (int)gy - 2, 220, 30, 40);
    /* its right arm reaches back to the hand it holds: ours */
    float hx = gx + 9.0f + fsin((float)t * 0.07f) * 0.8f, hy = gy + 6.5f + fsin((float)t * 0.13f) * 0.8f;
    thick_line(rgb, gx + 2.0f, gy - 5.0f, hx, hy, 1.3f, 1.0f, 236, 242, 255, 85);
    /* Scrooge's arm stretches up from the corner of the picture: the wide sleeve of his nightshirt,
     * folds across it, a cuff, and his hand closed round the ghost's */
    float ax = 64.0f + c->roll * 20.0f, ay = 69.0f, wx_ = hx + 5.0f, wy_ = hy + 4.5f;
    static const uint8_t nightshirt[3] = { 150, 141, 130 }, nightshirt_cuff[3] = { 226, 220, 206 };
    sleeve(rgb, ax, ay, wx_, wy_, 15.0f, 5.0f, nightshirt, nightshirt_cuff, 0.92f);
    thick_line(rgb, wx_ - 1.2f, wy_ - 1.2f, hx + 0.6f, hy + 0.6f, 3.6f, 3.0f, 216, 160, 128, 90);     /* the back of his hand */
    thick_line(rgb, hx - 1.4f, hy + 1.2f, hx + 1.4f, hy - 1.4f, 1.6f, 1.6f, 236, 184, 150, 85);       /* fingers, closed over the ghost's */
    soft_disc(rgb, hx - 0.8f, hy - 0.8f, 1.3f, 255, 255, 250, 300, 0);                                /* its small bright hand shows between them */
    soft_disc(rgb, hx, hy, 4.0f, 255, 240, 200, 70, 1);
    /* motes of light fall away behind the ghost */
    if ((t & 1u) == 0) { unsigned i = (t / 2u) % NSPARK; c->spark[i][0] = gx + (frnd() - 0.5f) * 8.0f; c->spark[i][1] = gy + 4.0f + frnd() * 7.0f; c->spark_life[i] = 34; }
    for (unsigned i = 0; i < NSPARK; i++) {
        if (!c->spark_life[i]) continue;
        c->spark_life[i]--;
        c->spark[i][0] += (c->spark[i][0] - 32.0f) * 0.03f + 0.25f; c->spark[i][1] += 0.30f;
        glow(rgb, (int)c->spark[i][0], (int)c->spark[i][1], 255, 240, 190, c->spark_life[i] * 6);
    }
}

/* ================================================================ Santa's sleigh ride */
/* Seen through Santa's eyes: he heaves the sack into the sleigh, climbs in, takes up the reins, and the
 * reindeer run down the street and lift the sleigh up over the roofs toward the moon.
 *
 * The city behind is the same one as in the carol. The sleigh and the team are drawn in front of it from a
 * simple model: every part has a place (x to the right, y up from the ground under the runners, u forward
 * along the sleigh from its back board) and is drawn at the size its distance from the eye gives it. The eye
 * moves through that model too, so walking up to the sleigh and sitting down in it need no special cases. */
#define VC 30.0f                /* the row of the picture straight ahead of the eye */
#define RIDE_SECONDS 45.0f
#define SEAT_U 1.2f             /* where Santa's eyes are along the sleigh once he is sitting */
#define DASH_U 2.2f             /* the curved front board */

typedef struct { float ue, eh, ox, oy, liftk; int dim; } sview;      /* eye along the sleigh and above the ground; shake; how far the team has reared up */

static float smooth(float x) { return x <= 0 ? 0 : x >= 1 ? 1 : x * x * (3.0f - 2.0f * x); }
static float bump(float x) { return x <= -1 || x >= 1 ? 0 : (1 - x * x) * (1 - x * x); }
static inline int dimmed(int v, int dim) { return v * dim >> 8; }

/* where the point (x, y, u) of the sleigh or team falls on the picture, and how many pixels a unit is there */
static int sproj(const sview *v, float x, float y, float u, float *px, float *py, float *s)
{
    float z = u - v->ue;
    if (z < 0.22f) return 0;
    if (u > 3.0f) y += v->liftk * (u - 3.0f);           /* the team pitches up ahead of the sleigh at take-off */
    *s = SCALE / z;
    *px = 32.0f + v->ox + x * *s;
    *py = VC + v->oy + (v->eh - y) * *s;
    return 1;
}

static void thin_line(uint8_t *rgb, float x0, float y0, float x1, float y1, int r, int g, int b, int k)
{
    int n = (int)fmax_(fabs_(x1 - x0), fabs_(y1 - y0)) + 1;
    float dx = (x1 - x0) / (float)n, dy = (y1 - y0) / (float)n;
    for (int i = 0; i <= n; i++, x0 += dx, y0 += dy) blend(rgb, (int)x0, (int)y0, r, g, b, k);
}

/* a line in the model, thick or thin as its distance makes it */
static void limb(uint8_t *rgb, const sview *v, float xa, float ya, float ua, float xb, float yb, float ub, float width, int r, int g, int b)
{
    float ax, ay, as, bx, by, bs;
    if (!sproj(v, xa, ya, ua, &ax, &ay, &as) || !sproj(v, xb, yb, ub, &bx, &by, &bs)) return;
    float w0 = width * as, w1 = width * bs;
    r = dimmed(r, v->dim); g = dimmed(g, v->dim); b = dimmed(b, v->dim);
    if (w0 < 1.5f && w1 < 1.5f) thin_line(rgb, ax, ay, bx, by, r, g, b, w0 < 0.7f ? 150 : 256);
    else thick_line(rgb, ax, ay, bx, by, w0, w1, r, g, b, 90);
}

static void blob(uint8_t *rgb, const sview *v, float x, float y, float u, float radius, int r, int g, int b)
{
    float px, py, s;
    if (!sproj(v, x, y, u, &px, &py, &s)) return;
    float rad = radius * s;
    if (rad < 0.75f) { blend(rgb, (int)px, (int)py, dimmed(r, v->dim), dimmed(g, v->dim), dimmed(b, v->dim), 256); return; }
    soft_disc(rgb, px, py, rad + 0.3f, dimmed(r, v->dim), dimmed(g, v->dim), dimmed(b, v->dim), 700, 0);
}

/* One reindeer seen from behind: rump and tail, legs going, and beyond them the neck, head and antlers.
 * `ph` is where it is in its stride and `run` how hard it is going (0 standing still, 1 at full gallop). */
static void reindeer(uint8_t *rgb, const sview *v, float x, float u, float ph, float run, int lead)
{
    float bob = run * 0.07f * fsin(ph), nod = run * 0.05f * fsin(ph + 1.2f);
    float px, py, s;
    if (!sproj(v, x, 1.1f, u, &px, &py, &s)) return;
    /* legs: the far pair first, then the near pair, each foot lifting in turn */
    for (int k = 0; k < 2; k++) {
        float side = k ? 0.14f : -0.14f, up = run * 0.34f * fmax_(0.0f, fsin(ph + 3.14159f + (float)k * 1.3f));
        limb(rgb, v, x + side, 0.85f + bob, u + 0.8f, x + side * (1.0f - up), up, u + 0.8f + up * 0.5f, 0.10f, 70, 46, 28);
    }
    for (int k = 0; k < 2; k++) {
        float side = k ? 0.18f : -0.18f, up = run * 0.34f * fmax_(0.0f, fsin(ph + (float)k * 1.3f));
        limb(rgb, v, x + side, 0.85f + bob, u, x + side * (1.0f + up * 0.4f), up, u - up * 0.4f, 0.12f, 92, 60, 34);
    }
    /* neck and head, further forward and so a little smaller */
    limb(rgb, v, x, 1.2f + bob, u + 0.55f, x, 1.66f + bob + nod, u + 0.95f, 0.2f, 104, 70, 40);
    for (int k = -1; k <= 1; k += 2) {                  /* antlers, with a tine each way */
        float e = (float)k;
        limb(rgb, v, x + 0.07f * e, 1.78f + bob + nod, u + 0.95f, x + 0.36f * e, 2.24f + bob + nod, u + 0.95f, 0.05f, 226, 208, 166);
        limb(rgb, v, x + 0.22f * e, 2.02f + bob + nod, u + 0.95f, x + 0.20f * e, 2.40f + bob + nod, u + 0.95f, 0.04f, 226, 208, 166);
        limb(rgb, v, x + 0.30f * e, 2.16f + bob + nod, u + 0.95f, x + 0.50f * e, 2.10f + bob + nod, u + 0.95f, 0.04f, 226, 208, 166);
        limb(rgb, v, x + 0.10f * e, 1.74f + bob + nod, u + 0.95f, x + 0.22f * e, 1.80f + bob + nod, u + 0.95f, 0.05f, 110, 74, 42);     /* ears */
    }
    blob(rgb, v, x, 1.70f + bob + nod, u + 0.95f, 0.15f, 120, 82, 48);
    if (lead) {                                         /* the leader's nose lights the way */
        float hx, hy, hs;
        if (sproj(v, x, 1.66f + bob + nod, u + 1.1f, &hx, &hy, &hs)) {
            soft_disc(rgb, hx, hy, hs * 0.9f + 2.5f, 255, 40, 24, 170, 1);
            soft_disc(rgb, hx, hy, hs * 0.2f + 1.0f, 255, 90, 60, 250, 1);
        }
    }
    /* rump, darker underneath, with a pale tail and the red harness strap across the back */
    blob(rgb, v, x, 1.1f + bob, u, 0.34f, 126, 86, 48);
    blob(rgb, v, x, 0.98f + bob, u, 0.25f, 100, 66, 38);
    blob(rgb, v, x, 1.18f + bob, u, 0.15f, 238, 226, 204);
    limb(rgb, v, x - 0.30f, 1.36f + bob, u + 0.05f, x + 0.30f, 1.36f + bob, u + 0.05f, 0.07f, 214, 30, 30);
    if (s > 7.0f) { blob(rgb, v, x - 0.30f, 1.36f + bob, u + 0.05f, 0.05f, 250, 210, 90); blob(rgb, v, x + 0.30f, 1.36f + bob, u + 0.05f, 0.05f, 250, 210, 90); }
}

/* An upright board across the sleigh at u, arched higher in the middle: the back board and the front one.
 * Red, shaded toward its edges and foot, with a gold rim along the top. */
static void board(uint8_t *rgb, const sview *v, float u, float halfw, float ybot, float ytop_mid, float ytop_edge, float lift)
{
    float px, py, s;
    if (!sproj(v, 0, lift, u, &px, &py, &s)) return;
    int xa = (int)(px - halfw * s), xb = (int)(px + halfw * s) + 1;
    float rim = fmax_(1.0f, s * 0.07f);
    for (int x = xa < 0 ? 0 : xa; x < (xb > W ? W : xb); x++) {
        float xw = ((float)x + 0.5f - px) / (halfw * s);
        if (xw < -1.0f || xw > 1.0f) continue;
        float top = py - (ytop_edge + (ytop_mid - ytop_edge) * (1.0f - xw * xw)) * s, bot = py - ybot * s;
        int shade = 256 - (int)(xw * xw * 96.0f);
        for (int y = top < 0 ? 0 : (int)top; y < (int)bot && y < H; y++) {
            float d = (float)y - top;
            float fy = d / (bot - top + 1.0f);
            if (d < rim || (s > 9.0f && fy > 0.26f && fy < 0.26f + rim * 0.5f / (bot - top + 1.0f) && xw > -0.8f && xw < 0.8f))
                put(rgb, x, y, dimmed(232, v->dim), dimmed(186, v->dim), dimmed(70, v->dim));
            else {
                int k = shade - (int)(fy * 80.0f);
                if (fy > 0.38f && fy < 0.86f && xw > -0.74f && xw < 0.74f) k -= 34;      /* a sunk panel */
                put(rgb, x, y, dimmed(160 * k >> 8, v->dim), dimmed(18 * k >> 8, v->dim), dimmed(24 * k >> 8, v->dim));
            }
        }
    }
}

/* the sack: a great round bag, lighter where the light catches it, patched, and tied at the neck */
static void sack(uint8_t *rgb, const sview *v, float x, float y, float u, float turn)
{
    float px, py, s;
    if (!sproj(v, x, y, u, &px, &py, &s)) return;
    float R = 0.44f * s, kx = fsin(turn), ky = -fcos(turn);          /* the neck points this way */
    soft_disc(rgb, px, py, R + 0.4f, dimmed(120, v->dim), dimmed(80, v->dim), dimmed(44, v->dim), 900, 0);
    soft_disc(rgb, px - R * 0.28f, py - R * 0.30f, R * 0.62f, dimmed(160, v->dim), dimmed(112, v->dim), dimmed(64, v->dim), 200, 0);
    soft_disc(rgb, px + R * 0.36f, py + R * 0.30f, R * 0.30f, dimmed(86, v->dim), dimmed(110, v->dim), dimmed(70, v->dim), 330, 0);       /* a green patch */
    soft_disc(rgb, px + kx * R * 1.02f, py + ky * R * 1.02f, R * 0.30f + 0.5f, dimmed(136, v->dim), dimmed(94, v->dim), dimmed(52, v->dim), 700, 0);
    thick_line(rgb, px + kx * R * 0.82f - ky * R * 0.24f, py + ky * R * 0.82f + kx * R * 0.24f,
               px + kx * R * 0.82f + ky * R * 0.24f, py + ky * R * 0.82f - kx * R * 0.24f, fmax_(1.0f, R * 0.14f), fmax_(1.0f, R * 0.14f),
               dimmed(240, v->dim), dimmed(200, v->dim), dimmed(80, v->dim), 90);                                                         /* the cord */
}

static void parcel(uint8_t *rgb, const sview *v, float x, float y, float u, float half, int r, int g, int b)
{
    float px, py, s;
    if (!sproj(v, x, y, u, &px, &py, &s)) return;
    int h = (int)(half * s + 0.5f);
    for (int yy = -h; yy <= h; yy++)
        for (int xx = -h; xx <= h; xx++) {
            int ribbon = xx == 0 || yy == 0;
            put(rgb, (int)px + xx, (int)py + yy, dimmed(ribbon ? 250 : r, v->dim), dimmed(ribbon ? 220 : g, v->dim), dimmed(ribbon ? 110 : b, v->dim));
        }
}

static void mitten(uint8_t *rgb, float x, float y, int left)
{
    soft_disc(rgb, x, y, 3.5f, 30, 96, 52, 800, 0);                     /* green, to show against the red */
    soft_disc(rgb, x + (left ? 2.6f : -2.6f), y - 1.6f, 1.7f, 30, 96, 52, 800, 0);        /* thumb */
    soft_disc(rgb, x - 0.8f, y - 1.0f, 1.6f, 60, 140, 84, 220, 0);
}

void santa_init(void)
{
    cstate *c = C;
    for (unsigned i = 0; i < 16; i++) c->cache[i].h = 0;
    for (unsigned i = 0; i < NSNOW; i++) { c->snow[i][0] = (frnd() - 0.5f) * 70.0f; c->snow[i][1] = (frnd() - 0.5f) * 70.0f; }
    for (unsigned i = 0; i < NSPARK; i++) c->spark_life[i] = 0;
    c->t = 0; c->clock = 0;
    c->sx = (float)ORG + 3.0f; c->sz = (float)ORG + 12.0f;              /* in the middle of a street of houses */
    c->alt = 0; c->pitch = 0; c->heading = 0; c->yaw = 0; c->roll = 0; c->hor = VC;
    c->moon_az = 0; c->moon_el = 22; c->moon_r2 = 34;                   /* dead ahead, framed by the housetops at the end of the street */
}

void santa_frame(uint8_t *rgb)
{
    cstate *c = C;
    uint32_t t = c->t++;
    float dt = fx_dt > 0.2f && fx_dt < 4.0f ? fx_dt : 1.0f, ds = dt * ((float)FX_FRAME_MS / 1000.0f);
    c->clock += ds;
    if (c->clock >= RIDE_SECONDS) { santa_init(); c->clock = ds; }
    float T = c->clock;

    /* ---- the story, as a handful of quantities that each ease from 0 to 1 at its moment */
    float throw_ = (T - 2.8f) / 1.1f;                   /* the sack in the air */
    float boarded = smooth((T - 4.7f) / 2.7f);          /* walking up and sitting down */
    float going = smooth((T - 8.9f) / 4.2f);            /* the team getting up to speed */
    float risen = smooth((T - 12.6f) / 9.5f);           /* leaving the ground and climbing */
    float away = smooth((T - 41.0f) / 3.5f);            /* the last climb toward the moon */
    float weave = smooth((T - 20.0f) / 3.0f) * (1.0f - smooth((T - 39.0f) / 2.0f));

    float speed = 15.0f * going - 2.0f * smooth((T - 20.0f) / 4.0f) + 4.0f * away;
    float alt = 42.0f * risen - 9.0f * bump((T - 30.5f) / 3.2f) + 30.0f * away;
    float climb = (alt - c->alt) / ds;
    c->alt = alt;
    float pitch_want = speed > 1.0f ? (climb / speed) * SCALE * 0.9f : 0.0f;       /* in rows of the picture */
    if (pitch_want > 26.0f) pitch_want = 26.0f;
    c->pitch += (pitch_want - c->pitch) * 0.06f * dt;
    float heading = 0.42f * weave * fsin((T - 20.0f) * (6.2831853f / 13.0f));
    float turn = (heading - c->heading) / ds;
    c->heading = heading;
    c->roll += (-turn * 0.5f - c->roll) * 0.1f * dt;    /* lean into the turns */
    c->sx += speed * fsin(heading) * ds; c->sz += speed * fcos(heading) * ds;

    /* ---- where Santa's eyes are in the sleigh, and so in the world */
    float gallop = (float)t * 0.55f;
    float on_ground = 1.0f - smooth(alt / 1.5f);
    sview v;
    v.ue = -2.2f + (SEAT_U + 2.2f) * boarded;
    v.eh = 1.75f + 0.62f * fsin(boarded * 3.14159f) - 0.15f * boarded;              /* up over the side, then down onto the seat */
    v.ox = (1.0f - boarded) * fsin(T * 1.3f) * 0.6f + fsin(boarded * 6.2832f) * 1.5f * (boarded < 1.0f);
    v.oy = going * on_ground * fsin(gallop * 2.0f) * 0.7f - 3.0f * risen * (1.0f - away);
    v.liftk = (pitch_want - c->pitch) / SCALE;
    v.dim = 256 - (int)(70.0f * risen);                 /* lamplight on the ground, moonlight in the air */
    float thump = T > 3.9f && T < 6.0f ? -0.07f * fcos((T - 3.9f) * 18.0f) / (1.0f + (T - 3.9f) * (T - 3.9f) * 40.0f) : 0.0f;     /* the sleigh rocks as the sack lands */

    c->moon_r2 = (int16_t)(34.0f + 34.0f * risen + 70.0f * away);       /* the moon swells as the sleigh makes for it */
    float fxw = fsin(heading), fzw = fcos(heading);
    c->yaw = heading;
    c->hor = VC + c->pitch + v.oy;
    float low[W];
    for (int x = 0; x < W; x++) low[x] = (float)H;
    {   /* once the front board is close it hides the bottom of the picture: no need to draw the city there */
        float px, py, s;
        if (sproj(&v, 0, 0, DASH_U, &px, &py, &s) && s > 20.0f)
            for (int x = 0; x < W; x++) {
                float xw = ((float)x + 0.5f - px) / (0.72f * s);
                if (xw > -1.0f && xw < 1.0f) { float top = py - (0.92f + 0.22f * (1.0f - xw * xw)) * s + 1.0f; if (top < low[x]) low[x] = top < 1.0f ? 1.0f : top; }
            }
    }
    render_world(c, rgb, c->sx + (v.ue - SEAT_U) * fxw, c->sz + (v.ue - SEAT_U) * fzw,
                 alt + v.eh + going * on_ground * fsin(gallop * 2.0f) * 0.03f, t, low);

    /* ---- snow: drifting down while standing, streaming past once under way */
    float rush = speed * (1.0f / 15.0f);
    if (rush > 1.0f) rush = 1.0f;
    for (unsigned i = 0; i < NSNOW; i++) {
        float *f = c->snow[i], ox = f[0], oy = f[1];
        f[0] = f[0] * (1.0f + 0.07f * rush * dt) + fsin((float)i + T * 0.7f) * 0.08f - c->roll * 18.0f;
        f[1] = f[1] * (1.0f + 0.07f * rush * dt) + 0.24f * (1.0f - rush) * dt;
        float d2 = f[0] * f[0] + f[1] * f[1];
        if (d2 > 48.0f * 48.0f || f[1] > 36.0f || (rush > 0.3f && d2 < 0.5f)) {
            if (rush > 0.3f) { float a = frnd() * 6.2831853f, r0 = 2.0f + frnd() * 9.0f; f[0] = fsin(a) * r0; f[1] = fcos(a) * r0; }
            else { f[0] = (frnd() - 0.5f) * 70.0f; f[1] = -34.0f; }
            continue;
        }
        int k = rush > 0.3f ? 40 + (int)(d2 * 0.14f) : 150;
        if (k > 230) k = 230;
        glow(rgb, 32 + (int)f[0], (int)VC + (int)f[1], 255, 255, 255, k);
        if (rush > 0.5f && d2 > 300.0f) glow(rgb, 32 + (int)ox, (int)VC + (int)oy, 255, 255, 255, k / 3);
    }

    /* ---- the team, furthest first: Rudolph alone in front, then four pairs */
    float run = going > 0.02f ? 0.35f + 0.65f * going : 0.0f;
    reindeer(rgb, &v, 0.0f, 13.9f, gallop + 0.9f, run, 1);
    for (int pair = 3; pair >= 0; pair--) {
        float u = 4.7f + 2.3f * (float)pair;
        limb(rgb, &v, 0.0f, 0.95f, u - 1.2f, 0.0f, 0.95f, u + 1.3f, 0.05f, 60, 40, 26);          /* the pole between them */
        reindeer(rgb, &v, -0.47f, u, gallop + (float)pair * 1.7f, run, 0);
        reindeer(rgb, &v, 0.47f, u, gallop + (float)pair * 1.7f + 2.1f, run, 0);
    }
    limb(rgb, &v, 0.0f, 0.95f, DASH_U + 0.3f, 0.0f, 0.95f, 3.6f, 0.05f, 60, 40, 26);

    /* ---- the sleigh, far end first: runners, front board, sides, seat, load, back board */
    for (int k = -1; k <= 1; k += 2) {
        float e = 0.62f * (float)k;
        limb(rgb, &v, e, 0.05f + thump, -0.35f, e, 0.05f + thump, 2.7f, 0.06f, 200, 160, 60);
        limb(rgb, &v, e, 0.05f + thump, 2.7f, e, 0.8f + thump, 3.15f, 0.06f, 200, 160, 60);          /* curling up at the front */
        limb(rgb, &v, e, 0.05f + thump, 0.2f, e, 0.45f + thump, 0.2f, 0.06f, 150, 118, 44);
        limb(rgb, &v, e, 0.05f + thump, 1.9f, e, 0.45f + thump, 1.9f, 0.06f, 150, 118, 44);
    }
    board(rgb, &v, DASH_U, 0.72f, 0.42f, 1.14f, 0.92f, thump);
    for (int k = -1; k <= 1; k += 2)
        limb(rgb, &v, 0.72f * (float)k, 0.92f + thump, DASH_U, 0.72f * (float)k, 1.18f + thump, 0.0f, 0.09f, 150, 18, 24);
    board(rgb, &v, 0.95f, 0.64f, 0.45f, 0.80f, 0.80f, thump);            /* the seat */

    /* the sack: held, swung back, thrown in an arc, and then lying behind the seat */
    float sack_x = 0, sack_y, sack_u, sack_turn = 0;
    int thrown = throw_ >= 1.0f;
    if (throw_ < 0) {
        float back = smooth((T - 2.2f) / 0.6f);
        sack_u = v.ue + 1.05f - 0.25f * back; sack_y = v.eh - 1.0f + 0.03f * fsin(T * 2.0f) - 0.4f * back;
        sack_turn = 0.15f * fsin(T * 2.0f);
    } else if (!thrown) {
        float u0 = v.ue + 0.8f, y0 = v.eh - 1.4f;
        sack_u = u0 + (0.5f - u0) * throw_; sack_y = y0 + (1.14f - y0) * throw_ + 1.65f * 4.0f * throw_ * (1.0f - throw_);
        sack_turn = throw_ * 5.0f;
    } else { sack_u = 0.5f; sack_y = 1.14f + thump; sack_turn = 0.5f; }
    if (thrown || sack_u > 0.0f) sack(rgb, &v, sack_x, sack_y, sack_u, sack_turn);
    if (thrown) { parcel(rgb, &v, -0.52f, 1.22f + thump, 0.30f, 0.15f, 40, 150, 70); parcel(rgb, &v, 0.54f, 1.16f + thump, 0.36f, 0.12f, 60, 90, 210); }
    board(rgb, &v, 0.0f, 0.72f, 0.42f, 1.34f, 1.18f, thump);
    if (!thrown && sack_u <= 0.0f) sack(rgb, &v, sack_x, sack_y, sack_u, sack_turn);

    /* a puff of snow where the sack lands; later, spray from the hooves */
    if (T >= 3.9f && T - ds < 3.9f)
        for (unsigned i = 0; i < NSPARK; i++) { float px, py, s; if (sproj(&v, (frnd() - 0.5f) * 1.2f, 1.2f, 0.4f, &px, &py, &s)) { c->spark[i][0] = px; c->spark[i][1] = py; c->spark_life[i] = (uint8_t)(10 + (fx_rnd() & 15u)); } }
    if (going > 0.15f && on_ground > 0.3f && (t & 1u) == 0) {
        float px, py, s;
        unsigned i = (t / 2u) % NSPARK;
        if (sproj(&v, (frnd() < 0.5f ? -0.6f : 0.6f), 0.05f, 4.4f, &px, &py, &s)) { c->spark[i][0] = px; c->spark[i][1] = py; c->spark_life[i] = 9; }
    }
    for (unsigned i = 0; i < NSPARK; i++) {
        if (!c->spark_life[i]) continue;
        c->spark_life[i]--;
        c->spark[i][0] += (c->spark[i][0] - 32.0f) * 0.06f; c->spark[i][1] += T < 8.0f ? -0.25f : 0.5f;
        glow(rgb, (int)c->spark[i][0], (int)c->spark[i][1], 255, 255, 255, c->spark_life[i] * 14);
    }

    /* ---- Santa's arms: red sleeves, white fur cuffs, green mittens */
    static const uint8_t coat[3] = { 196, 26, 30 }, fur[3] = { 244, 244, 248 };
    if (T < 4.3f) {                                     /* holding the sack by its neck, then flinging it */
        float px, py, s, hy = 70.0f, spread = 4.5f;
        if (throw_ < 0.2f && sproj(&v, sack_x, sack_y, sack_u, &px, &py, &s)) hy = py - 0.44f * s * (throw_ < 0 ? 1.0f : 0.4f);
        float follow = smooth((throw_ - 0.2f) / 0.55f);
        if (throw_ >= 0.2f) { hy = 30.0f + 44.0f * follow; spread = 9.0f + 6.0f * follow; }
        if (hy < 68.0f) {
            sleeve(rgb, 3.0f, 70.0f, 32.0f - spread - 1.5f, hy + 2.5f, 15.0f, 7.0f, coat, fur, 0.82f);
            sleeve(rgb, 61.0f, 70.0f, 32.0f + spread + 1.5f, hy + 2.5f, 15.0f, 7.0f, coat, fur, 0.82f);
            mitten(rgb, 32.0f - spread, hy, 1); mitten(rgb, 32.0f + spread, hy, 0);
        }
    } else if (T > 7.1f) {                              /* the reins: up into view, one sharp flick, then steady */
        float up = smooth((T - 7.2f) / 0.9f), flick = T > 8.4f && T < 8.9f ? fsin((T - 8.4f) * 6.2832f) : 0.0f;
        float hy = 58.0f + 14.0f * (1.0f - up) - 5.0f * flick + going * fsin(gallop * 2.0f + 0.5f) * 0.9f + v.oy;
        for (int k = -1; k <= 1; k += 2) {
            float hx = 32.0f + 11.0f * (float)k, ex, ey, es;
            if (sproj(&v, 0.47f * (float)k, 1.5f, 5.5f, &ex, &ey, &es)) {        /* each rein runs out to the nearest pair, sagging a little */
                float mx = (hx + ex) * 0.5f, my = (hy + ey) * 0.5f + 2.5f - 3.0f * flick;
                thin_line(rgb, hx, hy - 2.0f, mx, my, 64, 40, 24, 256); thin_line(rgb, mx, my, ex, ey, 64, 40, 24, 256);
            }
            sleeve(rgb, 32.0f + 30.0f * (float)k, 72.0f, hx + 1.5f * (float)k, hy + 3.0f, 15.0f, 7.0f, coat, fur, 0.80f);
            mitten(rgb, hx, hy, k < 0);
        }
    }

    /* ---- fade in at the start and out at the end */
    float light = smooth(T / 0.9f) * (1.0f - smooth((T - 43.4f) / 1.3f));
    if (light < 0.999f) { int k = (int)(light * 256.0f); for (unsigned i = 0; i < W * H * 3; i++) rgb[i] = (uint8_t)(rgb[i] * k >> 8); }
}
