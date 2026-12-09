/* Christmas animations for the 64x64 panel. Like effects.c this has no hardware access and also builds
 * on a computer (tools/effects_preview.sh). Everything is drawn afresh each frame, 30 times a second. */
#include "effects.h"

#define W 64
#define H 64
#define NFLAKE 56
#define NLIGHT 28
#define NSPARK 24
#define NCRYSTAL 22

struct flake { float x, y, v; uint8_t phase, bright; };
struct light { uint8_t x, y, colour, phase; };

typedef union {
    struct { struct flake f[NFLAKE]; struct light l[NLIGHT]; uint32_t t; } tree;
    struct { struct flake f[NFLAKE]; uint8_t star[24][2]; float smoke[6][2]; uint32_t t; } snow;
    struct { uint32_t t; } lights;
    struct { uint8_t angle[H * W], radius[H * W]; struct flake f[NFLAKE]; uint32_t t; } mint;
    struct { uint8_t star[40][3]; float sx[NSPARK], sy[NSPARK]; uint8_t slife[NSPARK]; uint32_t t; } sleigh;
    struct { uint8_t heat[34][32]; uint16_t glow; uint32_t t; } hearth;
    struct { struct flake f[NFLAKE]; uint32_t t; } greet;
    struct { struct flake dust[NFLAKE]; float x[NCRYSTAL], y[NCRYSTAL], v[NCRYSTAL]; uint8_t size[NCRYSTAL], phase[NCRYSTAL]; uint32_t t; } sf;
} xstate;
typedef char xstate_fits[sizeof(xstate) <= FX_STATE_BYTES ? 1 : -1];
#define X ((xstate *)fx_state())

static inline uint8_t sat8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
static float frnd(void) { return (float)(fx_rnd() & 0xFFFFu) / 65536.0f; }
static uint32_t hash2(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

/* sine of an angle given in 1/256ths of a turn, as -127..127 */
static int isin(unsigned a)
{
    static const int8_t q[17] = { 0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127 };
    a &= 255u;
    unsigned i = a & 63u, quad = a >> 6;
    if (quad & 1u) i = 64u - i;
    int v = q[i >> 2] + ((q[(i >> 2) + (i < 64 ? 1 : 0)] - q[i >> 2]) * (int)(i & 3u)) / 4;
    if (i == 64) v = 127;
    return (quad & 2u) ? -v : v;
}

static inline void put(uint8_t *rgb, int x, int y, int r, int g, int b)
{
    if ((unsigned)x >= W || (unsigned)y >= H) return;
    uint8_t *p = rgb + (y * W + x) * 3;
    p[0] = sat8(r); p[1] = sat8(g); p[2] = sat8(b);
}

/* add light to a pixel, scaled by k/256 */
static inline void glow(uint8_t *rgb, int x, int y, int r, int g, int b, int k)
{
    if ((unsigned)x >= W || (unsigned)y >= H) return;
    uint8_t *p = rgb + (y * W + x) * 3;
    p[0] = sat8(p[0] + r * k / 256); p[1] = sat8(p[1] + g * k / 256); p[2] = sat8(p[2] + b * k / 256);
}

static void rect(uint8_t *rgb, int x0, int y0, int x1, int y1, int r, int g, int b)
{
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) put(rgb, x, y, r, g, b);
}

static void disc(uint8_t *rgb, int cx2, int cy2, int r2, int r, int g, int b)        /* centre and radius in half pixels */
{
    for (int y = (cy2 - r2) / 2 - 1; y <= (cy2 + r2) / 2 + 1; y++)
        for (int x = (cx2 - r2) / 2 - 1; x <= (cx2 + r2) / 2 + 1; x++) {
            int dx = 2 * x + 1 - cx2, dy = 2 * y + 1 - cy2;
            if (dx * dx + dy * dy <= r2 * r2) put(rgb, x, y, r, g, b);
        }
}

static void sky(uint8_t *rgb, int r0, int g0, int b0, int r1, int g1, int b1)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) put(rgb, x, y, r0 + (r1 - r0) * y / 63, g0 + (g1 - g0) * y / 63, b0 + (b1 - b0) * y / 63);
}

/* ---- falling snow, used by several scenes ---- */
static void flakes_init(struct flake *f, unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        f[i].x = frnd() * W; f[i].y = frnd() * H;
        f[i].bright = (uint8_t)(90 + (fx_rnd() % 166));
        f[i].v = 0.12f + 0.38f * (float)f[i].bright / 255.0f;         /* the bright ones are nearer, so they fall faster */
        f[i].phase = (uint8_t)fx_rnd();
    }
}

static void flakes_draw(struct flake *f, unsigned n, uint8_t *rgb, uint32_t t)
{
    for (unsigned i = 0; i < n; i++) {
        f[i].y += f[i].v;
        f[i].x += (float)isin(f[i].phase + t * 3u) * (1.0f / 127.0f) * 0.22f;
        if (f[i].y >= H) { f[i].y -= H; f[i].x = frnd() * W; }
        if (f[i].x < 0) f[i].x += W;
        if (f[i].x >= W) f[i].x -= W;
        glow(rgb, (int)f[i].x, (int)f[i].y, 255, 255, 255, f[i].bright);
    }
}

