/* A small kit for drawing jointed figures a couple of dozen pixels tall: limbs that reach for a point, a
 * Santa hat, an elf and a reindeer seen from the side. Shared by effects_antics.c and effects_scenes.c.
 * Everything is static inline, as in effects_draw.h, so each file carries only what it uses. */
#ifndef EFFECTS_FIGURES_H
#define EFFECTS_FIGURES_H
#include "effects.h"
#include "effects_draw.h"

static inline float frnd(void) { return (float)(fx_rnd() & 0xFFFFu) / 65536.0f; }

/* smooth noise along a line, 0..1 */
static inline float vnoise(float x)
{
    int i = (int)x;
    if ((float)i > x) i--;
    float f = x - (float)i;
    float a = (float)(hash2(i, 77) & 0xFFFFu) * (1.0f / 65535.0f), b = (float)(hash2(i + 1, 77) & 0xFFFFu) * (1.0f / 65535.0f);
    return a + (b - a) * (f * f * (3.0f - 2.0f * f));
}

/* a point of light at a place between pixels, shared among the four it lies over */
static inline void splat(uint8_t *rgb, float x, float y, int r, int g, int b, int k)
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

/* the same, but painted over what is there instead of added to it */
static inline void dab(uint8_t *rgb, float x, float y, int r, int g, int b, int k)
{
    x -= 0.5f; y -= 0.5f;
    int ix = (int)x, iy = (int)y;
    if ((float)ix > x) ix--;
    if ((float)iy > y) iy--;
    float fx = x - (float)ix, fy = y - (float)iy, fk = (float)k;
    blend(rgb, ix, iy, r, g, b, (int)(fk * (1 - fx) * (1 - fy)));
    blend(rgb, ix + 1, iy, r, g, b, (int)(fk * fx * (1 - fy)));
    blend(rgb, ix, iy + 1, r, g, b, (int)(fk * (1 - fx) * fy));
    blend(rgb, ix + 1, iy + 1, r, g, b, (int)(fk * fx * fy));
}

static inline float lerp(float a, float b, float k) { return a + (b - a) * k; }
static inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
/* 0 before a, 1 after b, eased in between: the workhorse of every timeline here */
static inline float ramp(float t, float a, float b) { return smooth((t - a) / (b - a)); }

/* an ellipse with soft edges, painted over what is there */
static inline void oval(uint8_t *rgb, float cx, float cy, float rx, float ry, int r, int g, int b, int k)
{
    int y0 = (int)(cy - ry - 1), y1 = (int)(cy + ry + 1), x0 = (int)(cx - rx - 1), x1 = (int)(cx + rx + 1);
    if (y0 < 0) y0 = 0;
    if (x0 < 0) x0 = 0;
    if (y1 > H - 1) y1 = H - 1;
    if (x1 > W - 1) x1 = W - 1;
    float ix = 1.0f / (rx * rx), iy = 1.0f / (ry * ry), edge = 2.0f / (rx < ry ? rx : ry);      /* how fast it fades at the rim */
    if (edge > 1.0f) edge = 1.0f;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d2 = dx * dx * ix + dy * dy * iy;
            if (d2 >= 1.0f) continue;
            float a = (1.0f - d2) / edge;
            blend(rgb, x, y, r, g, b, a >= 1.0f ? k : (int)(a * (float)k));
        }
}

/* Where the joint of a two-part limb falls when it runs from (x0, y0) to (x1, y1): on the side `bend` says.
 * For a limb hanging down, +1 puts the joint toward -x and -1 toward +x. Too long a reach leaves it straight. */
static inline void joint2(float x0, float y0, float x1, float y1, float l1, float l2, float bend, float *jx, float *jy)
{
    float dx = x1 - x0, dy = y1 - y0, d = fsqrt(dx * dx + dy * dy);
    if (d < 0.01f) { d = 0.01f; dx = 0.01f; dy = 0; }
    if (d >= l1 + l2 - 0.02f) { float k = l1 / (l1 + l2); *jx = x0 + dx * k; *jy = y0 + dy * k; return; }
    float a = (l1 * l1 - l2 * l2 + d * d) / (2 * d), h2 = l1 * l1 - a * a, h = h2 > 0 ? fsqrt(h2) : 0;
    *jx = x0 + (dx * a - dy * h * bend) / d;
    *jy = y0 + (dy * a + dx * h * bend) / d;
}

