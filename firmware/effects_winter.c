/* Five more Christmas scenes, none of them seen from a moving eye: a snow globe, frost growing on a window,
 * a sweater being knitted, a glass bauble, and the northern lights over a cabin.
 *
 * Like the other animation files this touches no hardware and also builds on a computer. */
#include "effects.h"
#include "effects_draw.h"

static float frnd(void) { return (float)(fx_rnd() & 0xFFFFu) / 65536.0f; }

/* smooth noise along a line, 0..1 */
static float vnoise(float x)
{
    int i = (int)x;
    if ((float)i > x) i--;
    float f = x - (float)i;
    float a = (float)(hash2(i, 77) & 0xFFFFu) * (1.0f / 65535.0f), b = (float)(hash2(i + 1, 77) & 0xFFFFu) * (1.0f / 65535.0f);
    return a + (b - a) * (f * f * (3.0f - 2.0f * f));
}

/* a point of light at a place between pixels, shared among the four it lies over */
static void splat(uint8_t *rgb, float x, float y, int r, int g, int b, int k)
{
    x -= 0.5f; y -= 0.5f;
    int ix = (int)x, iy = (int)y;
    if ((float)ix > x) ix--;
    if ((float)iy > y) iy--;
    float fx = x - (float)ix, fy = y - (float)iy, fk = (float)k;
    glow(rgb, ix, iy, r, g, b, (int)(fk * (1 - fx) * (1 - fy)));
    glow(rgb, ix + 1, iy, r, g, b, (int)(fk * fx * (1 - fy)));
    glow(rgb, ix, iy + 1, r, g, b, (int)(fk * (1 - fx) * fy));
    glow(rgb, ix + 1, iy + 1, r, g, b, (int)(fk * fx * fy));
}

#define NFLAKE 150
#define NDROP 6
#define NPUFF 6
typedef struct {
    uint8_t mat[H][W];                      /* what is at each place inside the globe */
    uint8_t occ[H][W / 8];                  /* where a flake has come to rest */
    struct { float x, y, vx, vy, ph; uint8_t rest, kind; } f[NFLAKE];
    float time, spin, stir;                 /* time since the last shake; how fast the water turns; how rough it is */
    int8_t turn;
} globe_t;
#define NTIP 72
typedef struct { float x, y, ang, left, gap, curl, clear; uint8_t level, alive, side; } tip_t;
typedef struct {
    uint8_t ice[H][W];                      /* how white the glass is here */
    uint8_t hit[H][W];                      /* 253..255 where a crystal has grown, by how fine a branch it is; else 0 */
    tip_t tip[NTIP];                        /* the growing ends */
    struct { float x, y, v; uint8_t life; } drop[NDROP];
    float time, since, next_seed, melt;
    uint32_t t;
    uint8_t phase, seeds;
} frost_t;
typedef struct { uint32_t row, t; float prog, shift; } knit_t;
typedef struct { float time; uint32_t t; } bauble_t;
typedef struct {
    float time, next_star, sx, sy, svx, svy, slife;
    uint32_t t;
    struct { float x, y, r, life; } puff[NPUFF];
} aurora_t;
typedef union { globe_t globe; frost_t frost; knit_t knit; bauble_t bauble; aurora_t aurora; } wstate;
typedef char wstate_fits[sizeof(wstate) <= FX_STATE_BYTES ? 1 : -1];
#define WS ((wstate *)fx_state())

/* ================================================================ 1: the snow globe
 * A cottage, a fir tree and a lamp under a glass dome on a wooden base. Every so often the globe is picked
 * up and shaken. The flakes are particles in the water: the water turns and tumbles, they are carried with
 * it, and as it comes to rest they sink and settle on whatever is below them. */
enum { M_SKY, M_SNOW, M_WALL, M_DOOR, M_WIN, M_ROOF, M_CHIM, M_TREE, M_TREESNOW, M_TRUNK, M_POLE, M_LAMP, M_STAR };
#define GCX 32.0f
#define GCY 26.0f
#define GR 24.0f
#define BASE_TOP 45
#define SHAKE_EVERY 600.0f
#define SHAKE_FOR 40.0f

static float globe_ground(int x) { float d = (float)(x - 32); return 38.5f - 1.2f * fsin((float)(x - 12) * 0.11f) + 0.004f * d * d; }

static int globe_fir(int x, int y)
{
    float dx = fabs_((float)(x - 42));
    return (y >= 31 && y <= 37 && dx <= ((float)y - 30.0f) * 0.95f) || (y >= 26 && y <= 32 && dx <= ((float)y - 25.0f) * 0.8f)
        || (y >= 21 && y <= 27 && dx <= ((float)y - 20.3f) * 0.65f);
}

static uint8_t globe_mat(int x, int y)
{
    float g = globe_ground(x);
    if (y >= 23 && y <= 30) {               /* the gable: wall, with a thick edge of snow along each slope */
        float hw = ((float)y - 22.0f) * 1.1f, dx = fabs_((float)(x - 25));
        if (dx <= hw) return dx > hw - 2.2f ? M_ROOF : M_WALL;
    }
    if (x >= 29 && x <= 30 && y >= 21 && y <= 26) return y == 21 ? M_ROOF : M_CHIM;
    if (x >= 19 && x <= 31 && y >= 31 && (float)y < g + 1.0f) {
        if (x >= 24 && x <= 26 && y >= 34) return M_DOOR;
        if (y >= 32 && y <= 34 && ((x >= 20 && x <= 22) || (x >= 28 && x <= 30))) return M_WIN;
        return M_WALL;
    }
    if (x == 42 && y == 20) return M_STAR;
    if (globe_fir(x, y)) return !globe_fir(x, y - 1) && (hash2(x, y) & 3u) ? M_TREESNOW : M_TREE;
    if (x == 42 && y >= 38 && (float)y < g) return M_TRUNK;
    if (x >= 12 && x <= 14 && y == 27) return M_POLE;
    if (x >= 12 && x <= 14 && y >= 28 && y <= 29) return M_LAMP;
    if (x == 13 && y >= 30 && (float)y < g) return M_POLE;
    return (float)y >= g ? M_SNOW : M_SKY;
}

static int globe_full(const globe_t *c, int x, int y)
{
    if ((unsigned)x >= W || y < 0) return 0;
    if (y >= BASE_TOP) return 1;
    return c->mat[y][x] != M_SKY || ((c->occ[y][x >> 3] >> (x & 7)) & 1);
}

static void globe_init(void)
{
    globe_t *c = &WS->globe;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) c->mat[y][x] = globe_mat(x, y);
        for (int x = 0; x < W / 8; x++) c->occ[y][x] = 0;
    }
    for (int i = 0; i < NFLAKE; i++) {
        float x, y, dx, dy;
        do { x = 9.0f + frnd() * 46.0f; y = 3.0f + frnd() * 36.0f; dx = x - GCX; dy = y - GCY; }
        while (dx * dx + dy * dy > (GR - 2.0f) * (GR - 2.0f) || c->mat[(int)y][(int)x] != M_SKY);
        c->f[i].x = x; c->f[i].y = y; c->f[i].vx = 0; c->f[i].vy = 0; c->f[i].ph = frnd() * 6.28f;
        c->f[i].rest = 0; c->f[i].kind = (uint8_t)(fx_rnd() & 255u);
    }
    c->time = SHAKE_EVERY - 170.0f;         /* the first shake comes a few seconds in */
    c->spin = 0.02f; c->stir = 0; c->turn = 1;
}