/* ================================================================ tree */
static const uint8_t bulb[6][3] = { {255, 40, 30}, {255, 190, 40}, {60, 120, 255}, {255, 70, 200}, {60, 230, 220}, {255, 255, 235} };

/* half-width of the tree at row y, or -1 outside it: three overlapping tiers */
static int tree_half(int y)
{
    static const int8_t tier[3][4] = { {7, 22, 1, 9}, {17, 37, 4, 15}, {30, 52, 7, 22} };       /* top row, bottom row, widths */
    int best = -1;
    for (int k = 0; k < 3; k++)
        if (y >= tier[k][0] && y <= tier[k][1]) {
            int w = tier[k][2] + (tier[k][3] - tier[k][2]) * (y - tier[k][0]) / (tier[k][1] - tier[k][0]);
            if (w > best) best = w;
        }
    return best;
}

static void tree_init(void)
{
    flakes_init(X->tree.f, NFLAKE);
    for (unsigned i = 0; i < NLIGHT; i++) {
        for (;;) {                                    /* a random spot inside the tree, not right at its edge */
            int y = 10 + (int)(fx_rnd() % 42), hw = tree_half(y), x = 32 + (int)(fx_rnd() % 45) - 22;
            int dx = x < 32 ? 31 - x : x - 32;
            if (hw >= 2 && dx < hw - 1) { X->tree.l[i].x = (uint8_t)x; X->tree.l[i].y = (uint8_t)y; break; }
        }
        X->tree.l[i].colour = (uint8_t)(i % 6); X->tree.l[i].phase = (uint8_t)fx_rnd();
    }
    X->tree.t = 0;
}

static void tree_frame(uint8_t *rgb)
{
    uint32_t t = X->tree.t++;
    sky(rgb, 3, 6, 26, 10, 22, 56);
    for (int x = 0; x < W; x++) {                     /* snowy ground with a gentle rise */
        int gy = 56 - isin((unsigned)(x * 2 + 40)) / 50;
        for (int y = gy; y < H; y++) put(rgb, x, y, 205 + (y - gy) * 4, 220 + (y - gy) * 3, 245);
    }
    rect(rgb, 30, 51, 33, 57, 92, 56, 26);            /* trunk */
    for (int y = 7; y <= 52; y++) {
        int hw = tree_half(y);
        for (int dx = -hw; dx < hw; dx++) {
            int x = 32 + dx;
            uint32_t h = hash2(x, y);
            int shade = (int)(h & 15) - 8;
            int g = 92 + shade, r = 10 + shade / 3, b = 30 + shade / 2;
            if (dx < -hw + 2) { g += 30; r += 10; }                   /* lit edge on the left */
            if (dx > hw - 3) { g -= 34; b -= 10; }                    /* shaded on the right */
            if ((y == 22 || y == 37 || y == 52) && (h >> 8) % 3) { r = 225; g = 235; b = 245; }      /* snow on the tips of the boughs */
            put(rgb, x, y, r, g, b);
        }
    }
    /* star: a bright core with rays that swell and shrink */
    int pulse = 150 + isin(t * 5u) * 105 / 127;
    rect(rgb, 31, 4, 32, 5, 255, 240, 150); rect(rgb, 30, 4, 33, 5, 255, 225, 90); rect(rgb, 31, 3, 32, 6, 255, 225, 90);
    rect(rgb, 31, 4, 32, 5, 255, 250, 200);
    for (int k = 2; k <= 4; k++) {
        int a = pulse * (5 - k) / 4;
        glow(rgb, 31 - k, 4, 255, 220, 90, a); glow(rgb, 32 + k, 5, 255, 220, 90, a);
        glow(rgb, 31, 4 - k, 255, 220, 90, a); glow(rgb, 32, 5 + k, 255, 220, 90, a);
        glow(rgb, 31 - k, 5, 255, 220, 90, a / 2); glow(rgb, 32 + k, 4, 255, 220, 90, a / 2);
    }
    for (unsigned i = 0; i < NLIGHT; i++) {           /* fairy lights, each twinkling at its own pace */
        struct light *l = &X->tree.l[i];
        int s = isin(l->phase + t * (3u + (i & 3u)));
        int k = s > 0 ? 120 + s * 135 / 127 : 120;
        const uint8_t *c = bulb[l->colour];
        put(rgb, l->x, l->y, c[0] * k / 256, c[1] * k / 256, c[2] * k / 256);
        int halo = (k - 120) * 2 / 3;                  /* the brighter the bulb, the wider its glow */
        glow(rgb, l->x - 1, l->y, c[0], c[1], c[2], halo); glow(rgb, l->x + 1, l->y, c[0], c[1], c[2], halo);
        glow(rgb, l->x, l->y - 1, c[0], c[1], c[2], halo); glow(rgb, l->x, l->y + 1, c[0], c[1], c[2], halo);
    }
    flakes_draw(X->tree.f, NFLAKE, rgb, t);
}