static inline void limb(uint8_t *rgb, float x0, float y0, float x1, float y1, float l1, float l2, float bend,
                        float w0, float w1, int r, int g, int b)
{
    float jx, jy, wm = (w0 + w1) * 0.5f;
    joint2(x0, y0, x1, y1, l1, l2, bend, &jx, &jy);
    thick_line(rgb, x0, y0, jx, jy, w0, wm, r, g, b, 256);
    thick_line(rgb, jx, jy, x1, y1, wm, w1, r, g, b, 256);
}

/* A Santa hat on a head whose crown is at (x, y): `wide` across the fur band, its tail falling to the side
 * `flop` (+1 right, -1 left) and thrown further out by `swing`. */
static inline void santa_hat(uint8_t *rgb, float x, float y, float wide, float flop, float swing)
{
    float px = x + flop * wide * 0.10f, py = y - wide * 0.92f;                                  /* the peak */
    float tx = x + flop * wide * (0.66f + swing * 0.30f), ty = y - wide * (0.50f + fabs_(swing) * 0.22f);
    thick_line(rgb, x, y - wide * 0.52f, px, py, wide * 0.80f, wide * 0.36f, 208, 30, 36, 256);    /* its round end stops at the band */
    thick_line(rgb, px, py, tx, ty, wide * 0.36f, wide * 0.20f, 186, 22, 30, 256);
    thick_line(rgb, x - wide * 0.50f, y - 0.6f, x + wide * 0.50f, y - 0.6f, 1.4f, 1.4f, 246, 246, 240, 256);
    soft_disc(rgb, tx, ty + 0.3f, fmax_(1.15f, wide * 0.20f), 252, 252, 246, 520, 0);
}

/* ---------------------------------------------------------------- an elf */
enum { ELF_SHUT, ELF_SMILE, ELF_OPEN, ELF_GRIT };
typedef struct {
    float x, y, s;              /* the ground under the hips; 1 = about 21 pixels to the tip of the cap */
    float face;                 /* +1 looking right, -1 left */
    float drop, lean;           /* hips lowered; shoulders ahead of the hips */
    float hand[2][2];           /* [0] far arm, [1] near arm: the hand from its shoulder, x forward and y down */
    float foot[2][2];           /* the ankles from the ground point, the same way round */
    float elbow[2], knee[2];    /* which way each joint goes: +1 forward, -1 back */
    float bulk, nod, swing;     /* build; head forward and down; the cap's tail thrown back */
    float flush;                /* 0..1 red in the face */
    uint8_t mouth, eyes;        /* ELF_...; 0 open, 1 shut in a smile, 2 wide */
    uint8_t tunic[3], cap[3];
} elf_t;

/* an elf standing at ease; `colour` picks one of three outfits */
static inline void elf_stand(elf_t *e, float x, float y, float s, float face, int colour)
{
    static const uint8_t tunic[3][3] = { { 44, 150, 72 }, { 200, 44, 48 }, { 40, 128, 170 } };
    static const uint8_t cap[3][3] = { { 204, 36, 42 }, { 40, 144, 70 }, { 226, 170, 44 } };
    e->x = x; e->y = y; e->s = s; e->face = face; e->drop = 0; e->lean = 0;
    e->hand[0][0] = 0.6f; e->hand[0][1] = 5.0f; e->hand[1][0] = -0.4f; e->hand[1][1] = 5.0f;
    e->foot[0][0] = 1.0f; e->foot[0][1] = 0; e->foot[1][0] = -0.8f; e->foot[1][1] = 0;
    e->elbow[0] = e->elbow[1] = -1; e->knee[0] = e->knee[1] = 1;
    e->bulk = 1; e->nod = 0; e->swing = 0; e->flush = 0; e->mouth = ELF_SMILE; e->eyes = 0;
    for (int i = 0; i < 3; i++) { e->tunic[i] = tunic[colour % 3][i]; e->cap[i] = cap[colour % 3][i]; }
}

/* where the elf's shoulders (base of the neck) are on the picture: hands are placed from here */
static inline void elf_shoulder(const elf_t *e, float *sx, float *sy)
{
    *sx = e->x + e->lean * e->face * e->s;
    *sy = e->y - (11.2f - e->drop) * e->s;
}