/* the colour of a place inside the globe */
static void globe_colour(const globe_t *c, int x, int y, int *r, int *g, int *b)
{
    uint32_t h = hash2(x, y);
    float t = c->time, lit = 0.86f + 0.14f * fsin(t * 0.21f) * fsin(t * 0.13f + 1.0f);       /* the lamps inside flicker a little */
    switch (c->mat[y][x]) {
    case M_SNOW: {
        float d = (float)y - globe_ground(x), k = d < 1.0f ? 1.0f : 0.88f - 0.035f * d;
        /* the light from the two windows and the lamp lies warm on the snow */
        float wa = 1.0f - ((float)((x - 25) * (x - 25)) * 0.012f + d * d * 0.05f), wl = 1.0f - ((float)((x - 13) * (x - 13)) * 0.04f + d * d * 0.08f);
        if (wa < 0) wa = 0;
        if (wl < 0) wl = 0;
        float w = (wa * 0.55f + wl * 0.6f) * lit;
        *r = (int)(190.0f * k + 60.0f * w); *g = (int)(206.0f * k + 26.0f * w); *b = (int)(236.0f * k - 40.0f * w);
        break; }
    case M_WALL: { int v = (int)(h & 15u) - 8; *r = 124 + v; *g = 58 + v / 2; *b = 40 + v / 2; if (((y & 1) == 0) && ((x + y) & 3) == 0) { *r -= 26; *g -= 14; *b -= 10; } break; }
    case M_DOOR: *r = 58; *g = 34; *b = 20; break;
    case M_WIN: *r = (int)(255.0f * lit); *g = (int)(200.0f * lit); *b = (int)(88.0f * lit); break;
    case M_ROOF: if (y < H - 1 && c->mat[y + 1][x] == M_WALL) { *r = 150; *g = 172; *b = 214; } else { *r = 232; *g = 240; *b = 252; } break;
    case M_CHIM: *r = 96; *g = 48; *b = 38; break;
    case M_TREE: {
        int v = (int)(h & 15u);
        *r = 10 + v / 2; *g = 62 + v; *b = 36 + v / 2;
        if ((h >> 8) % 6u == 0) {           /* a light on the tree */
            static const uint8_t col[4][3] = { { 255, 60, 40 }, { 255, 200, 70 }, { 90, 150, 255 }, { 255, 240, 220 } };
            const uint8_t *q = col[(h >> 12) & 3u];
            float tw = 0.55f + 0.45f * fsin(t * (0.10f + (float)((h >> 16) & 7u) * 0.012f) + (float)(h & 63u));
            *r = (int)((float)q[0] * tw); *g = (int)((float)q[1] * tw); *b = (int)((float)q[2] * tw);
        }
        break; }
    case M_TREESNOW: *r = 222; *g = 234; *b = 250; break;
    case M_TRUNK: *r = 70; *g = 44; *b = 26; break;
    case M_POLE: *r = 40; *g = 44; *b = 54; break;
    case M_LAMP: *r = (int)(255.0f * lit); *g = (int)(218.0f * lit); *b = (int)(140.0f * lit); break;
    case M_STAR: { float tw = 0.7f + 0.3f * fsin(t * 0.25f); *r = (int)(255.0f * tw); *g = (int)(226.0f * tw); *b = (int)(100.0f * tw); break; }
    default: {                              /* night sky, lighter toward the ground, and a few stars */
        float u = (float)(y - 2) * (1.0f / 36.0f);
        *r = 6 + (int)(16.0f * u); *g = 10 + (int)(32.0f * u); *b = 32 + (int)(64.0f * u);
        if (h % 43u == 0 && y < 26) { int s = 60 + (int)((h >> 9) & 127u); s = s * (int)(200.0f + 55.0f * fsin(t * 0.1f + (float)(h & 31u))) / 256; *r += s; *g += s; *b += s; }
        break; }
    }
}

/* the wooden base, which moves with the globe */
static int globe_base(int x, int y, int *r, int *g, int *b)
{
    if (y < BASE_TOP || y > 59) return 0;
    float hw = y >= 58 ? 23.0f : 17.5f + (float)(y - BASE_TOP) * 0.33f, dx = (float)x + 0.5f - 32.0f;
    if (fabs_(dx) > hw) return 0;
    float k = (dx + 7.0f) * (1.0f / 27.0f);
    k = 1.0f - k * k;
    k = 0.45f + 0.55f * (k < 0 ? 0 : k);      /* turned wood: a band of light down it, left of the middle */
    if (y <= 46) { *r = (int)(224.0f * k); *g = (int)(176.0f * k); *b = (int)(80.0f * k); }                   /* the brass ring the glass sits in */
    else if (y >= 58) { k *= y == 58 ? 1.15f : 0.8f; *r = (int)(84.0f * k); *g = (int)(40.0f * k); *b = (int)(24.0f * k); }
    else {
        if (y == 57) k *= 0.7f;
        *r = (int)(128.0f * k); *g = (int)(54.0f * k); *b = (int)(30.0f * k);
        if (x >= 26 && x <= 37 && y >= 50 && y <= 53) {         /* a little brass plate with writing too small to read */
            *r = y == 50 ? 236 : 196; *g = y == 50 ? 200 : 152; *b = y == 50 ? 110 : 62;
            if (y >= 51 && y <= 52 && x >= 28 && x <= 35 && ((x + y) & 1)) { *r = 110; *g = 80; *b = 30; }
        }
    }
    return 1;
}