/* ================================================================ snowy cabin and snowman */
static void pine(uint8_t *rgb, int cx, int base, int height)
{
    for (int y = 0; y < height; y++) {
        int hw = 1 + y * (height / 3 + 1) / height + ((y % 5) == 4 ? 1 : 0);
        for (int dx = -hw; dx <= hw; dx++) {
            int snowy = (y % 5) == 4 && (hash2(cx + dx, y) & 1);
            put(rgb, cx + dx, base - height + y, snowy ? 215 : 10, snowy ? 228 : 62 + (dx < 0 ? 16 : 0), snowy ? 240 : 30);
        }
    }
    rect(rgb, cx, base, cx, base + 1, 70, 45, 22);
}

static void snow_init(void)
{
    flakes_init(X->snow.f, NFLAKE);
    for (int i = 0; i < 24; i++) { X->snow.star[i][0] = (uint8_t)(fx_rnd() % W); X->snow.star[i][1] = (uint8_t)(fx_rnd() % 28); }
    for (int i = 0; i < 6; i++) { X->snow.smoke[i][0] = 47.0f; X->snow.smoke[i][1] = 30.0f - (float)i * 3.5f; }
    X->snow.t = 0;
}

static void snow_frame(uint8_t *rgb)
{
    uint32_t t = X->snow.t++;
    sky(rgb, 2, 5, 22, 16, 28, 66);
    for (unsigned i = 0; i < 24; i++) {
        int k = 110 + isin(i * 37u + t * (2u + (i & 3u))) * 100 / 127;
        glow(rgb, X->snow.star[i][0], X->snow.star[i][1], 255, 250, 225, k);
    }
    for (int x = 0; x < W; x++) {                     /* a far hill in blue shadow and a near one in white */
        int far = 43 + isin((unsigned)(x * 3 + 90)) / 26, near = 53 + isin((unsigned)(x * 2 + 200)) / 40;
        for (int y = far; y < H; y++) put(rgb, x, y, 120, 142, 196);
        for (int y = near; y < H; y++) put(rgb, x, y, 226 + (y - near), 234 + (y - near), 250);
    }
    pine(rgb, 5, 49, 20); pine(rgb, 13, 47, 14); pine(rgb, 58, 50, 22);
    /* cabin */
    rect(rgb, 35, 40, 51, 51, 104, 66, 36);
    for (int y = 42; y <= 50; y += 3) rect(rgb, 35, y, 51, y, 82, 50, 26);          /* log lines */
    for (int k = 0; k <= 9; k++) rect(rgb, 33 + k, 39 - k, 53 - k, 39 - k, 228, 236, 248);          /* snow-covered roof */
    rect(rgb, 46, 29, 48, 35, 96, 52, 40);            /* chimney */
    rect(rgb, 45, 28, 49, 28, 232, 238, 250);
    rect(rgb, 38, 45, 41, 51, 60, 34, 16);            /* door */
    int flick = 215 + (int)(hash2((int)(t / 5), 7) & 31);
    rect(rgb, 44, 43, 48, 47, flick, flick * 190 / 255, 70);      /* window lit from inside */
    rect(rgb, 46, 43, 46, 47, 92, 56, 28); rect(rgb, 44, 45, 48, 45, 92, 56, 28);
    for (int x = 42; x <= 50; x++) glow(rgb, x, 52, 255, 180, 60, 60);              /* its light on the snow */
    /* smoke */
    for (int i = 0; i < 6; i++) {
        float *s = X->snow.smoke[i];
        s[1] -= 0.11f; s[0] += 0.05f + (float)isin((unsigned)(i * 40) + t * 2u) * 0.0012f;
        if (s[1] < 9.0f) { s[1] = 28.0f; s[0] = 47.0f; }
        int k = (int)((s[1] - 9.0f) * 6.0f);
        glow(rgb, (int)s[0], (int)s[1], 200, 205, 215, k); glow(rgb, (int)s[0] + 1, (int)s[1], 200, 205, 215, k / 2);
        glow(rgb, (int)s[0], (int)s[1] - 1, 200, 205, 215, k / 2);
    }
    /* snowman */
    disc(rgb, 44, 99, 11, 240, 244, 252); disc(rgb, 44, 85, 8, 240, 244, 252); disc(rgb, 44, 73, 6, 240, 244, 252);
    for (int y = 46; y <= 53; y++) put(rgb, 26, y, 196, 206, 232);                 /* shaded side */
    rect(rgb, 19, 33, 24, 33, 20, 20, 26); rect(rgb, 20, 30, 23, 32, 20, 20, 26);  /* hat */
    rect(rgb, 20, 32, 23, 32, 190, 30, 30);
    put(rgb, 21, 36, 15, 15, 20); put(rgb, 23, 36, 15, 15, 20);                    /* eyes */
    put(rgb, 22, 37, 255, 130, 20); put(rgb, 23, 37, 255, 130, 20);                /* carrot nose */
    rect(rgb, 19, 39, 24, 39, 200, 30, 35); rect(rgb, 24, 40, 25, 42, 200, 30, 35);        /* scarf */
    put(rgb, 22, 42, 15, 15, 20); put(rgb, 22, 44, 15, 15, 20); put(rgb, 22, 48, 15, 15, 20);       /* buttons */
    for (int k = 0; k < 4; k++) { put(rgb, 17 - k, 42 - k, 96, 60, 30); put(rgb, 26 + k, 42 - k, 96, 60, 30); }   /* stick arms */
    flakes_draw(X->snow.f, NFLAKE, rgb, t);
}