static inline void elf_leg(uint8_t *rgb, const elf_t *e, int i, float hx, float hy, int shade)
{
    float s = e->s, f = e->face, ax = e->x + e->foot[i][0] * f * s, ay = e->y + e->foot[i][1] * s - 0.9f * s, jx, jy;
    float px = hx + (i ? -0.5f : 0.7f) * f * s;
    joint2(px, hy, ax, ay, 3.0f * s, 3.0f * s, -e->knee[i] * f, &jx, &jy);
    thick_line(rgb, px, hy, jx, jy, 2.3f * s, 1.9f * s, e->tunic[0] * shade >> 9, e->tunic[1] * shade >> 9, e->tunic[2] * shade >> 9, 256);
    thick_line(rgb, jx, jy, ax, ay, 1.8f * s, 1.5f * s, 240 * shade >> 8, 240 * shade >> 8, 234 * shade >> 8, 256);
    for (int k = 1; k <= 2; k++) {                                       /* two red rings on the stocking */
        float u = (float)k * 0.36f;
        soft_disc(rgb, jx + (ax - jx) * u, jy + (ay - jy) * u, 0.85f * s, 214 * shade >> 8, 40 * shade >> 8, 44 * shade >> 8, 330, 0);
    }
    thick_line(rgb, ax - 0.5f * f * s, ay + 0.3f * s, ax + 2.3f * f * s, ay + 0.2f * s, 1.8f * s, 1.1f * s, 84 * shade >> 8, 50 * shade >> 8, 34 * shade >> 8, 256);
    dab(rgb, ax + 3.0f * f * s, ay - 0.9f * s, 84 * shade >> 8, 50 * shade >> 8, 34 * shade >> 8, 256);       /* the curled toe */
}

static inline void elf_arm(uint8_t *rgb, const elf_t *e, int i, float sx, float sy, int shade)
{
    float s = e->s, f = e->face, px = sx + (i ? -0.5f : 0.7f) * f * s, py = sy + 1.2f * s, jx, jy;
    float qx = px + e->hand[i][0] * f * s, qy = py + e->hand[i][1] * s;
    joint2(px, py, qx, qy, 2.8f * s, 2.8f * s, -e->elbow[i] * f, &jx, &jy);
    int r = e->tunic[0] * shade >> 8, g = e->tunic[1] * shade >> 8, b = e->tunic[2] * shade >> 8;
    thick_line(rgb, px, py, jx, jy, 2.0f * s * e->bulk, 1.7f * s * e->bulk, r, g, b, 256);
    thick_line(rgb, jx, jy, qx, qy, 1.7f * s * e->bulk, 1.5f * s, r, g, b, 256);
    soft_disc(rgb, qx, qy, 1.25f * s, 238 * shade >> 8, 190 * shade >> 8, 152 * shade >> 8, 560, 0);
}