static void globe_frame(uint8_t *rgb)
{
    globe_t *c = &WS->globe;
    float dt = fx_dt;
    c->time += dt;
    if (c->time >= SHAKE_EVERY) {           /* picked up: everything that had settled is in the water again */
        c->time -= SHAKE_EVERY; c->turn = (int8_t)-c->turn;
        for (int y = 0; y < H; y++) for (int x = 0; x < W / 8; x++) c->occ[y][x] = 0;
        for (int i = 0; i < NFLAKE; i++) c->f[i].rest = 0;
    }
    int ox = 0, oy = 0;
    if (c->time < SHAKE_FOR) {
        float env = fsin(3.14159f * c->time * (1.0f / SHAKE_FOR)), sx = 3.4f * fsin(c->time * 0.95f) * env, sy = -2.6f * env;
        ox = (int)(sx + (sx < 0 ? -0.5f : 0.5f)); oy = (int)(sy - 0.5f);
        c->spin += ((float)c->turn * 0.19f * env - c->spin) * 0.2f * dt;
        c->stir = env;
    } else {
        c->spin *= 1.0f - dt * (1.0f / 80.0f);
        c->stir *= 1.0f - dt * (1.0f / 30.0f);
    }

    /* ---- the flakes */
    int carried = c->spin > 0.03f || c->spin < -0.03f;
    for (int i = 0; i < NFLAKE; i++) {
        if (c->f[i].rest) continue;
        float rx = c->f[i].x - GCX, ry = c->f[i].y - GCY;
        float fall = 0.05f + 0.10f * (float)c->f[i].kind * (1.0f / 255.0f);
        float ux = -ry * c->spin + 0.05f * fsin(c->time * 0.09f + c->f[i].ph), uy = rx * c->spin;
        if (c->stir > 0.02f) { ux += (frnd() - 0.5f) * 2.6f * c->stir; uy += (frnd() - 0.5f) * 2.6f * c->stir - 0.2f * c->stir; }
        c->f[i].vx += (ux - c->f[i].vx) * 0.14f * dt;
        c->f[i].vy += (uy + fall - c->f[i].vy) * 0.14f * dt;
        c->f[i].x += c->f[i].vx * dt; c->f[i].y += c->f[i].vy * dt;
        rx = c->f[i].x - GCX; ry = c->f[i].y - GCY;
        float d2 = rx * rx + ry * ry, lim = GR - 1.7f;
        if (d2 > lim * lim) {               /* the glass: it slides along it */
            float d = fsqrt(d2), vn = (c->f[i].vx * rx + c->f[i].vy * ry) / d;
            c->f[i].x = GCX + rx * lim / d; c->f[i].y = GCY + ry * lim / d;
            if (vn > 0) { c->f[i].vx -= vn * rx / d; c->f[i].vy -= vn * ry / d; }
        }
        int ix = (int)c->f[i].x, iy = (int)c->f[i].y;
        if (globe_full(c, ix, iy)) { c->f[i].y -= 1.0f; c->f[i].vy = -0.1f; continue; }      /* carried into something: it rides up over it */
        if (!globe_full(c, ix, iy + 1) || c->f[i].vy <= 0) continue;
        if (carried) { c->f[i].vy = -0.4f * c->f[i].vy; continue; }                           /* the water is still turning: it cannot settle yet */
        if (iy + 1 < BASE_TOP && c->mat[iy + 1][ix] == M_SKY) {                             /* on top of other flakes: it rolls off a heap */
            int dir = (c->f[i].kind & 1) ? 1 : -1;
            if (!globe_full(c, ix + dir, iy + 1) && !globe_full(c, ix + dir, iy)) { c->f[i].x += (float)dir; continue; }
            if (!globe_full(c, ix - dir, iy + 1) && !globe_full(c, ix - dir, iy)) { c->f[i].x -= (float)dir; continue; }
            /* fresh snow lies two flakes deep at most: one that lands on more than that sinks into it */
            if (iy + 2 < BASE_TOP && c->mat[iy + 2][ix] == M_SKY) { c->f[i].rest = 1; c->f[i].x = (float)ix + 0.5f; c->f[i].y = (float)iy + 1.5f; continue; }
        }
        c->f[i].rest = 1; c->f[i].x = (float)ix + 0.5f; c->f[i].y = (float)iy + 0.5f;
        c->occ[iy][ix >> 3] |= (uint8_t)(1u << (ix & 7));
    }

    /* ---- the room, the base, and what is inside the glass */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int lx = x - ox, ly = y - oy, r, g, b;
            float dx = (float)lx + 0.5f - GCX, dy = (float)ly + 0.5f - GCY;
            if (dx * dx + dy * dy < GR * GR && ly < BASE_TOP) globe_colour(c, lx, ly, &r, &g, &b);
            else if (!globe_base(lx, ly, &r, &g, &b)) {
                float hx = (float)(x - 32), hy = (float)(y - 28), halo = 1.0f - (hx * hx + hy * hy) * (1.0f / 1700.0f);
                if (halo < 0) halo = 0;
                r = 8 + y / 8 + (int)(6.0f * halo); g = 7 + y / 10 + (int)(14.0f * halo); b = 13 - y / 16 + (int)(30.0f * halo);
                if (y >= 58) {              /* the table it stands on, darker where the base shades it */
                    float sx = (float)(x - 32) * (1.0f / 30.0f), shade = 0.55f + 0.45f * (sx * sx > 1.0f ? 1.0f : sx * sx);
                    int v = (int)(hash2(x / 7, y) & 3u), k = (int)(shade * (float)(250 - (y - 58) * 18));
                    r = (64 + v) * k / 256; g = (38 + v) * k / 256; b = 22 * k / 256;
                }
            }
            uint8_t *p = rgb + (y * W + x) * 3;
            p[0] = sat8(r); p[1] = sat8(g); p[2] = sat8(b);
        }
    soft_disc(rgb, 13.5f + (float)ox, 29.0f + (float)oy, 5.5f, 255, 190, 90, 80, 1);
    for (int i = 0; i < NFLAKE; i++) {
        float x = c->f[i].x + (float)ox, y = c->f[i].y + (float)oy;
        if (c->f[i].rest) put(rgb, (int)x, (int)y, 244, 248, 255);
        else splat(rgb, x, y, 236, 242, 255, 130 + c->f[i].kind / 2);
    }

    /* ---- the glass itself: thicker-looking toward the edge, with the room's light caught in it */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int ly = y - oy;
            float dx = (float)(x - ox) + 0.5f - GCX, dy = (float)ly + 0.5f - GCY, d2 = dx * dx + dy * dy;
            if (ly >= BASE_TOP || d2 >= (GR + 0.6f) * (GR + 0.6f)) continue;
            float d = fsqrt(d2), rr = d * (1.0f / GR);
            if (d > GR - 0.9f) { blend(rgb, x, y, 176, 204, 236, 120); continue; }
            float e = smooth((rr - 0.76f) * (1.0f / 0.24f));
            blend(rgb, x, y, 150, 184, 226, (int)(e * e * 80.0f));
            float dir = (-dx - dy) * 0.7071f / (d + 0.01f);                    /* how nearly this is the upper left of the dome */
            float hl = bump((rr - 0.80f) * (1.0f / 0.11f)) * smooth((dir - 0.55f) * 2.5f);
            if (hl > 0.01f) glow(rgb, x, y, 255, 255, 255, (int)(hl * 190.0f));
            hl = bump((rr - 0.90f) * (1.0f / 0.07f)) * smooth((-dir - 0.72f) * 4.0f);
            if (hl > 0.01f) glow(rgb, x, y, 150, 184, 255, (int)(hl * 80.0f));
        }
    soft_disc(rgb, 22.5f + (float)ox, 13.5f + (float)oy, 2.6f, 255, 255, 255, 150, 1);
}

/* ================================================================ 2: frost on the window
 * A window seen from outside on a cold night: a candle on the sill within, and the lights of a tree out of
 * focus behind it. Frost grows over the glass, and then the warmth of the candle melts it away.
 *
 * The frost is grown, not drawn. A crystal starts somewhere on the cold frame, most often in a corner, and
 * its tip creeps across the glass, wandering a little. Every couple of pixels it puts out a side shoot, to
 * the left and to the right in turn, and each shoot does the same on a smaller scale. A tip stops when it
 * runs into ice that is already there, so the ferns fit round one another and no two windows are alike. */
#define PX0 3
#define PX1 60
#define PY0 3
#define PY1 56
#define FLAME_X 18.0f
#define FLAME_Y 37.0f
#define SEEDS 34

static void frost_clear(frost_t *c)
{
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { c->ice[y][x] = 0; c->hit[y][x] = 0; }
    for (int i = 0; i < NDROP; i++) c->drop[i].life = 0;
    for (int i = 0; i < NTIP; i++) c->tip[i].alive = 0;
    c->seeds = 0; c->next_seed = 0; c->melt = 0;
}

static void frost_init(void)
{
    frost_t *c = &WS->frost;
    frost_clear(c);
    c->time = 0; c->since = 0; c->t = 0; c->phase = 0;
}

static void frost_tip(frost_t *c, float x, float y, float ang, float len, int level)
{
    for (int i = 0; i < NTIP; i++)
        if (!c->tip[i].alive) {
            tip_t *q = &c->tip[i];
            q->x = x; q->y = y; q->ang = ang; q->left = len; q->gap = 1.2f + frnd(); q->curl = (frnd() - 0.5f) * (level ? 0.03f : 0.07f);
            q->clear = 1.6f; q->level = (uint8_t)level; q->alive = 1; q->side = (uint8_t)(fx_rnd() & 1u);
            return;
        }
}

static void frost_grow(frost_t *c, float dt)
{
    int growing = 0;
    for (int i = 0; i < NTIP; i++) {
        tip_t *q = &c->tip[i];
        if (!q->alive) continue;
        growing = 1;
        float v = (q->level == 0 ? 0.30f : q->level == 1 ? 0.22f : 0.17f) * dt;
        q->ang += (q->curl + (frnd() - 0.5f) * 0.10f) * v;
        int ox = (int)q->x, oy = (int)q->y;
        q->x += fcos(q->ang) * v; q->y += fsin(q->ang) * v; q->left -= v; q->gap -= v; q->clear -= v;
        int ix = (int)q->x, iy = (int)q->y;
        if (ix < PX0 || ix > PX1 || iy < PY0 || iy > PY1 || q->left <= 0) { q->alive = 0; continue; }
        if (ix != ox || iy != oy) {
            if (c->hit[iy][ix]) { if (q->clear <= 0) { q->alive = 0; continue; } }      /* ran into ice (once it is clear of the stem it grew from) */
            else { c->hit[iy][ix] = (uint8_t)(255 - q->level); if (c->ice[iy][ix] < 80) c->ice[iy][ix] = 80; }
        }
        if (q->gap <= 0 && q->level < 2 && q->left > 2.5f) {
            q->side ^= 1u;
            float len = q->level == 0 ? 2.0f + q->left * 0.42f : 1.2f + q->left * 0.38f;
            if (len > 13.0f) len = 13.0f;
            frost_tip(c, q->x, q->y, q->ang + (q->side ? 1.0f : -1.0f) * (0.95f + frnd() * 0.2f), len, q->level + 1);
            q->gap = 1.9f + frnd() * 0.8f;
        }
    }
    if (c->seeds < SEEDS && c->since > c->next_seed) {
        float x, y, ang, len;
        if (c->seeds < 4) {                 /* the four corners first */
            int right = c->seeds == 1 || c->seeds == 2, top = c->seeds >= 2;
            x = right ? (float)PX1 + 0.5f : (float)PX0 + 0.5f; y = top ? (float)PY0 + 0.5f : (float)PY1 + 0.5f;
            ang = (top ? 0.785f : -0.785f) + (frnd() - 0.5f) * 0.6f;
            if (right) ang = 3.14159f - ang;
            len = 30.0f + frnd() * 16.0f;
        } else {                            /* then anywhere along the frame, the bottom most of all */
            unsigned e = fx_rnd() % 5u;
            float u = 0.08f + frnd() * 0.84f;
            if (e < 2) { x = (float)PX0 + u * (float)(PX1 - PX0); y = (float)PY1 + 0.5f; ang = -1.5708f; }
            else if (e == 2) { x = (float)PX0 + 0.5f; y = (float)PY0 + u * (float)(PY1 - PY0); ang = 0; }
            else if (e == 3) { x = (float)PX1 + 0.5f; y = (float)PY0 + u * (float)(PY1 - PY0); ang = 3.14159f; }
            else { x = (float)PX0 + u * (float)(PX1 - PX0); y = (float)PY0 + 0.5f; ang = 1.5708f; }
            ang += (frnd() - 0.5f) * 1.3f;
            len = 14.0f + frnd() * 22.0f;
        }
        frost_tip(c, x, y, ang, len, 0);
        c->seeds++; c->next_seed = c->since + 4.0f + frnd() * 9.0f;
        growing = 1;
    }
    if ((!growing && c->seeds >= SEEDS) || c->since > 520.0f) { c->phase = 2; c->since = 0; for (int i = 0; i < NTIP; i++) c->tip[i].alive = 0; }
}