/* ================================================================ strings of lights */
static void lights_init(void) { X->lights.t = 0; }

static void lights_frame(uint8_t *rgb)
{
    static const uint8_t col[5][3] = { {255, 35, 25}, {40, 225, 70}, {50, 100, 255}, {255, 200, 35}, {255, 70, 210} };
    uint32_t t = X->lights.t++;
    unsigned mode = (t / 180u) % 5u;                  /* a new pattern every six seconds */
    for (unsigned i = 0; i < W * H * 3; i++) rgb[i] = 0;
    for (int s = 0; s < 5; s++) {
        int base = 3 + s * 12;
        for (int x = 0; x < W; x++) {                 /* the wire sags between its ends */
            int y = base + 7 - (x - 32) * (x - 32) * 7 / 1024;
            put(rgb, x, y, 14, 52, 22);
            int n = (x - 2 - (s & 1) * 3);
            if (n < 0 || n % 6) continue;
            int i = n / 6, c = (i + s * 2) % 5, k;
            switch (mode) {
            case 0:  k = 215 + isin((unsigned)(i * 50 + s * 90) + t * 4u) * 40 / 127; break;                 /* all on, shimmering */
            case 1:  k = ((i + s + (int)(t / 5u)) % 4 == 0) ? 255 : 26; break;                              /* chase */
            case 2:  k = (((i + s) & 1) == (int)((t / 14u) & 1u)) ? 255 : 26; break;                        /* odd and even in turn */
            case 3:  k = (hash2(i * 16 + s, (int)(t / 7u)) % 5 < 2) ? 255 : 30; break;                      /* random twinkle */
            default: { int w = isin((unsigned)(x * 3) - t * 5u); k = w > 0 ? 40 + w * 215 / 127 : 40; }     /* a wave rolling along */
            }
            const uint8_t *q = col[c];
            for (int dy = 1; dy <= 3; dy++) for (int dx = 0; dx <= 1; dx++) put(rgb, x + dx, y + dy, q[0] * k / 255, q[1] * k / 255, q[2] * k / 255);
            put(rgb, x, y + 1, 150, 150, 150); put(rgb, x + 1, y + 1, 150, 150, 150);          /* the cap */
            if (k > 120) {                            /* halo */
                for (int dy = 1; dy <= 3; dy++) { glow(rgb, x - 1, y + dy, q[0], q[1], q[2], k / 4); glow(rgb, x + 2, y + dy, q[0], q[1], q[2], k / 4); }
                glow(rgb, x, y + 4, q[0], q[1], q[2], k / 3); glow(rgb, x + 1, y + 4, q[0], q[1], q[2], k / 3);
                glow(rgb, x - 1, y + 4, q[0], q[1], q[2], k / 8); glow(rgb, x + 2, y + 4, q[0], q[1], q[2], k / 8);
            }
        }
    }
}

/* ================================================================ spinning peppermint */
static unsigned angle256(int dx, int dy)              /* direction of (dx, dy) in 1/256ths of a turn */
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int a = ax == 0 && ay == 0 ? 0 : (ax >= ay ? ay * 32 / ax : 64 - ax * 32 / ay);        /* 0..64 over the first quarter */
    a = a + (a * (64 - a) * (a - 32)) / 6000;         /* small correction toward a true arctangent */
    if (dx < 0) a = 128 - a;
    if (dy < 0) a = 256 - a;
    return (unsigned)a & 255u;
}

static void mint_init(void)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int dx = 2 * x - 63, dy = 2 * y - 63, d2 = dx * dx + dy * dy, r = 0;
            while (r * r < d2) r++;                    /* radius in half pixels */
            X->mint.angle[y * W + x] = (uint8_t)angle256(dx, dy);
            X->mint.radius[y * W + x] = (uint8_t)(r > 255 ? 255 : r);
        }
    flakes_init(X->mint.f, NFLAKE);
    X->mint.t = 0;
}