/* parts: 1 = far arm, 2 = legs, 4 = body and head, 8 = near arm, so that something held can go in between */
static inline void elf_parts(uint8_t *rgb, const elf_t *e, int parts)
{
    float s = e->s, f = e->face, b = e->bulk;
    float hx = e->x, hy = e->y - (5.8f - e->drop) * s, sx, sy;
    elf_shoulder(e, &sx, &sy);
    float cx = sx + (0.5f + e->nod) * f * s, cy = sy - 2.9f * s + e->nod * 0.6f * s;
    const uint8_t *tu = e->tunic, *cp = e->cap;
    int sr = (int)lerp(238, 234, e->flush), sg = (int)lerp(190, 104, e->flush), sb = (int)lerp(152, 88, e->flush);

    if (parts & 1) elf_arm(rgb, e, 0, sx, sy, 176);
    if (parts & 2) elf_leg(rgb, e, 0, hx, hy, 176);
    if (parts & 4) {
        thick_line(rgb, hx, hy - 0.2f * s, sx, sy + 1.1f * s, 5.6f * b * s, 4.6f * b * s, tu[0], tu[1], tu[2], 256);
        thick_line(rgb, hx + 1.1f * f * b * s, hy - 0.6f * s, sx + 0.9f * f * b * s, sy + 1.6f * s, 2.0f * s, 1.6f * s, sat8(tu[0] + 46), sat8(tu[1] + 46), sat8(tu[2] + 46), 84);
        thick_line(rgb, hx - 2.5f * b * s, hy - 1.5f * s, hx + 2.5f * b * s, hy - 1.5f * s, 1.0f, 1.0f, 44, 30, 24, 256);
        dab(rgb, hx + 1.3f * f * s, hy - 1.5f * s, 240, 200, 70, 256);
    }
    if (parts & 2) elf_leg(rgb, e, 1, hx, hy, 256);
    if (parts & 4) {
        /* the cap's cone goes on first, behind the head: its tail is thrown back and ends in a bell */
        float px = cx - (1.5f + e->swing * 0.8f) * f * s, py = cy - 6.0f * s;
        float tx = cx - (5.0f + e->swing * 1.8f) * f * s, ty = cy - (3.9f + e->swing * 1.4f) * s;
        thick_line(rgb, cx - 0.4f * f * s, cy - 2.7f * s, px, py, 4.4f * s, 2.2f * s, cp[0], cp[1], cp[2], 256);
        thick_line(rgb, px, py, tx, ty, 2.2f * s, 1.0f * s, cp[0] * 3 >> 2, cp[1] * 3 >> 2, cp[2] * 3 >> 2, 256);
        soft_disc(rgb, tx, ty + 0.2f * s, 1.05f * s, 250, 224, 96, 560, 0);
        thick_line(rgb, cx - 2.0f * f * s, cy + 0.3f * s, cx - 4.4f * f * s, cy - 1.6f * s, 1.7f * s, 0.5f * s, sr - 18, sg - 22, sb - 20, 256);     /* the ear */
        soft_disc(rgb, cx, cy, 3.15f * s, sr, sg, sb, 700, 0);
        soft_disc(rgb, cx + 3.0f * f * s, cy + 0.6f * s, 1.0f * s, sr - 4, sg - 26, sb - 24, 420, 0);                                           /* the nose */
        dab(rgb, cx + 1.3f * f * s, cy + 1.4f * s, 240, 130, 120, 90 + (int)(e->flush * 80));
        float ex = cx + 1.45f * f * s, ey = cy - 0.25f * s;
        if (e->eyes == 1) { dab(rgb, ex - 0.5f, ey, 40, 26, 22, 230); dab(rgb, ex + 0.5f, ey - 0.3f, 40, 26, 22, 230); }
        else soft_disc(rgb, ex, ey, (e->eyes == 2 ? 0.95f : 0.72f) * s, 30, 22, 26, 640, 0);
        float mx = cx + 1.8f * f * s, my = cy + 2.0f * s;
        if (e->mouth == ELF_SMILE) { dab(rgb, mx - 0.5f * f, my, 150, 50, 46, 220); dab(rgb, mx + 0.5f * f, my - 0.4f, 150, 50, 46, 200); }
        else if (e->mouth == ELF_OPEN) soft_disc(rgb, mx, my - 0.1f * s, 0.95f * s, 96, 26, 30, 600, 0);
        else if (e->mouth == ELF_GRIT) { dab(rgb, mx - 0.5f * f, my - 0.1f, 250, 250, 244, 256); dab(rgb, mx + 0.5f * f, my - 0.1f, 250, 250, 244, 256); }
        else dab(rgb, mx, my, 150, 60, 50, 170);
        /* then the crown of the cap over the top of the head, down to a lighter band across the brow */
        float rr = 3.4f * s;
        for (int y = (int)(cy - rr - 1); y <= (int)(cy); y++)
            for (int x = (int)(cx - rr - 1); x <= (int)(cx + rr + 1); x++) {
                float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d2 = dx * dx + dy * dy;
                float edge = -1.45f * s - 0.16f * dx * f - dy;                       /* how far above the brow line */
                if (d2 >= rr * rr || edge <= -0.6f) continue;
                int k = (int)((rr * rr - d2) * 160.0f), band = edge < 0.7f;
                if (k > 256) k = 256;
                if (edge < -0.1f) k = (int)((float)k * (edge + 0.6f) * 2.0f);
                blend(rgb, x, y, band ? sat8(cp[0] + 60) : cp[0], band ? sat8(cp[1] + 60) : cp[1], band ? sat8(cp[2] + 60) : cp[2], k);
            }
    }
    if (parts & 8) elf_arm(rgb, e, 1, sx, sy, 256);
}

static inline void elf_draw(uint8_t *rgb, const elf_t *e) { elf_parts(rgb, e, 15); }

/* ---------------------------------------------------------------- a reindeer from the side */
typedef struct {
    float x, y, s, rot, face;   /* the middle of the body on the picture; size; turned nose-up by rot; +1 faces right */
    float hoof[4][2];           /* far hind, far fore, near hind, near fore: each hoof from the middle of the body, x forward, y down, before turning */
    float nod;                  /* head lowered */
    float hat;                  /* above zero: a Santa hat this wide */
    uint8_t eyes, snow;         /* 0 open, 1 shut, 2 crossed out; snow heaped on the antlers */
} deer_t;
#define DEER_GROUND 8.6f        /* how far below the middle of its body the ground is when it stands */