static void frost_frame(uint8_t *rgb)
{
    frost_t *c = &WS->frost;
    float dt = fx_dt;
    c->time += dt; c->since += dt; c->t++;
    float t = c->time;

    /* ---- what the ice is doing */
    if (c->phase == 0 && c->since > 40.0f) { c->phase = 1; c->since = 0; }
    else if (c->phase == 1) frost_grow(c, dt);
    else if (c->phase == 2 && c->since > 95.0f) { c->phase = 3; c->since = 0; c->melt = 0; }
    else if (c->phase == 3) {
        c->melt += 0.26f * dt;
        if (c->melt > 66.0f) { frost_clear(c); c->phase = 0; c->since = 0; }
    }
    int rime = c->phase == 1 ? (int)(18.0f * smooth(c->since * (1.0f / 380.0f))) : c->phase == 2 ? 18 : 0;
    for (int y = PY0; y <= PY1; y++)
        for (int x = PX0; x <= PX1; x++) {
            uint8_t *ice = &c->ice[y][x];
            if (c->phase == 3) {            /* the thaw spreads out from the candle, unevenly */
                float dx = (float)x - FLAME_X, dy = (float)y - FLAME_Y, reach = c->melt - (float)(hash2(x / 2, y / 2) & 7u);
                if (reach > 0 && dx * dx + dy * dy < reach * reach) { *ice = (uint8_t)(*ice > 9 ? *ice - 9 : 0); if (!*ice) c->hit[y][x] = 0; }
                continue;
            }
            if (c->phase == 0) continue;
            if (c->hit[y][x]) { if (*ice < 250) *ice = (uint8_t)(*ice + 6); continue; }
            /* next to a crystal the glass mists over, and near the frame a fine rime creeps in from the edge */
            int n = (x > PX0 && c->hit[y][x - 1]) + (x < PX1 && c->hit[y][x + 1]) + (y > PY0 && c->hit[y - 1][x]) + (y < PY1 && c->hit[y + 1][x]);
            int ex = x - PX0 < PX1 - x ? x - PX0 : PX1 - x, ey = y - PY0 < PY1 - y ? y - PY0 : PY1 - y, e = ex < ey ? ex : ey;
            int target = n * 20 + (e < 7 ? (7 - e) * rime + (int)(hash2(x, y) & 15u) * rime / 18 : 0);
            if (*ice < target && (c->t & 1u)) (*ice)++;
        }
    if (c->phase == 3) {                    /* drops run down the glass from where it is thawing */
        for (int i = 0; i < NDROP; i++) {
            if (!c->drop[i].life) {
                if (fx_rnd() % 14u) continue;
                float a = frnd() * 6.283f, x = FLAME_X + c->melt * fcos(a), y = FLAME_Y + c->melt * fsin(a);
                if (x < (float)PX0 + 1 || x > (float)PX1 - 1 || y < (float)PY0 + 1 || y > (float)PY1 - 8 || c->ice[(int)y][(int)x] < 70) continue;
                c->drop[i].x = x; c->drop[i].y = y; c->drop[i].v = 0.12f; c->drop[i].life = (uint8_t)(50u + (fx_rnd() & 31u));
            } else {
                c->drop[i].v += 0.012f * dt; c->drop[i].y += c->drop[i].v * dt; c->drop[i].x += (frnd() - 0.5f) * 0.25f;
                int x = (int)c->drop[i].x, y = (int)c->drop[i].y;
                if (--c->drop[i].life == 0 || y >= PY1 || x <= PX0 || x >= PX1) { c->drop[i].life = 0; continue; }
                c->ice[y][x] = (uint8_t)(c->ice[y][x] / 3);          /* and leave a clear track */
                if (c->ice[y][x] < 40) c->hit[y][x] = 0;
            }
        }
    }

    /* ---- the room behind the glass */
    float fl = 0.82f + 0.18f * fsin(t * 0.37f) * fsin(t * 0.23f + 0.7f);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            p[0] = (uint8_t)(14 + y * 2 / 5); p[1] = (uint8_t)(8 + y / 5); p[2] = (uint8_t)(8 + y / 12);
        }
    {   /* the tree's lights, far out of focus */
        static const uint8_t lamp[11][5] = { { 44, 9, 4, 0, 0 }, { 39, 17, 4, 1, 3 }, { 49, 19, 5, 2, 5 }, { 35, 27, 5, 3, 1 }, { 45, 28, 4, 0, 2 }, { 54, 30, 5, 1, 4 },
                                             { 31, 38, 5, 2, 0 }, { 41, 39, 5, 4, 3 }, { 51, 41, 5, 3, 1 }, { 57, 44, 4, 0, 5 }, { 36, 49, 5, 1, 2 } };
        static const uint8_t col[5][3] = { { 255, 190, 70 }, { 255, 64, 44 }, { 70, 220, 100 }, { 80, 140, 255 }, { 255, 230, 190 } };
        for (int i = 0; i < 11; i++) {
            const uint8_t *q = col[lamp[i][3]];
            float tw = 0.62f + 0.38f * fsin(t * (0.045f + 0.011f * (float)lamp[i][4]) + (float)i * 1.9f);
            soft_disc(rgb, (float)lamp[i][0], (float)lamp[i][1], (float)lamp[i][2] + 0.6f, q[0], q[1], q[2], (int)(118.0f * tw), 1);
        }
    }
    {   /* the candle: its light on the room, the wax, the wick and the flame */
        float sway = 0.7f * fsin(t * 0.19f) * fsin(t * 0.07f), tall = 6.0f + 1.0f * fsin(t * 0.43f) * fsin(t * 0.29f);
        soft_disc(rgb, FLAME_X + 0.5f, FLAME_Y, 15.0f, 255, 150, 50, (int)(64.0f * fl), 1);
        for (int y = 43; y <= PY1; y++)
            for (int x = 16; x <= 20; x++) { int k = 250 - (x - 16) * 22 - (y - 43) * 3; put(rgb, x, y, 240 * k / 256, 226 * k / 256, 190 * k / 256); }
        put(rgb, 18, 42, 60, 40, 30); put(rgb, 18, 41, 40, 26, 20);
        for (int j = 0; j < 8; j++) {
            float u = (float)j * (1.0f / 7.0f), w = 1.6f * (1.0f - u) * (0.45f + u * 2.2f);     /* a teardrop: widest a little above the wick */
            if (u > 0.55f) w = 1.6f * (1.0f - u) * 1.66f;
            float cx = FLAME_X + 0.5f + sway * u * u, cy = 41.0f - u * tall;
            soft_disc(rgb, cx, cy, w + 0.7f, 255, 150, 40, (int)(230.0f * fl), 0);
            if (u < 0.7f) soft_disc(rgb, cx, cy + 0.3f, w * 0.6f + 0.3f, 255, 240, 190, 250, 0);
        }
    }

    /* ---- the ice over it */
    for (int y = PY0; y <= PY1; y++)
        for (int x = PX0; x <= PX1; x++) {
            int a = c->ice[y][x];
            if (!a) continue;
            uint8_t *p = rgb + (y * W + x) * 3;
            uint32_t h = hash2(x, y);
            int v = (int)(h & 15u), solid = c->hit[y][x], stem = solid ? 12 * (solid - 253) : 0;
            /* ice scatters the light that comes through it, so the lamps behind show as a glow in the frost */
            int r = (solid ? 150 + stem : 96) + v + p[0] / 2, g = (solid ? 176 + stem : 118) + v + p[1] / 2, b = (solid ? 212 + stem : 150) + v + p[2] / 2;
            if (solid && (h + c->t / 3u) % 113u == 0) { r += 80; g += 80; b += 80; }       /* a glint */
            a = a * (solid ? 240 : 200) / 256;
            p[0] = sat8((p[0] * (256 - a) + r * a) / 256); p[1] = sat8((p[1] * (256 - a) + g * a) / 256); p[2] = sat8((p[2] * (256 - a) + b * a) / 256);
        }
    for (int i = 0; i < NDROP; i++)
        if (c->drop[i].life) {
            blend(rgb, (int)c->drop[i].x, (int)c->drop[i].y, 226, 238, 255, 170);
            blend(rgb, (int)c->drop[i].x, (int)c->drop[i].y - 1, 200, 220, 250, 70);
        }

    /* ---- the frame, with snow lying on the sill and a few icicles */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (x >= PX0 && x <= PX1 && y >= PY0 && y <= PY1) continue;
            int v = (int)(hash2(x / 3, y / 3 + x / 7) & 7u), r = 66 + v, g = 42 + v, b = 26 + v / 2;
            if (x == PX0 - 1 || x == PX1 + 1 || y == PY0 - 1) { r = 96; g = 64; b = 40; }        /* the edge nearest the glass catches the light */
            if (y > PY1) {
                float top = 58.2f + 0.9f * fsin((float)x * 0.21f) + 0.5f * fsin((float)x * 0.57f + 1.0f);
                if ((float)y < top) { r = 232; g = 240; b = 252; }
                else if ((float)y < top + 1.5f) { r = 176; g = 196; b = 230; }
                else if (y == 62) { r = 96; g = 64; b = 40; }
            }
            put(rgb, x, y, r, g, b);
        }
    for (int i = 0; i < 9; i++) {
        uint32_t h = hash2(i, 911);
        int x = PX0 + 2 + (int)(h % 54u), len = 2 + (int)((h >> 8) % 4u);
        for (int j = 0; j < len; j++) blend(rgb, x, PY0 + j, 200, 224, 255, 210 - j * 40);
    }
}