static void mint_frame(uint8_t *rgb)
{
    uint32_t t = X->mint.t++;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int r = X->mint.radius[y * W + x];
            if (r > 54) { put(rgb, x, y, 5, 40 - y / 4, 20); continue; }           /* deep green behind */
            if (r > 51) { put(rgb, x, y, 150, 150, 160); continue; }               /* rim */
            unsigned a = X->mint.angle[y * W + x] + (unsigned)(r * 3 / 2) + t * 2u;        /* the stripes curl with distance and turn with time */
            unsigned stripe = (a & 255u) * 12u / 256u;
            int red = stripe % 2 == 0, thin = (stripe % 4 == 1) && ((a & 255u) * 12u % 256u) > 96 && ((a & 255u) * 12u % 256u) < 160;
            int cr = red ? 225 : (thin ? 40 : 250), cg = red ? 20 : (thin ? 170 : 250), cb = red ? 35 : (thin ? 70 : 250);
            int shade = 256 - r * r / 20;              /* darker toward the edge, like a rounded sweet */
            int dx = x - 22, dy = y - 20, hl = 70 - (dx * dx + dy * dy) * 2;       /* glossy highlight */
            if (hl < 0) hl = 0;
            put(rgb, x, y, cr * shade / 256 + hl, cg * shade / 256 + hl, cb * shade / 256 + hl);
        }
    flakes_draw(X->mint.f, 24, rgb, t);
}

/* ================================================================ Santa's sleigh across the moon */
static void sprite(uint8_t *rgb, const char *const *rows, int n, int x0, int y0)
{
    for (int y = 0; y < n; y++)
        for (int x = 0; rows[y][x]; x++) {
            int r, g, b;
            switch (rows[y][x]) {
            case 'b': r = 150; g = 96;  b = 52;  break;        /* reindeer */
            case 'd': r = 96;  g = 58;  b = 30;  break;        /* darker brown */
            case 'a': r = 214; g = 190; b = 150; break;        /* antlers */
            case 'r': r = 230; g = 24;  b = 30;  break;        /* red */
            case 'w': r = 250; g = 250; b = 250; break;
            case 'g': r = 240; g = 190; b = 50;  break;        /* gold */
            case 'k': r = 26;  g = 22;  b = 30;  break;
            case 'p': r = 244; g = 190; b = 160; break;        /* face */
            case 'n': r = 60;  g = 150; b = 70;  break;        /* sack */
            default: continue;
            }
            put(rgb, x0 + x, y0 + y, r, g, b);
        }
}

static void sleigh_init(void)
{
    for (int i = 0; i < 40; i++) { X->sleigh.star[i][0] = (uint8_t)(fx_rnd() % W); X->sleigh.star[i][1] = (uint8_t)(fx_rnd() % 46); X->sleigh.star[i][2] = (uint8_t)fx_rnd(); }
    for (int i = 0; i < NSPARK; i++) X->sleigh.slife[i] = 0;
    X->sleigh.t = 0;
}

static void sleigh_frame(uint8_t *rgb)
{
    static const char *const deer_a[7] = { ".......a.a", "........aa", ".......bb.", "dbbbbbbbb.", ".bbbbbbb..", ".b.b.b.b..", "d...b...d." };
    static const char *const deer_b[7] = { ".......a.a", "........aa", ".......bb.", "dbbbbbbbb.", ".bbbbbbb..", "..bb.bb...", ".d.....d.." };
    static const char *const sled[9]   = { "...nn.wr....", "..nnnnrrw...", "..nnnnppr...", ".rnnnrwwr...", "rrrrrrrrrr.g", "rrrrrrrrrrg.", ".rrrrrrrrr..", "..g.....g...", ".gggggggggg." };
    uint32_t t = X->sleigh.t++;
    sky(rgb, 2, 3, 18, 10, 18, 52);
    for (int i = 0; i < 40; i++) {
        int k = 100 + isin(X->sleigh.star[i][2] + t * (2u + ((unsigned)i & 3u))) * 100 / 127;
        glow(rgb, X->sleigh.star[i][0], X->sleigh.star[i][1], 255, 250, 230, k);
    }
    disc(rgb, 88, 42, 27, 250, 244, 200);              /* moon, with a few craters */
    disc(rgb, 80, 36, 5, 226, 218, 172); disc(rgb, 95, 49, 4, 226, 218, 172); disc(rgb, 90, 32, 3, 232, 224, 180);
    for (int x = 0; x < W; x++) {                      /* snowy rooftops and chimneys below */
        int gy = 56 + isin((unsigned)(x * 4 + 30)) / 60;
        for (int y = gy; y < H; y++) put(rgb, x, y, 190, 204, 236);
    }
    for (int k = 0; k < 3; k++) {
        int hx = 4 + k * 22, hy = 50 - (k & 1) * 3;
        rect(rgb, hx, hy, hx + 12, 60, 22, 22, 40);
        for (int j = 0; j <= 6; j++) rect(rgb, hx - 1 + j, hy - 1 - j, hx + 13 - j, hy - 1 - j, 214, 224, 246);
        rect(rgb, hx + 9, hy - 8, hx + 10, hy - 3, 60, 34, 34);
        rect(rgb, hx + 2, hy + 3, hx + 4, hy + 5, 255, 200, 70); rect(rgb, hx + 8, hy + 3, hx + 10, hy + 5, 255, 200, 70);
    }
    /* the team flies left to right on a rising and falling path, then comes round again */
    int period = 330, f = (int)(t % (unsigned)period);
    int lead = -8 + f * 150 / period;                  /* x of the leading reindeer's nose */
    int arc = isin((unsigned)(f * 128 / period)) * 14 / 127;
    int y0 = 30 - arc;
    for (int k = 0; k < 3; k++) {
        int dx = lead - 10 - k * 11, dy = y0 + isin((unsigned)(k * 50) + t * 12u) / 90;
        sprite(rgb, ((t / 5u + (unsigned)k) & 1u) ? deer_a : deer_b, 7, dx, dy);
        if (k == 0) put(rgb, dx + 9, dy + 3, 255, 30, 30);          /* the leader's red nose */
        for (int x = dx - 2; x < dx + 1; x++) put(rgb, x, dy + 4, 190, 160, 90);   /* harness */
    }
    int sx = lead - 10 - 2 * 11 - 13, sy = y0 - 1;
    for (int x = sx + 11; x < sx + 14; x++) put(rgb, x, sy + 5, 190, 160, 90);     /* reins */
    sprite(rgb, sled, 9, sx, sy);
    /* a trail of sparks behind the sleigh */
    if ((t & 1u) == 0) {
        int i = (int)((t / 2u) % NSPARK);
        X->sleigh.sx[i] = (float)sx - 1.0f; X->sleigh.sy[i] = (float)sy + 4.0f + frnd() * 4.0f; X->sleigh.slife[i] = 40;
    }
    for (int i = 0; i < NSPARK; i++) {
        if (!X->sleigh.slife[i]) continue;
        X->sleigh.slife[i]--; X->sleigh.sy[i] += 0.12f; X->sleigh.sx[i] -= 0.15f;
        glow(rgb, (int)X->sleigh.sx[i], (int)X->sleigh.sy[i], 255, 220, 120, X->sleigh.slife[i] * 6);
    }
}

