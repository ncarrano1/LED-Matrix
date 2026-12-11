/* Cat fur and cat's eyes, shared by the cat who watches the toy train (effects_train.c) and the two who
 * climb the Christmas tree (effects_antics.c).
 *
 * A cat is built from rounded masses of fur, each shaded as a ball would be: lit from the upper left,
 * edged on the right, and streaked with darker and paler strands. They are drawn nearest first, each
 * marking the pixels it fills in `zb` so that the masses behind do not paint over it. */
#ifndef EFFECTS_FUR_H
#define EFFECTS_FUR_H
#include "effects_draw.h"

typedef struct {
    uint8_t *rgb, *zb;
    float bx, by, s;            /* where she sits on the picture, and the size of a unit there */
    int zq, warm;               /* her distance, and how bright the fire is at this moment */
} catctx;

HOT static inline void fur(const catctx *k, float u, float v, float ru, float rv, int layer, int white, float softness)
{
    float cx = k->bx + u * k->s, cy = k->by - v * k->s, rx = ru * k->s, ry = rv * k->s;
    if (rx < 0.5f) rx = 0.5f;
    if (ry < 0.5f) ry = 0.5f;
    if (cx + rx < 0 || cy + ry < 0 || cx - rx > (float)W || cy - ry > (float)H) return;
    int xa = cx - rx - 1.0f < 0 ? 0 : (int)(cx - rx - 1.0f), xb = cx + rx + 1.0f > (float)(W - 1) ? W - 1 : (int)(cx + rx + 1.0f);
    int ya = cy - ry - 1.0f < 0 ? 0 : (int)(cy - ry - 1.0f), yb = cy + ry + 1.0f > (float)(H - 1) ? H - 1 : (int)(cy + ry + 1.0f);
    int zq = k->zq + layer, grain = k->s < 9.0f ? 1 : (int)(k->s * 0.12f);        /* strands look wider as she comes near */
    float ix = 1.0f / rx, iy = 1.0f / ry, edge = ((rx < ry ? rx : ry) * softness + 0.6f) * 256.0f, fire = (float)k->warm * (1.0f / 150.0f);
    for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
            float dx = ((float)x + 0.5f - cx) * ix, dy = ((float)y + 0.5f - cy) * iy, d2 = dx * dx + dy * dy;
            if (d2 >= 1.0f || k->zb[y * W + x] < zq) continue;
            float nz = 1.0f - d2 * 0.6f, key = -dx * 0.42f - dy * 0.50f + nz * 0.72f, rim = dx > 0 ? dx * d2 : 0.0f;
            if (key < 0) key = 0;
            float n = (float)(hash2((x - (int)k->bx) / grain + 4096, (y - (int)k->by) / (grain * 3) + 4096 + layer * 7) & 15u) * (1.0f / 15.0f);
            int r, g, b;
            if (white) {
                float l = (0.40f + 0.58f * key * (0.75f + 0.25f * fire)) * (0.86f + 0.14f * n);
                r = (int)(246.0f * l); g = (int)(238.0f * l); b = (int)(222.0f * l) + (int)(rim * 26.0f);
            } else {
                float l = key * (0.6f + 0.4f * fire);
                l = l * l * 1.35f;                  /* a sheen, not a wash: most of her stays black */
                r = 11 + (int)(l * 46.0f + n * 6.0f); g = 11 + (int)(l * 36.0f + n * 5.0f + rim * 30.0f); b = 15 + (int)(l * 30.0f + n * 6.0f + rim * 28.0f);
            }
            int a = (int)((1.0f - d2) * edge);
            if (a >= 256) { uint8_t *px = k->rgb + (y * W + x) * 3; px[0] = sat8(r); px[1] = sat8(g); px[2] = sat8(b); k->zb[y * W + x] = (uint8_t)zq; }
            else blend(k->rgb, x, y, r, g, b, a);
        }
}

/* An eye: almond-shaped and tilted up at the outer corner, a yellow-green iris paler toward the pupil, an
 * upright pupil that is a slit when she is calm and round when she is about to pounce, the shadow of the
 * upper lid, and a point of light. `open` runs from 0 (shut) to 1. */
static inline void cat_eye(const catctx *k, float u, float v, int side, float lookx, float looky, float open, float wide)
{
    float cx = k->bx + u * k->s, cy = k->by - v * k->s, rx = 0.33f * k->s, ry = 0.24f * k->s * open;
    if (rx < 0.9f) rx = 0.9f;
    if (ry < 0.35f) ry = 0.35f;
    float px = lookx * 0.36f, py = looky * 0.30f, pw = 0.16f + 0.42f * wide;        /* pupil: where, and how wide, as parts of the eye */
    if (pw * rx < 0.55f) pw = 0.55f / rx;
    for (int y = (int)(cy - ry - 1.5f); y <= (int)(cy + ry + 1.5f); y++)
        for (int x = (int)(cx - rx - 1.5f); x <= (int)(cx + rx + 1.5f); x++) {
            if ((unsigned)x >= W || (unsigned)y >= H || k->zb[y * W + x] < k->zq) continue;
            float dx = ((float)x + 0.5f - cx) / rx, dy = ((float)y + 0.5f - cy) / ry + 0.28f * dx * (float)side;     /* the outer corner sits higher */
            float d2 = dx * dx + dy * dy * (1.0f + 0.5f * dx * dx);                                                   /* pinched toward the corners */
            if (d2 >= 1.25f) continue;
            if (d2 >= 1.0f) { blend(k->rgb, x, y, 10, 10, 10, 200); continue; }                                       /* the dark rim round the eye */
            float qx = (dx - px) / pw, qy = (dy - py) / 0.78f, p2 = qx * qx + qy * qy;
            float i2 = (dx - px) * (dx - px) + (dy - py) * (dy - py);
            int r = 150 + (int)(70.0f * (1.0f - i2)), g = 196 + (int)(40.0f * (1.0f - i2)), b = 48 + (int)(40.0f * (1.0f - i2));
            if (p2 < 1.0f) { r = 6; g = 8; b = 8; }
            else if (i2 > 0.72f) { r = r * 3 / 5; g = g * 3 / 5; b = b / 2; }                                         /* darker ring at the edge of the iris */
            if (dy < -0.30f) { r = r * 5 / 9; g = g * 5 / 9; b = b * 5 / 9; }                                         /* under the upper lid */
            float hx = dx - px + 0.30f, hy = dy - py + 0.34f;
            if (hx * hx + hy * hy < 0.05f && open > 0.6f) { r = 255; g = 255; b = 244; }                              /* the gleam */
            uint8_t *q = k->rgb + (y * W + x) * 3;
            q[0] = sat8(r); q[1] = sat8(g); q[2] = sat8(b);
        }
}

#endif