/* ================================================================ 3: the Christmas sweater
 * The picture is sixteen stitches across, each four pixels square, and it is being knitted: one stitch at
 * a time along the needle at the top, back and forth, and each finished row moves down to make room. */
enum { RED, CREAM, GREEN, GOLD };
static const uint8_t yarn[4][3] = { { 182, 26, 36 }, { 240, 232, 212 }, { 18, 108, 62 }, { 226, 172, 48 } };
typedef struct { uint8_t bg, fg, ac, n; const char *const *rows; } band;        /* X = pattern colour, o = a third colour */

static const char *const k_zig[] = { "X...X...X...X...", ".X.X.X.X.X.X.X.X", "..X...X...X...X." };
static const char *const k_dots[] = { "................", "X.X.X.X.X.X.X.X.", "................" };
static const char *const k_diamond[] = { "..X...X...X...X.", ".XoX.XoX.XoX.XoX", "..X...X...X...X." };
static const char *const k_deer[] = {
    "................",
    "........X.X.X.X.",
    ".........XX.XX..",
    "..........XXX...",
    "...........XXXo.",
    "...........XXX..",
    ".X.........XX...",
    "..XXXXXXXXXXX...",
    "..XXXXXXXXXXX...",
    "..XXXXXXXXXX....",
    "..XX......XX....",
    "..X.X.....X.X...",
    "..X.X.....X.X...",
    "................" };
static const char *const k_flake[] = {
    "................",
    "...X.......X....",
    ".X.X.X...X.X.X..",
    "..XXX.....XXX...",
    "XXXoXXX.XXXoXXX.",
    "..XXX.....XXX...",
    ".X.X.X...X.X.X..",
    "...X.......X....",
    "................" };
static const char *const k_trees[] = {
    "................",
    "...o.......o....",
    "...X.......X....",
    "..XXX.....XXX...",
    "..XXX.....XXX...",
    ".XXXXX...XXXXX..",
    ".XXXXX...XXXXX..",
    "XXXXXXX.XXXXXXX.",
    "...o.......o....",
    "................" };
static const char *const k_hearts[] = {
    "................",
    ".XX.XX...XX.XX..",
    "XXXXXXX.XXXXXXX.",
    "XXXXXXX.XXXXXXX.",
    ".XXXXX...XXXXX..",
    "..XXX.....XXX...",
    "...X.......X....",
    "................" };
static const band bands[] = {               /* in the order they are knitted, which is from the bottom up */
    { GREEN, CREAM, RED, 3, k_zig }, { GREEN, CREAM, RED, 14, k_deer }, { GREEN, CREAM, RED, 3, k_zig },
    { RED, CREAM, GOLD, 3, k_dots }, { RED, CREAM, GOLD, 9, k_flake }, { RED, CREAM, GOLD, 3, k_dots },
    { CREAM, GREEN, RED, 3, k_diamond }, { CREAM, GREEN, RED, 10, k_trees }, { CREAM, GREEN, RED, 3, k_diamond },
    { RED, CREAM, GOLD, 3, k_dots }, { RED, CREAM, GOLD, 8, k_hearts }, { RED, CREAM, GOLD, 3, k_dots },
};
#define NBAND ((int)(sizeof bands / sizeof bands[0]))

static int knit_rows(void) { int n = 0; for (int i = 0; i < NBAND; i++) n += bands[i].n; return n; }

static const uint8_t *knit_yarn(uint32_t row, int col)
{
    int r = (int)(row % (uint32_t)knit_rows());
    for (int i = 0; i < NBAND; i++) {
        if (r < bands[i].n) { char ch = bands[i].rows[bands[i].n - 1 - r][col]; return yarn[ch == 'X' ? bands[i].fg : ch == 'o' ? bands[i].ac : bands[i].bg]; }
        r -= bands[i].n;
    }
    return yarn[RED];
}

/* One stitch: a V of yarn, the left arm in the light and the right arm in its shadow, and the hollow between
 * them darker still. `fresh` brightens a stitch just made; `on_needle` leaves the hollow at the top open so
 * the needle shows through the loop. */
static void knit_stitch(uint8_t *rgb, int x0, int y0, const uint8_t *q, int fresh, int on_needle, uint32_t h)
{
    static const uint8_t shape[4][4] = { { 2, 0, 0, 1 }, { 2, 2, 1, 1 }, { 0, 2, 1, 0 }, { 0, 2, 1, 0 } };
    static const uint16_t shade[3] = { 150, 212, 256 };
    int v = 236 + (int)(h & 15u) + fresh;
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            int s = shape[j][i];
            if (on_needle && j < 2 && s == 0) continue;
            int k = shade[s] * v / 256;
            put(rgb, x0 + i, y0 + j, q[0] * k / 256, q[1] * k / 256, q[2] * k / 256);
        }
}

static void knit_init(void)
{
    knit_t *c = &WS->knit;
    c->row = (uint32_t)knit_rows() + 20u; c->prog = 0; c->shift = 0; c->t = 0;
}

static void knit_frame(uint8_t *rgb)
{
    knit_t *c = &WS->knit;
    float dt = fx_dt;
    c->t++;
    if (c->prog < 16.0f) c->prog += 0.75f * dt;                     /* working along the row */
    else {
        c->shift += 0.55f * dt;                                      /* the row is done: the fabric moves down one stitch */
        if (c->shift >= 4.0f) { c->shift = 0; c->prog = 0; if (++c->row >= 2u * (uint32_t)knit_rows() + 20u) c->row -= (uint32_t)knit_rows(); }
    }
    int done = c->prog >= 16.0f ? 16 : (int)c->prog, sh = (int)(c->shift + 0.5f), back = (int)(c->row & 1u);

    for (int i = 0; i < W * H; i++) { rgb[i * 3] = 20; rgb[i * 3 + 1] = 16; rgb[i * 3 + 2] = 19; }
    for (int x = 0; x < W; x++) { put(rgb, x, 1, 214, 218, 228); put(rgb, x, 2, 132, 136, 150); }          /* the needle */
    for (int j = 0; j <= 16; j++) {
        int y0 = sh + j * 4;
        if (y0 >= H) break;
        uint32_t row = c->row - (uint32_t)j;
        for (int col = 0; col < 16; col++) {
            int fresh = 0;
            if (j == 0) {
                int n = back ? 15 - col : col;                      /* how many stitches along the row this one is */
                if (n >= done) continue;
                fresh = 70 - (done - 1 - n) * 18;
                if (fresh < 0 || done >= 16) fresh = 0;
            }
            knit_stitch(rgb, col * 4, y0, knit_yarn(row, col), fresh, y0 < 3, hash2(col, (int)row));
        }
    }
    if (done < 16) {                        /* the yarn leading away from the stitch being made */
        int n = done ? done - 1 : 0, col = back ? 15 - n : n;
        const uint8_t *q = knit_yarn(c->row, back ? 15 - done : done);
        put(rgb, col * 4 + (back ? 0 : 3), 0, q[0], q[1], q[2]);
    }
}