/* ================================================================ fireplace with stockings */
#define FB_W 32
#define FB_H 30
static void hearth_sim(void)
{
    uint8_t (*h)[FB_W] = X->hearth.heat;
    unsigned total = 0;
    for (unsigned x = 0; x < FB_W; x++) {
        uint32_t r = fx_rnd();
        int edge = (int)(x < FB_W / 2 ? x : FB_W - 1 - x), v = 110 + (int)(r & 127) + (edge > 4 ? 18 : edge * 6 - 40);
        if ((r >> 8) % 7 == 0) v -= 90;
        h[FB_H + 1][x] = sat8((h[FB_H + 1][x] + v) / 2); h[FB_H + 2][x] = h[FB_H + 1][x]; h[FB_H][x] = h[FB_H + 1][x];
    }
    for (unsigned y = 0; y < FB_H; y++)
        for (unsigned x = 0; x < FB_W; x++) {
            uint32_t r = fx_rnd();
            unsigned xm = (x + (r & 3u) % 3u + FB_W - 1) % FB_W, xl = (xm + FB_W - 1) % FB_W, xr = (xm + 1) % FB_W;
            int v = (h[y + 1][xl] + 3 * h[y + 1][xm] + h[y + 1][xr] + 3 * h[y + 2][xm]) / 8 - 3 - (int)((r >> 8) % 10);
            h[y][x] = (uint8_t)(v < 0 ? 0 : v);
            total += h[y][x];
        }
    X->hearth.glow = (uint16_t)((X->hearth.glow * 7u + total / 150u) / 8u);        /* how bright the room is, smoothed */
}

static void hearth_init(void)
{
    for (unsigned y = 0; y < 34; y++) for (unsigned x = 0; x < FB_W; x++) X->hearth.heat[y][x] = 0;
    X->hearth.glow = 0; X->hearth.t = 0;
    for (int i = 0; i < 50; i++) hearth_sim();         /* start with the fire already going */
}

static void stocking(uint8_t *rgb, int x, int y, int green)
{
    int r = green ? 30 : 205, g = green ? 150 : 28, b = green ? 60 : 34;
    rect(rgb, x, y, x + 4, y + 1, 245, 245, 250);      /* cuff */
    rect(rgb, x + 1, y + 2, x + 4, y + 8, r, g, b);    /* leg */
    rect(rgb, x + 1, y + 8, x + 7, y + 11, r, g, b);   /* foot */
    put(rgb, x + 7, y + 8, 0, 0, 0); put(rgb, x + 1, y + 11, 0, 0, 0);
    rect(rgb, x + 6, y + 10, x + 7, y + 11, 245, 245, 250);    /* toe */
    put(rgb, x + 2, y - 1, 170, 150, 110);             /* loop it hangs by */
}