static inline void deer_stand(deer_t *d, float x, float ground, float s, float face)
{
    d->x = x; d->y = ground - DEER_GROUND * s; d->s = s; d->rot = 0; d->face = face; d->nod = 0; d->hat = 0; d->eyes = 0; d->snow = 0;
    d->hoof[0][0] = -3.6f; d->hoof[1][0] = 4.6f; d->hoof[2][0] = -4.6f; d->hoof[3][0] = 3.6f;
    for (int i = 0; i < 4; i++) d->hoof[i][1] = DEER_GROUND;
}

/* legs at a gallop: ph runs on with the distance covered, amt is how hard it is going */
static inline void deer_gallop(deer_t *d, float ph, float amt)
{
    for (int i = 0; i < 4; i++) {
        float p = ph + ((i & 1) ? 0.0f : 2.7f) + ((i & 2) ? 0.0f : 0.55f), sn = fsin(p);
        d->hoof[i][0] = ((i & 1) ? 3.9f : -4.2f) + ((i & 2) ? 0.0f : 0.9f) + 3.7f * amt * fcos(p);
        d->hoof[i][1] = DEER_GROUND - (sn > 0 ? sn : 0) * 2.8f * amt;
    }
}

static inline void deer_pt(const deer_t *d, float c, float sn, float lx, float ly, float *px, float *py)
{
    *px = d->x + d->face * (lx * c + ly * sn) * d->s;
    *py = d->y + (ly * c - lx * sn) * d->s;
}

static inline void deer_line(uint8_t *rgb, const deer_t *d, float c, float sn, float x0, float y0, float x1, float y1, float w0, float w1, int r, int g, int b, int k)
{
    float ax, ay, bx, by;
    deer_pt(d, c, sn, x0, y0, &ax, &ay);
    deer_pt(d, c, sn, x1, y1, &bx, &by);
    thick_line(rgb, ax, ay, bx, by, w0 * d->s, w1 * d->s, r, g, b, k);
}

static inline void deer_dot(uint8_t *rgb, const deer_t *d, float c, float sn, float x, float y, float rad, int r, int g, int b, int k)
{
    float ax, ay;
    deer_pt(d, c, sn, x, y, &ax, &ay);
    soft_disc(rgb, ax, ay, rad * d->s, r, g, b, k, 0);
}

static inline void deer_leg(uint8_t *rgb, const deer_t *d, float c, float sn, int i, int shade)
{
    float hx = (i & 1) ? 3.3f : -4.0f, hy = 1.8f, jx, jy;
    if (!(i & 2)) hx += 0.9f;
    joint2(hx, hy, d->hoof[i][0], d->hoof[i][1] - 0.6f, 3.7f, 3.7f, (i & 1) ? -1.0f : 1.0f, &jx, &jy);
    deer_line(rgb, d, c, sn, hx, hy, jx, jy, 2.5f, 1.7f, 140 * shade >> 8, 90 * shade >> 8, 54 * shade >> 8, 256);
    deer_line(rgb, d, c, sn, jx, jy, d->hoof[i][0], d->hoof[i][1] - 0.6f, 1.6f, 1.25f, 126 * shade >> 8, 80 * shade >> 8, 48 * shade >> 8, 256);
    deer_dot(rgb, d, c, sn, d->hoof[i][0], d->hoof[i][1] - 0.5f, 0.95f, 40 * shade >> 8, 28 * shade >> 8, 26 * shade >> 8, 560);
}