/* ================================================================ 4: the glass bauble
 * One big red glass ball hanging from a fir branch, with the room reflected in it: the window behind us in
 * the middle, the fire to one side and the tree to the other, and everything else squeezed in round the rim
 * as a mirrored ball does. A band of frosted snowflakes is painted round it, and it turns slowly on its
 * thread, so the band moves while the reflection stays where it is. */
#define BR 21.5f

/* What lies in a given direction from the ball: `az` round from straight behind us, `el` up. `s` gets the
 * colour of walls and furniture, which the red glass will colour; `e` gets lamps, flames and the window,
 * which are bright enough to show in the glass in their own colours. */
static void bauble_room(float az, float el, float t, float *s, float *e)
{
    float R = 40, G = 24, B = 17, ER = 0, EG = 0, EB = 0;
    if (el < -0.32f) { R = 50; G = 14; B = 14; }                    /* the rug */
    if (el > 0.84f) { R = 54; G = 40; B = 30; }                     /* the ceiling */
    float fl = 0.76f + 0.24f * fsin(t * 0.31f) * fsin(t * 0.17f + 1.3f);
    {   /* firelight on the wall and floor round the hearth */
        float da = az + 0.95f, de = el - 0.08f, gl = 1.0f - (da * da * 0.7f + de * de * 1.0f);
        if (gl > 0) { gl *= gl * fl; R += 170.0f * gl; G += 66.0f * gl; B += 14.0f * gl; }
    }
    if (az > -1.42f && az < -0.48f && el > -0.24f && el < 0.60f) {  /* the fireplace: brick, a shelf above, and the fire in its opening */
        R = 96; G = 40; B = 28;
        if (el > 0.50f) { R = 150; G = 108; B = 76; }
        else if (az > -1.24f && az < -0.66f && el < 0.42f) {
            float u = (az + 0.95f) * (1.0f / 0.29f), v = (el + 0.24f) * (1.0f / 0.66f);
            float f = (1.0f - u * u) * (1.0f - v) * (0.6f + 1.0f * vnoise(az * 11.0f + t * 0.16f) * vnoise(el * 9.0f - t * 0.22f + 40.0f));
            if (f > 1) f = 1;
            R = 30; G = 10; B = 6;
            ER = 255.0f * f; EG = 190.0f * f * f; EB = 70.0f * f * f * f;
        }
    }
    if (az > -0.27f && az < 0.27f && el > 0.10f && el < 0.58f) {    /* the window: a blue night, and the bars across it */
        float bx = fabs_(az), by = fabs_(el - 0.34f);
        R = 30; G = 20; B = 16;
        if (!(bx < 0.03f || by < 0.028f || bx > 0.24f || el < 0.13f || el > 0.55f)) { ER = 120.0f + 60.0f * el; EG = 160.0f + 70.0f * el; EB = 236.0f; }
    }
    {   /* the tree, and its lights */
        float tx = az - 1.0f, hw = (0.92f - el) * 0.30f;
        if (el > -0.30f && el < 0.92f && fabs_(tx) < hw) {
            R = 6; G = 40; B = 20;
            float u = (tx + 0.6f) * 13.0f, v = (el + 0.6f) * 11.0f;
            int iu = (int)u, iv = (int)v;
            uint32_t h = hash2(iu, iv + 300);
            if (h % 5u < 2u) {
                static const uint8_t col[4][3] = { { 255, 70, 44 }, { 255, 204, 80 }, { 90, 160, 255 }, { 255, 244, 224 } };
                const uint8_t *q = col[(h >> 6) & 3u];
                float du = u - (float)iu - 0.5f, dv = v - (float)iv - 0.5f, k = 1.0f - (du * du + dv * dv) * 4.0f;
                if (k > 0) { k *= 0.6f + 0.4f * fsin(t * (0.08f + (float)((h >> 10) & 7u) * 0.012f) + (float)(h & 63u)); ER = (float)q[0] * k; EG = (float)q[1] * k; EB = (float)q[2] * k; }
            }
        }
    }
    {   /* a string of lights along the top of the wall */
        float sy = el - (0.74f + 0.04f * fsin(az * 7.0f)), u = az * (1.0f / 0.21f) + 40.0f;
        int i = (int)u;
        float f = u - (float)i - 0.5f;
        if (sy > -0.04f && sy < 0.04f && f > -0.26f && f < 0.26f) {
            static const uint8_t col[4][3] = { { 255, 80, 50 }, { 255, 210, 90 }, { 80, 220, 120 }, { 100, 170, 255 } };
            float k = 0.6f + 0.4f * fsin(t * 0.07f + (float)i * 2.1f);
            ER = (float)col[i & 3][0] * k; EG = (float)col[i & 3][1] * k; EB = (float)col[i & 3][2] * k;
        }
    }
    if (az > 2.35f || az < -2.35f) { R = 8; G = 28; B = 16; ER = EG = EB = 0; }       /* behind the ball: the dark of the tree it hangs on */
    s[0] = R; s[1] = G; s[2] = B; e[0] = ER; e[1] = EG; e[2] = EB;
}

static void bauble_init(void) { WS->bauble.time = 0; WS->bauble.t = 0; }