static void hearth_frame(uint8_t *rgb)
{
    uint32_t t = X->hearth.t++;
    hearth_sim();
    int light = 120 + (X->hearth.glow > 135 ? 135 : X->hearth.glow);       /* 120..255: the fire lights the bricks */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int row = y / 4, bx = (x + (row & 1) * 4) % 8;
            int mortar = (y % 4 == 3) || bx == 7;
            uint32_t hsh = hash2((x + (row & 1) * 4) / 8, row);
            int r = mortar ? 58 : 128 + (int)(hsh & 31) - 16, g = mortar ? 50 : 46 + (int)((hsh >> 5) & 15) - 8, b = mortar ? 46 : 32;
            int near = 255 - ((x - 32) * (x - 32) + (y - 46) * (y - 46)) / 22;     /* brighter near the fire */
            if (near < 90) near = 90;
            int k = light * near / 255;
            put(rgb, x, y, r * k / 255, g * k / 255 + (k > 200 ? 6 : 0), b * k / 300);
        }
    rect(rgb, 0, 60, 63, 63, 70 * light / 255, 62 * light / 255, 58 * light / 255);        /* stone hearth */
    rect(rgb, 14, 26, 49, 59, 26, 16, 14);             /* the surround, then the dark opening */
    rect(rgb, 16, 28, 47, 59, 6, 3, 2);
    uint8_t (*h)[FB_W] = X->hearth.heat;
    for (int y = 0; y < FB_H; y++)
        for (int x = 0; x < FB_W; x++) {
            int v = h[y][x];
            if (v > 18) put(rgb, 16 + x, 28 + y, v * 4, (v - 60) * 2, (v - 200) * 4);
        }
    rect(rgb, 20, 57, 43, 59, 58, 32, 14); rect(rgb, 24, 55, 39, 56, 74, 42, 18);           /* logs */
    for (int x = 21; x < 43; x += 3) glow(rgb, x, 57, 255, 120, 20, 90 + (int)(hash2(x, (int)(t / 4u)) & 127));     /* embers */
    rect(rgb, 3, 15, 60, 18, 112 * light / 255, 70 * light / 255, 34 * light / 255);       /* mantel */
    rect(rgb, 3, 15, 60, 15, 150 * light / 255, 98 * light / 255, 50 * light / 255);
    for (int x = 4; x <= 59; x++) {                    /* garland along the mantel, with lights */
        int gy = 13 + ((x / 3) & 1);
        put(rgb, x, gy, 18, 110 * light / 255, 40); put(rgb, x, gy + 1 - 2 * ((x / 3) & 1), 12, 84 * light / 255, 30);
        if (x % 5 == 2) {
            const uint8_t *c = bulb[(x / 5) % 5];
            int k = 110 + isin((unsigned)(x * 23) + t * 6u) * 140 / 127;
            if (k < 60) k = 60;
            put(rgb, x, gy, c[0] * k / 255, c[1] * k / 255, c[2] * k / 255);
        }
    }
    stocking(rgb, 5, 20, 0); stocking(rgb, 52, 20, 1);
    stocking(rgb, 20, 20, 1); stocking(rgb, 37, 20, 0);
}