/* just the neck, head and antlers, for when the rest is out of sight */
static inline void deer_head(uint8_t *rgb, const deer_t *d, float c, float sn)
{
    float n = d->nod;
    for (int far = 1; far >= 0; far--) {                                 /* antlers: the far one first, a shade darker */
        float o = far ? 1.0f : 0.0f;
        int r = far ? 178 : 228, g = far ? 158 : 206, b = far ? 122 : 162;
        deer_line(rgb, d, c, sn, 5.6f + o, -8.4f + n * 1.4f, 4.5f + o, -12.6f + n * 1.2f, 1.0f, 0.8f, r, g, b, 256);
        deer_line(rgb, d, c, sn, 4.5f + o, -12.6f + n * 1.2f, 6.3f + o, -14.8f + n * 1.2f, 0.8f, 0.5f, r, g, b, 256);
        deer_line(rgb, d, c, sn, 5.0f + o, -10.8f + n * 1.3f, 7.3f + o, -12.0f + n * 1.3f, 0.7f, 0.5f, r, g, b, 256);
        deer_line(rgb, d, c, sn, 4.7f + o, -12.2f + n * 1.2f, 2.8f + o, -14.0f + n * 1.2f, 0.7f, 0.5f, r, g, b, 256);
        if (d->snow) {
            deer_dot(rgb, d, c, sn, 6.3f + o, -15.3f + n * 1.2f, 1.3f, 250, 252, 255, 600);
            deer_dot(rgb, d, c, sn, 2.9f + o, -14.6f + n * 1.2f, 1.2f, 250, 252, 255, 600);
            deer_dot(rgb, d, c, sn, 7.3f + o, -12.6f + n * 1.3f, 1.0f, 250, 252, 255, 600);
        }
    }
    deer_line(rgb, d, c, sn, 3.6f, -1.4f, 6.0f, -6.0f + n * 1.2f, 4.4f, 3.1f, 150, 98, 58, 256);                   /* neck */
    deer_line(rgb, d, c, sn, 5.2f, -8.0f + n * 1.4f, 3.5f, -9.5f + n * 1.4f, 1.7f, 0.6f, 126, 80, 48, 256);        /* ear */
    deer_line(rgb, d, c, sn, 5.8f, -6.7f + n * 1.3f, 9.3f, -5.5f + n * 2.4f, 3.9f, 2.5f, 160, 106, 64, 256);       /* head */
    deer_dot(rgb, d, c, sn, 9.3f, -5.3f + n * 2.4f, 1.35f, 206, 172, 132, 420);
    deer_dot(rgb, d, c, sn, 10.3f, -5.7f + n * 2.5f, 1.0f, 38, 26, 24, 620);                                        /* nose */
    float ex, ey;
    deer_pt(d, c, sn, 7.0f, -7.3f + n * 1.6f, &ex, &ey);
    if (d->eyes == 0) { soft_disc(rgb, ex, ey, 0.78f * d->s, 24, 18, 20, 640, 0); dab(rgb, ex + 0.2f, ey - 0.4f, 255, 255, 255, 120); }
    else if (d->eyes == 1) { dab(rgb, ex - 0.5f, ey, 30, 20, 20, 240); dab(rgb, ex + 0.5f, ey, 30, 20, 20, 240); }
    else { dab(rgb, ex - 0.6f, ey - 0.6f, 30, 20, 20, 230); dab(rgb, ex + 0.6f, ey + 0.6f, 30, 20, 20, 230); dab(rgb, ex + 0.6f, ey - 0.6f, 30, 20, 20, 230); dab(rgb, ex - 0.6f, ey + 0.6f, 30, 20, 20, 230); dab(rgb, ex, ey, 30, 20, 20, 230); }
    if (d->hat > 0) {
        float hx, hy;
        deer_pt(d, c, sn, 5.4f, -8.6f + n * 1.4f, &hx, &hy);
        santa_hat(rgb, hx, hy, d->hat, -d->face, 0);
    }
}

static inline void deer_draw(uint8_t *rgb, const deer_t *d)
{
    float c = fcos(d->rot), sn = fsin(d->rot);
    deer_leg(rgb, d, c, sn, 0, 170);
    deer_leg(rgb, d, c, sn, 1, 170);
    deer_dot(rgb, d, c, sn, -7.0f, -1.9f, 1.35f, 242, 234, 222, 560);                                              /* tail */
    deer_line(rgb, d, c, sn, -3.6f, 0.2f, 3.0f, -0.2f, 7.4f, 7.0f, 150, 98, 58, 256);                              /* body */
    deer_line(rgb, d, c, sn, -3.8f, -2.2f, 3.0f, -2.5f, 2.2f, 2.0f, 118, 74, 44, 110);
    deer_line(rgb, d, c, sn, -2.6f, 2.3f, 2.6f, 2.1f, 2.4f, 2.2f, 198, 162, 122, 150);
    deer_head(rgb, d, c, sn);
    deer_dot(rgb, d, c, sn, 4.5f, 0.9f, 2.0f, 214, 186, 150, 300);                                                  /* the pale chest */
    deer_leg(rgb, d, c, sn, 2, 256);
    deer_leg(rgb, d, c, sn, 3, 256);
}

#endif