static void bauble_frame(uint8_t *rgb)
{
    static const char flake[7][9] = { "...X....", ".X.X.X..", "..XXX...", "XXX.XXX.", "..XXX...", ".X.X.X..", "...X...." };
    bauble_t *c = &WS->bauble;
    c->time += fx_dt; c->t++;
    float t = c->time, swing = 0.040f * fsin(t * 0.070f) + 0.012f * fsin(t * 0.031f + 1.0f), turn = t * 0.013f;
    float cx = 32.0f + 36.5f * swing, cy = 40.5f, cs = fcos(turn), sn = fsin(turn);

    /* ---- the dark room behind, out of focus, and the branch it hangs from */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) { uint8_t *p = rgb + (y * W + x) * 3; p[0] = (uint8_t)(7 + y / 14); p[1] = (uint8_t)(13 - y / 10); p[2] = (uint8_t)(10 - y / 16); }
    {
        static const uint8_t lamp[8][4] = { { 6, 22, 6, 0 }, { 57, 18, 7, 1 }, { 3, 44, 5, 2 }, { 60, 40, 6, 3 }, { 10, 58, 6, 1 }, { 54, 58, 5, 0 }, { 20, 12, 4, 3 }, { 45, 10, 4, 2 } };
        static const uint8_t col[4][3] = { { 255, 190, 80 }, { 255, 70, 50 }, { 80, 210, 110 }, { 90, 140, 255 } };
        for (int i = 0; i < 8; i++) {
            float tw = 0.55f + 0.45f * fsin(t * (0.04f + 0.008f * (float)i) + (float)i * 2.3f);
            soft_disc(rgb, (float)lamp[i][0], (float)lamp[i][1], (float)lamp[i][2], col[lamp[i][3]][0], col[lamp[i][3]][1], col[lamp[i][3]][2], (int)(52.0f * tw), 1);
        }
    }
    thick_line(rgb, -2.0f, 6.5f, 32.0f, 4.5f, 1.4f, 1.2f, 74, 46, 26, 256);
    thick_line(rgb, 32.0f, 4.5f, 66.0f, 7.5f, 1.2f, 1.0f, 74, 46, 26, 256);
    for (int i = 0; i < 58; i++) {
        uint32_t h = hash2(i, 55);
        float u = (float)i * (1.0f / 57.0f), bx = -2.0f + 68.0f * u, by = u < 0.5f ? 6.5f - 4.0f * u : 1.5f + 6.0f * u;
        float len = 4.0f + (float)(h & 3u), lean = ((i & 1) ? 1.0f : -1.0f) * (0.35f + 0.1f * (float)((h >> 4) & 3u)), sway = 0.3f * fsin(t * 0.05f + (float)i);
        int v = (int)((h >> 8) & 31u), up = (i % 3) == 0;
        thin_line(rgb, bx, by, bx + lean * len + sway, by + (up ? -0.5f : 0.9f) * len, 8 + v / 3, 58 + v, 32 + v / 2, 220);
    }
    thin_line(rgb, 32.0f, 4.5f, cx, cy - BR - 9.0f, 190, 160, 100, 220);

    /* ---- its gold cap and the ring the thread goes through */
    for (int y = -8; y <= 1; y++)
        for (int x = -4; x <= 4; x++) {
            int px = (int)(cx + 0.5f) + x, py = (int)(cy - BR) + y;
            if (y < -3) { if (x * x + (y + 6) * (y + 6) >= 3 && x * x + (y + 6) * (y + 6) <= 7) put(rgb, px, py, 224, 180, 80); continue; }
            if (x == -4 || x == 4) continue;
            int k = (x & 1) ? 150 : 256;
            if (x == -2) k = 330;
            if (y == -3) k = k * 3 / 4;
            put(rgb, px, py, 214 * k / 256, 164 * k / 256, 58 * k / 256);
        }

    /* ---- the ball */
    for (int y = (int)(cy - BR - 1.0f); y <= (int)(cy + BR + 1.0f); y++)
        for (int x = (int)(cx - BR - 1.0f); x <= (int)(cx + BR + 1.0f); x++) {
            if ((unsigned)x >= W || (unsigned)y >= H) continue;
            float dx = ((float)x + 0.5f - cx) * (1.0f / BR), dy = ((float)y + 0.5f - cy) * (1.0f / BR), d2 = dx * dx + dy * dy;
            if (d2 >= 1.1f) continue;
            float edge = (1.0f - fsqrt(d2)) * BR + 0.5f;            /* pixels in from the rim: the last one is shared with the background */
            if (edge <= 0) continue;
            if (d2 > 0.998f) d2 = 0.998f;
            float nx = dx, ny = -dy, nz = fsqrt(1.0f - d2);
            /* the eye looks straight at it, so the reflected ray leaves along (2 nz nx, 2 nz ny, 2 nz nz - 1) */
            float rx = 2.0f * nz * nx, ry = 2.0f * nz * ny, rz = 2.0f * nz * nz - 1.0f, S[3], E[3];
            bauble_room(fatan2(rx, rz) + 2.0f * swing, ry, t, S, E);
            float key = nx * -0.45f + ny * 0.60f + nz * 0.66f, lit = key > 0 ? key : 0, rim = 1.0f - nz;
            rim = 0.07f + 0.8f * rim * rim * rim;
            /* red glass colours what it reflects, less so at a glancing angle; a light shows in its own colour, and
             * the brighter it is the less of the red is left under it */
            float most = E[0] > E[1] ? (E[0] > E[2] ? E[0] : E[2]) : (E[1] > E[2] ? E[1] : E[2]), red = 1.0f - most * (0.85f / 255.0f);
            float r = (S[0] * (0.95f + rim) + 66.0f + 36.0f * lit) * red + E[0], g = (S[1] * (0.20f + rim) + 3.0f + 5.0f * lit) * red + E[1] * 0.92f, b = (S[2] * (0.17f + rim) + 6.0f + 6.0f * lit) * red + E[2] * 0.92f;
            /* the band painted round it below the middle, which turns with the ball */
            if (ny < -0.10f && ny > -0.69f) {
                float lon = (fatan2(nx * cs - nz * sn, nx * sn + nz * cs) + 3.14159265f) * (96.0f / 6.2831853f);
                if (ny < -0.16f && ny > -0.63f) {
                    float v = (-0.16f - ny) * (7.0f / 0.47f) - 0.5f, u = lon - 0.5f;
                    int row = (int)(v + 1.0f) - 1, col = (int)u;
                    float fv = v - (float)row, fu = u - (float)col, paint = 0;
                    for (int k = 0; k < 4; k++) {       /* the four cells of the pattern this pixel lies over */
                        int rr = row + (k >> 1), cc = (col + (k & 1)) & 7;
                        if ((unsigned)rr < 7u && flake[rr][cc] == 'X') paint += ((k >> 1) ? fv : 1.0f - fv) * ((k & 1) ? fu : 1.0f - fu);
                    }
                    float w = 0.46f + 0.54f * lit;
                    r += (238.0f * w + 30.0f * (nx < 0 ? -nx : 0) - r) * paint * 0.92f; g += (242.0f * w - g) * paint * 0.92f; b += (250.0f * w - b) * paint * 0.92f;
                } else if (ny > -0.14f || ny < -0.65f) {            /* a line of gold glitter above and below it */
                    uint32_t h = hash2((int)(lon * 2.0f), ny > -0.3f ? 1 : 2);
                    float w = 0.5f + 0.5f * lit + ((h + c->t / 3u) % 7u == 0 ? 0.8f : 0.0f);
                    r = 226.0f * w; g = 172.0f * w; b = 56.0f * w;
                }
            }
            float sp = nx * -0.36f + ny * 0.48f + nz * 0.80f;       /* the gleam of a lamp somewhere above and to the left */
            if (sp > 0.9f) { sp = (sp - 0.9f) * 10.0f; sp *= sp * sp; r += 255.0f * sp; g += 250.0f * sp; b += 240.0f * sp; }
            if (edge >= 1.0f) put(rgb, x, y, (int)r, (int)g, (int)b); else blend(rgb, x, y, sat8((int)r), sat8((int)g), sat8((int)b), (int)(edge * 256.0f));
        }
}

/* ================================================================ 5: the northern lights
 * Curtains of light over a cabin in the snow. Each curtain is a wavy line across the sky with rays standing
 * up from it, green at the foot and violet at the top; the rays drift along it and the whole thing brightens
 * and fades in patches. The snow below takes its colour from whatever part of the sky is brightest. */
#define SKYLINE 50

static void aurora_init(void)
{
    aurora_t *c = &WS->aurora;
    c->time = 0; c->t = 0; c->slife = 0; c->next_star = 150.0f;
    for (int i = 0; i < NPUFF; i++) c->puff[i].life = 0;
}

static void aurora_pine(uint8_t *rgb, int cx, int base, int height, const float *tint)
{
    for (int j = 0; j < height; j++) {
        int y = base - j, tier = (height - j) % 5, hw = (height - j) / 4 + (tier > 1 ? 1 : 0) + (tier > 3 ? 1 : 0);
        if (j < 2) hw = 0;
        for (int x = cx - hw; x <= cx + hw; x++) {
            int r = 5, g = 13, b = 13;
            if (x == cx - hw && hw > 0 && tier == 4) { r = 30 + (int)(tint[0] * 0.05f); g = 42 + (int)(tint[1] * 0.05f); b = 62 + (int)(tint[2] * 0.05f); }       /* snow on the tip of each bough */
            put(rgb, x, y, r, g, b);
        }
    }
}