/* ================================================================ scrolling greeting */
static const char greeting[] = "MERRY CHRISTMAS  *  HO HO HO  *  ";
static const uint8_t *glyph(char c)
{
    static const uint8_t f[13][7] = {
        {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},        /* A C E */
        {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x1F,0x04,0x04,0x04,0x04,0x04,0x1F}, {0x11,0x1B,0x15,0x15,0x11,0x11,0x11},        /* H I M */
        {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},        /* O R S */
        {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, {0x04,0x15,0x0E,0x1F,0x0E,0x15,0x04},        /* T Y * */
        {0, 0, 0, 0, 0, 0, 0} };
    static const char order[] = "ACEHIMORSTY*";
    for (int i = 0; order[i]; i++) if (order[i] == c) return f[i];
    return f[12];
}

static void greet_init(void) { flakes_init(X->greet.f, NFLAKE); X->greet.t = 0; }

static void greet_frame(uint8_t *rgb)
{
    uint32_t t = X->greet.t++;
    sky(rgb, 3, 16, 14, 8, 44, 30);
    for (int i = 0; i < 26; i++) {                     /* stars above and below the words */
        uint32_t h = hash2(i, 99);
        int k = 60 + isin((h >> 8) + t * (2u + ((unsigned)i & 3u))) * 60 / 127;
        glow(rgb, (int)(h % W), (int)((h >> 16) % H), 255, 240, 200, k);
    }
    flakes_draw(X->greet.f, NFLAKE, rgb, t);
    const int cell = 12, len = (int)sizeof greeting - 1;        /* letters 10 wide and 21 tall, 2 apart */
    int scroll = (int)(t % (unsigned)(cell * len));
    for (int x = 0; x < W; x++) {
        int px = x + scroll, ci = (px / cell) % len, sub = px % cell;
        if (sub >= 10) continue;                       /* gap between letters */
        char c = greeting[ci];
        const uint8_t *g = glyph(c);
        int col = sub / 2, wave = isin((unsigned)(px * 3) + t * 4u) * 4 / 127;
        for (int row = 0; row < 7; row++) {
            if (!((g[row] >> (4 - col)) & 1)) continue;
            int above = row > 0 && ((g[row - 1] >> (4 - col)) & 1);
            for (int k = 0; k < 3; k++) {
                int y = 21 + wave + row * 3 + k, r, gg, b;
                if (c == '*') { r = 250; gg = 215; b = 90; }
                else if (ci & 1) { r = 40; gg = 205; b = 75; }
                else { r = 235; gg = 30; b = 38; }
                if (!above && k == 0) { r = 250; gg = 250; b = 250; }          /* a line of snow on top of every stroke */
                put(rgb, x, y, r, gg, b);
                if (k == 2 && !(row < 6 && ((g[row + 1] >> (4 - col)) & 1))) put(rgb, x, y + 1, r / 4, gg / 4, b / 4);   /* shadow under it */
            }
        }
    }
}

/* ================================================================ falling snowflakes */
/* Three sizes of six-armed crystal, drawn as pixel art. Small ones are far away: dimmer and slower. */
static const char *const crystal_s[5]  = { "#.#.#", ".###.", "#####", ".###.", "#.#.#" };
static const char *const crystal_m[7]  = { "...#...", ".#.#.#.", "..###..", "#######", "..###..", ".#.#.#.", "...#..." };
static const char *const crystal_l[11] = { ".....#.....", "...#.#.#...", "....###....", ".#...#...#.", "#.#..#..#.#", ".#########.",
                                           "#.#..#..#.#", ".#...#...#.", "....###....", "...#.#.#...", ".....#....." };

static void crystal_place(int i, int anywhere)
{
    static const uint8_t dim[3] = { 5, 7, 11 };
    X->sf.size[i] = (uint8_t)(i < 4 ? 2 : i < 11 ? 1 : 0);              /* 4 large, 7 medium, 11 small */
    X->sf.x[i] = frnd() * (float)(W + 8) - 4.0f;
    X->sf.y[i] = anywhere ? frnd() * (float)(H + 12) - 12.0f : -(float)dim[X->sf.size[i]] - frnd() * 10.0f;
    X->sf.v[i] = (0.10f + 0.07f * frnd()) * (float)(1 + X->sf.size[i]) + 0.05f;     /* nearer flakes fall faster */
    X->sf.phase[i] = (uint8_t)fx_rnd();
}

static void sf_init(void)
{
    flakes_init(X->sf.dust, NFLAKE);
    for (int i = 0; i < NCRYSTAL; i++) crystal_place(i, 1);
    X->sf.t = 0;
}

static void sf_frame(uint8_t *rgb)
{
    static const char *const *const art[3] = { crystal_s, crystal_m, crystal_l };
    static const uint8_t dim[3] = { 5, 7, 11 };
    uint32_t t = X->sf.t++;
    sky(rgb, 2, 6, 30, 14, 34, 78);
    for (int x = 0; x < W; x++) {                      /* a drift of snow along the bottom */
        int gy = 59 + isin((unsigned)(x * 3 + 20)) / 45 - isin((unsigned)(x * 7 + 100)) / 90;
        for (int y = gy; y < H; y++) put(rgb, x, y, 214 + (y - gy) * 6, 226 + (y - gy) * 4, 248);
    }
    flakes_draw(X->sf.dust, NFLAKE, rgb, t);           /* fine snow in the distance */
    for (int i = NCRYSTAL - 1; i >= 0; i--) {          /* small crystals first, so the big ones pass in front */
        int s = X->sf.size[i], n = dim[s];
        X->sf.y[i] += X->sf.v[i];
        float sway = (float)isin(X->sf.phase[i] + t * (2u + (unsigned)s)) * (1.0f / 127.0f) * (1.5f + (float)s * 1.5f);
        if (X->sf.y[i] > (float)H) crystal_place(i, 0);
        int x0 = (int)(X->sf.x[i] + sway), y0 = (int)X->sf.y[i];
        /* each crystal glints as it falls; the far ones are bluer and dimmer */
        int shimmer = isin(X->sf.phase[i] * 3u + t * 5u);
        int k = (s == 2 ? 215 : s == 1 ? 150 : 95) + shimmer * 40 / 127;
        const char *const *rows = art[s];
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++)
                if (rows[y][x] == '#') glow(rgb, x0 + x, y0 + y, s == 0 ? 190 : 235, s == 0 ? 215 : 245, 255, k);
        if (s == 2) glow(rgb, x0 + 5, y0 + 5, 255, 255, 255, 120);     /* a bright heart */
    }
}

/* ================================================================ */
void xmas_init(unsigned id)
{
    switch (id) {
    case FX_TREE:       tree_init(); break;
    case FX_SNOW:       snow_init(); break;
    case FX_LIGHTS:     lights_init(); break;
    case FX_PEPPERMINT: mint_init(); break;
    case FX_SLEIGH:     sleigh_init(); break;
    case FX_HEARTH:     hearth_init(); break;
    case FX_SNOWFLAKES: sf_init(); break;
    default:            greet_init(); break;
    }
}

void xmas_frame(unsigned id, uint8_t *rgb)
{
    switch (id) {
    case FX_TREE:       tree_frame(rgb); break;
    case FX_SNOW:       snow_frame(rgb); break;
    case FX_LIGHTS:     lights_frame(rgb); break;
    case FX_PEPPERMINT: mint_frame(rgb); break;
    case FX_SLEIGH:     sleigh_frame(rgb); break;
    case FX_HEARTH:     hearth_frame(rgb); break;
    case FX_SNOWFLAKES: sf_frame(rgb); break;
    default:            greet_frame(rgb); break;
    }
}