static void aurora_frame(uint8_t *rgb)
{
    static const float base[3] = { 27.0f, 17.0f, 33.0f }, amp[3] = { 5.0f, 4.0f, 3.0f }, wave[3] = { 0.075f, 0.11f, 0.05f }, roll[3] = { 0.012f, -0.009f, 0.007f },
                       tall[3] = { 14.0f, 12.0f, 9.0f }, power[3] = { 1.0f, 0.8f, 0.6f }, drift[3] = { 0.020f, -0.014f, 0.027f };
    aurora_t *c = &WS->aurora;
    float dt = fx_dt;
    c->time += dt; c->t++;
    float t = c->time, foot[3][W], ray[3][W], light[W][3];

    for (int i = 0; i < 3; i++)
        for (int x = 0; x < W; x++) {
            float fx = (float)x;
            foot[i][x] = base[i] + amp[i] * fsin(fx * wave[i] + t * roll[i] + (float)i * 2.0f) + 0.5f * amp[i] * fsin(fx * wave[i] * 2.3f - t * roll[i] * 1.7f + (float)i);
            float patch = smooth(vnoise(fx * 0.055f + t * 0.0045f * (float)(i + 1) + 50.0f * (float)i) * 1.7f - 0.25f);
            ray[i][x] = (0.30f + 0.70f * vnoise(fx * 0.75f + t * drift[i] + 20.0f * (float)i)) * patch * power[i] * (0.8f + 0.2f * fsin(t * 0.02f + (float)i * 1.7f));
        }

    /* ---- the sky */
    for (int x = 0; x < W; x++) {
        float sum[3] = { 0, 0, 0 };
        for (int y = 0; y < SKYLINE; y++) {
            float u = (float)y * (1.0f / (float)SKYLINE), r = 2.0f + 5.0f * u, g = 4.0f + 15.0f * u, b = 15.0f + 24.0f * u;
            uint32_t h = hash2(x, y);
            if (h % 37u == 0) { float s = (float)(40u + ((h >> 8) & 127u)) * (0.75f + 0.25f * fsin(t * 0.09f + (float)(h & 63u))) * (1.0f - u * 0.7f); r += s; g += s; b += s * 1.1f; }
            for (int i = 0; i < 3; i++) {
                float hgt = foot[i][x] - (float)y;
                if (hgt < -9.0f) continue;
                /* brightest just above its foot, fading slowly upward; below the foot only a faint glow in the air */
                float q = hgt > 0 ? hgt / tall[i] : hgt * (1.0f / 1.7f), k = (hgt > 0 ? 1.0f / (1.0f + q + q * q * 1.4f) : 1.0f / (1.0f + q * q)) * ray[i][x];
                float v = smooth(q * 0.62f);                         /* green at the foot, through blue-green, to violet high up */
                float ar = (30.0f + 130.0f * v) * k, ag = (255.0f - 190.0f * v) * k, ab = (120.0f + 135.0f * v) * k;
                r += ar; g += ag; b += ab; sum[0] += ar; sum[1] += ag; sum[2] += ab;
            }
            put(rgb, x, y, (int)r, (int)g, (int)b);
        }
        for (int k = 0; k < 3; k++) light[x][k] = sum[k] * (1.0f / 26.0f);
    }
    if (c->slife > 0) {                     /* a shooting star, now and then */
        for (int k = 0; k < 7; k++) splat(rgb, c->sx - c->svx * (float)k * 0.5f, c->sy - c->svy * (float)k * 0.5f, 255, 250, 235, (int)(c->slife * (float)(230 - k * 32)));
        c->sx += c->svx * dt; c->sy += c->svy * dt; c->slife -= 0.07f * dt;
    } else if ((c->next_star -= dt) < 0) {
        c->next_star = 320.0f + frnd() * 380.0f;
        c->sx = 8.0f + frnd() * 30.0f; c->sy = 2.0f + frnd() * 8.0f; c->svx = 2.2f + frnd(); c->svy = 0.7f + frnd() * 0.5f; c->slife = 1.0f;
    }

    /* ---- far hills against it, and the snow in front, lit by the sky above */
    for (int x = 0; x < W; x++) {
        float fx = (float)x, tint[3] = { 0, 0, 0 };
        for (int k = -3; k <= 3; k++) { int q = x + k < 0 ? 0 : x + k > W - 1 ? W - 1 : x + k; tint[0] += light[q][0]; tint[1] += light[q][1]; tint[2] += light[q][2]; }
        int ridge = (int)(43.0f - 7.0f * vnoise(fx * 0.10f + 3.0f) - 3.0f * vnoise(fx * 0.33f + 9.0f)), snow = (int)(47.5f + 1.6f * fsin(fx * 0.07f + 1.0f) + 0.8f * fsin(fx * 0.19f));
        for (int y = ridge; y < H; y++) {
            if (y < snow) { int top = y == ridge; put(rgb, x, y, (top ? 20 : 9) + (int)(tint[0] * (top ? 0.05f : 0.015f)), (top ? 30 : 14) + (int)(tint[1] * (top ? 0.05f : 0.015f)), (top ? 50 : 26) + (int)(tint[2] * (top ? 0.05f : 0.015f))); continue; }
            float d = (float)(y - snow), k = (d < 1 ? 1.15f : 1.0f) - d * 0.022f, sh = 0.96f + 0.04f * fsin(fx * 0.4f + (float)y * 0.9f);
            put(rgb, x, y, (int)((26.0f + tint[0] * 0.060f) * k * sh), (int)((38.0f + tint[1] * 0.060f) * k * sh), (int)((70.0f + tint[2] * 0.060f) * k * sh));
        }
    }

    /* ---- the pines */
    {
        float tint[3] = { light[52][0] * 7.0f, light[52][1] * 7.0f, light[52][2] * 7.0f };
        aurora_pine(rgb, 3, 49, 14, tint); aurora_pine(rgb, 59, 50, 17, tint); aurora_pine(rgb, 44, 51, 19, tint); aurora_pine(rgb, 52, 53, 27, tint);
    }

    /* ---- the cabin: logs, a snow-covered roof, a lit window, and smoke from the chimney */
    float fl = 0.86f + 0.14f * fsin(t * 0.33f) * fsin(t * 0.21f + 0.5f);
    {
        float tint[3] = { light[18][0] * 7.0f, light[18][1] * 7.0f, light[18][2] * 7.0f };
        for (int y = 33; y <= 37; y++) for (int x = 22; x <= 23; x++) put(rgb, x, y, y == 33 ? 190 : 62, y == 33 ? 204 : 52, y == 33 ? 232 : 52);
        for (int y = 36; y <= 42; y++) {
            int inset = (42 - y) * 5 / 7;
            for (int x = 7 + inset; x <= 29 - inset; x++) {
                int k = y == 42 ? 150 : 256 - (y - 36) * 10;
                put(rgb, x, y, (150 + (int)(tint[0] * 0.16f)) * k / 256, (166 + (int)(tint[1] * 0.16f)) * k / 256, (200 + (int)(tint[2] * 0.16f)) * k / 256);
            }
        }
        for (int y = 43; y <= 50; y++)
            for (int x = 9; x <= 27; x++) { int k = (y & 1) ? 256 : 190; put(rgb, x, y, 66 * k / 256, 38 * k / 256, 22 * k / 256); }
        for (int y = 45; y <= 50; y++) for (int x = 12; x <= 14; x++) put(rgb, x, y, 30, 17, 11);
        for (int y = 44; y <= 47; y++) for (int x = 19; x <= 23; x++) { int bar = x == 21; put(rgb, x, y, bar ? 60 : (int)(255.0f * fl), bar ? 34 : (int)(196.0f * fl), bar ? 18 : (int)(86.0f * fl)); }
        soft_disc(rgb, 21.5f, 46.0f, 7.5f, 255, 170, 60, (int)(60.0f * fl), 1);
        soft_disc(rgb, 21.5f, 54.0f, 6.5f, 255, 170, 60, (int)(44.0f * fl), 1);
    }
    if ((c->t % 16u) == 0) {
        for (int i = 0; i < NPUFF; i++)
            if (c->puff[i].life <= 0) { c->puff[i].x = 23.0f; c->puff[i].y = 32.0f; c->puff[i].r = 1.2f; c->puff[i].life = 1.0f; break; }
    }
    for (int i = 0; i < NPUFF; i++) {
        if (c->puff[i].life <= 0) continue;
        soft_disc(rgb, c->puff[i].x, c->puff[i].y, c->puff[i].r, 150, 162, 190, (int)(c->puff[i].life * 70.0f), 0);
        c->puff[i].y -= 0.11f * dt; c->puff[i].x += (0.05f + 0.10f * (1.0f - c->puff[i].life)) * dt; c->puff[i].r += 0.028f * dt; c->puff[i].life -= 0.011f * dt;
    }
}

/* ================================================================ */
void winter_init(unsigned id)
{
    if (id == FX_GLOBE) globe_init();
    else if (id == FX_FROST) frost_init();
    else if (id == FX_SWEATER) knit_init();
    else if (id == FX_BAUBLE) bauble_init();
    else aurora_init();
}

void winter_frame(unsigned id, uint8_t *rgb)
{
    if (id == FX_GLOBE) globe_frame(rgb);
    else if (id == FX_FROST) frost_frame(rgb);
    else if (id == FX_SWEATER) knit_frame(rgb);
    else if (id == FX_BAUBLE) bauble_frame(rgb);
    else aurora_frame(rgb);
}
