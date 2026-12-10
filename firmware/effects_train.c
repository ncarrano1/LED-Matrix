/* The toy train: a ride round the Christmas tree, seen from the front of a toy locomotive a few centimetres
 * off the living-room floor. One lap: out of a cardboard-box tunnel, between presents that tower like
 * buildings, under the boughs of the tree, past the fire, round a cat who cannot leave it alone, and back
 * into the tunnel.
 *
 * Lengths are in units of 10 cm. The room is 52 by 40 with the tree a little off centre.
 *
 * Each frame is built in layers, and a byte per pixel remembers how far away the thing drawn there is so
 * that nearer things cover farther ones:
 *   1. every pixel below the horizon is a point on the floor: rug, boards or hearth, lit by fire and tree
 *   2. every pixel above it is the tree (its skirt of boughs from outside, their underside from below),
 *      the roof of the tunnel, a wall of the room, or the ceiling
 *   3. the track, as rails and sleepers laid along the route
 *   4. upright things: presents and furniture (boxes, turned any way), the trunk, baubles
 *   5. the cat, her paw and her tail
 *   6. the front of the locomotive and its smoke
 * Like the other animations this has no hardware access and also builds on a computer. */
#include "effects.h"
#include "effects_draw.h"

#define SCALE 40.0f             /* pixels per unit at distance 1 */
#define TVIEW (32.0f / SCALE)   /* half the width of the view at distance 1 */
#define EYE 0.45f               /* height of the eye above the floor: 4.5 cm */
#define RX0 -26.0f              /* the room */
#define RX1 26.0f
#define RZ0 -20.0f
#define RZ1 20.0f
#define CEILING 25.0f
#define TREE_X 6.0f
#define TREE_Z 2.0f
#define TREE_R 8.5f             /* how far the lowest boughs reach */
#define BOUGH 3.6f              /* and how high above the floor they hang */
#define TUN_X0 6.5f             /* the inside of the tunnel */
#define TUN_X1 13.5f
#define TUN_Z0 -16.0f
#define TUN_Z1 -14.0f
#define TUN_H 1.9f
#define FIRE_X -12.0f           /* middle of the fireplace, on the north wall */
#define SPEED 0.093f            /* units per frame of FX_FRAME_MS: 28 cm a second */
#define NPUFF 8
#define TRACK_STEPS 26          /* sleepers between one point of the route and the next */
#define NTRACK (15 * TRACK_STEPS)

static inline int zq_of(float z) { z *= 4.0f; return z > 254.0f ? 254 : (int)z; }

/* ---------------------------------------------------------------- what is in the room */
enum { P_DOTS, P_STRIPES, P_SNOW, P_CANDY, P_GOLD, P_STARS, P_CARD, P_SOFA, P_PLAID };
typedef struct { float x, z, hw, hd, y0, y1, turn; uint8_t style; } boxdef;
static const boxdef boxes[] = {
    /* the tunnel: two sides and a lintel, cut from a cardboard box */
    { 10.0f, -16.35f, 3.5f, 0.35f, 0.0f, 2.7f, 0.0f, P_CARD },
    { 10.0f, -13.65f, 3.5f, 0.35f, 0.0f, 2.7f, 0.0f, P_CARD },
    { 10.0f, -15.0f,  3.5f, 1.0f,  TUN_H, 2.7f, 0.0f, P_CARD },
    /* presents along the east wall, right of the track ... */
    { 24.4f, -6.5f, 1.3f, 1.6f, 0.0f, 4.2f,  0.10f, P_DOTS },
    { 24.6f, -2.4f, 1.2f, 1.4f, 0.0f, 2.6f, -0.15f, P_SNOW },
    { 24.3f,  1.8f, 1.5f, 1.7f, 0.0f, 5.4f,  0.05f, P_STRIPES },
    { 24.3f,  1.8f, 0.9f, 0.9f, 5.4f, 7.0f,  0.50f, P_STARS },
    { 24.7f,  5.6f, 1.1f, 1.2f, 0.0f, 3.2f,  0.30f, P_CANDY },
    /* ... and left of it, at the edge of the tree */
    { 18.6f, -7.4f, 1.2f, 1.5f, 0.0f, 3.6f, -0.10f, P_GOLD },
    { 18.3f, -3.2f, 1.4f, 1.3f, 0.0f, 4.8f,  0.20f, P_STARS },
    { 18.5f,  0.9f, 1.0f, 1.6f, 0.0f, 2.4f, -0.25f, P_DOTS },
    { 16.9f,  3.6f, 1.3f, 1.3f, 0.0f, 3.9f,  0.15f, P_SNOW },
    /* under the tree, round the trunk */
    {  8.5f,  3.5f, 1.2f, 1.0f, 0.0f, 2.4f,  0.40f, P_STRIPES },
    {  3.2f,  1.0f, 1.1f, 1.3f, 0.0f, 3.0f, -0.30f, P_DOTS },
    {  6.5f, -2.0f, 1.5f, 1.1f, 0.0f, 2.2f,  0.10f, P_CANDY },
    { 10.5f, -0.5f, 1.0f, 1.0f, 0.0f, 3.1f,  0.70f, P_STARS },
    {  1.5f,  3.0f, 0.9f, 1.0f, 0.0f, 1.8f,  0.20f, P_SNOW },
    {  7.0f, 12.6f, 1.2f, 1.0f, 0.0f, 2.9f, -0.20f, P_GOLD },
    { 12.5f,  6.5f, 1.0f, 1.1f, 0.0f, 2.6f,  0.30f, P_DOTS },
    /* about the room */
    { -3.0f, -17.6f, 1.0f, 1.0f, 0.0f, 2.0f,  0.40f, P_CANDY },
    { 15.5f, -18.0f, 1.3f, 1.1f, 0.0f, 3.3f, -0.20f, P_SNOW },
    { -22.8f, -5.0f, 3.0f, 7.5f, 0.0f, 7.0f,  0.0f, P_SOFA },
    { -21.5f, 13.5f, 2.6f, 2.8f, 0.0f, 7.5f,  0.0f, P_PLAID },
};
#define NBOX ((int)(sizeof boxes / sizeof boxes[0]))

typedef struct { float x, y, z, r; uint8_t colour; } balldef;
static const balldef balls[] = {
    /* hanging from the boughs, several right over the track */
    {  9.5f, 2.5f, 9.8f, 0.50f, 0 }, { 4.0f, 2.2f, 7.4f, 0.45f, 1 }, { 1.0f, 2.6f, 5.6f, 0.50f, 2 }, { 6.8f, 2.9f, 6.0f, 0.40f, 3 },
    { 11.5f, 2.7f, 7.5f, 0.45f, 4 }, { -0.8f, 2.4f, 7.9f, 0.40f, 0 }, { 3.0f, 3.0f, 4.0f, 0.40f, 5 }, { 13.2f, 2.3f, 3.0f, 0.45f, 1 },
    /* and two that have fallen off */
    { 15.5f, 0.40f, -9.5f, 0.40f, 1 }, { -2.0f, 0.38f, -9.4f, 0.38f, 0 },
};
#define NBALL ((int)(sizeof balls / sizeof balls[0]))
static const uint8_t ball_rgb[6][3] = { {214, 26, 34}, {226, 178, 50}, {40, 84, 214}, {204, 208, 220}, {30, 150, 70}, {150, 50, 180} };
static const uint8_t bulb_rgb[5][3] = { {255, 60, 40}, {255, 200, 60}, {70, 130, 255}, {60, 230, 90}, {255, 90, 210} };

/* the route: a closed curve through these points, east along the south wall first */
static const float route[][2] = {
    {10.0f, -15.1f}, {17.0f, -14.3f}, {21.0f, -9.0f}, {21.5f, -1.0f}, {19.0f, 7.0f}, {13.0f, 10.5f}, {6.0f, 8.5f}, {0.0f, 6.0f},
    {-7.0f, 8.0f}, {-13.0f, 12.0f}, {-17.0f, 7.0f}, {-16.0f, -1.0f}, {-11.0f, -8.0f}, {-4.0f, -13.5f}, {3.0f, -15.3f},
};
#define NROUTE ((int)(sizeof route / sizeof route[0]))
typedef char route_count[NROUTE == 15 ? 1 : -1];      /* NTRACK below assumes this */
#define CAT_X -8.3f             /* where the cat sits, inside the bend */
#define CAT_Z -5.9f
#define PAW_U 11.86f            /* the spot on the track she pats */
#define TAIL_U 12.42f           /* and where her tail lies across it */

typedef struct {
    uint8_t zbuf[W * H];
    float bc[NBOX], bs[NBOX];
    float puff[NPUFF][4];       /* x, y, size, life */
    float track[NTRACK + 1][2]; /* the route as a string of points, worked out once: the sleepers lie at these */
    float u, yaw, roll, hor, shake;
    uint32_t t;
    float eye_x, eye_z;
    int8_t paw_side;            /* which foreleg the cat is reaching with: -1 or 1 as we see her */
} tstate;
typedef char tstate_fits[sizeof(tstate) <= FX_STATE_BYTES ? 1 : -1];
#define TS ((tstate *)fx_state())

static float frnd(void) { return (float)(fx_rnd() & 0xFFFFu) / 65536.0f; }

static void route_at(float u, float *out)
{
    while (u < 0) u += (float)NROUTE;
    int i = (int)u;
    float f = u - (float)i, f2 = f * f, f3 = f2 * f;
    const float *p0 = route[(i + NROUTE - 1) % NROUTE], *p1 = route[i % NROUTE], *p2 = route[(i + 1) % NROUTE], *p3 = route[(i + 2) % NROUTE];
    for (int k = 0; k < 2; k++)
        out[k] = 0.5f * (2.0f * p1[k] + (p2[k] - p0[k]) * f + (2.0f * p0[k] - 5.0f * p1[k] + 4.0f * p2[k] - p3[k]) * f2
                         + (3.0f * p1[k] - p0[k] - 3.0f * p2[k] + p3[k]) * f3);
}

/* how far round the route `to` is from `from`, going forward, in the route's own measure */
static float ahead(float from, float to) { float d = to - from; while (d < 0) d += (float)NROUTE; return d; }

/* ---------------------------------------------------------------- light */
/* How brightly a point on the floor is lit, as red, green and blue in 256ths: a dim cool room, the fire
 * (flickering), the lights of the tree, and deep shadow inside the tunnel. */
static void light_at(float wx, float wz, float flick, int *l)
{
    float dx = wx - FIRE_X, dz = wz - 19.0f, f = flick * 21000.0f / (70.0f + dx * dx + dz * dz);
    float tx = wx - TREE_X, tz = wz - TREE_Z, t2 = tx * tx + tz * tz, g = t2 < 170.0f ? (170.0f - t2) * 0.55f : 0.0f;
    float amb = 1.0f;
    if (wx > TUN_X0 && wx < TUN_X1 && wz > TUN_Z0 && wz < TUN_Z1) { amb = 0.22f; f *= 0.1f; g = 0; }
    l[0] = (int)(96.0f * amb + f + g);
    l[1] = (int)(92.0f * amb + f * 0.55f + g * 0.9f);
    l[2] = (int)(112.0f * amb + f * 0.2f + g * 0.6f);
}

/* ---------------------------------------------------------------- surfaces */
static void floor_colour(float wx, float wz, int *c)
{
    if (wx > -12.0f && wx < 23.0f && wz > -17.6f && wz < 14.5f) {            /* the rug */
        float ex = wx + 12.0f < 23.0f - wx ? wx + 12.0f : 23.0f - wx, ez = wz + 17.6f < 14.5f - wz ? wz + 17.6f : 14.5f - wz, e = ex < ez ? ex : ez;
        if (e < 0.5f) { int k = (int)((ex < ez ? wz : wx) * 3.0f + 300.0f) & 1; c[0] = k ? 206 : 168; c[1] = k ? 196 : 158; c[2] = k ? 170 : 132; }     /* fringe */
        else if (e < 1.7f) { c[0] = 26; c[1] = 36; c[2] = 88; }
        else if (e < 2.0f) { c[0] = 196; c[1] = 154; c[2] = 60; }
        else {
            int a = (int)((wx + wz) * 0.9f + 200.0f), b = (int)((wx - wz) * 0.9f + 200.0f);
            c[0] = 124; c[1] = 20; c[2] = 30;
            if (((a ^ b) & 3) == 0) { c[0] = 86; c[1] = 12; c[2] = 24; }          /* a lattice of darker diamonds */
            else if (((a + b) & 7) == 0) { c[0] = 176; c[1] = 130; c[2] = 56; }
        }
        return;
    }
    if (wz > 16.5f && wx > -18.5f && wx < -5.5f) {                             /* the hearthstone */
        float fx = (wx + 100.0f) * 0.62f, fz = (wz + 100.0f) * 0.62f;
        int grout = fx - (float)(int)fx < 0.06f || fz - (float)(int)fz < 0.06f, n = (int)(hash2((int)fx, (int)fz) & 15u);
        c[0] = grout ? 70 : 140 + n; c[1] = grout ? 68 : 136 + n; c[2] = grout ? 66 : 132 + n;
        return;
    }
    float pz = (wz + 100.0f) * (1.0f / 1.3f);                                  /* floorboards, running east-west */
    int plank = (int)pz, tone = 104 + (int)(hash2(plank, 7) & 31u);
    float end = (wx + 100.0f + (float)(hash2(plank, 3) & 7u)) * (1.0f / 9.0f);
    if (pz - (float)plank < 0.07f || end - (float)(int)end < 0.012f) tone = 46;
    c[0] = tone; c[1] = tone * 17 / 25; c[2] = tone * 21 / 50;
}

/* A point on a wall of the room: which wall (0 north, 1 east, 2 south, 3 west), where along it, how high.
 * Returns 1 if the point shines by itself (the fire, the night outside) and so takes no light from the room. */
static int wall_colour(int which, float u, float h, uint32_t t, float flick, float flame, int *c)
{
    int stripe = (int)((u + 200.0f) * 0.5f) & 1;
    c[0] = stripe ? 88 : 78; c[1] = stripe ? 112 : 100; c[2] = stripe ? 94 : 84;       /* sage wallpaper */
    if (h < 1.1f) { c[0] = 198; c[1] = 192; c[2] = 174; return 0; }                    /* skirting board */
    if (h > 19.6f) { c[0] = 150; c[1] = 152; c[2] = 138; if (h < 20.3f) { c[0] = 204; c[1] = 198; c[2] = 180; } return 0; }
    if (which == 0) {                           /* the fireplace */
        float du = u - FIRE_X, au = du < 0 ? -du : du;
        if (au < 4.2f && h < 7.2f) {
            float fh = flame;
            if (h < fh) { float k = h / fh; c[0] = 255; c[1] = 236 - (int)(170.0f * k); c[2] = 130 - (int)(126.0f * k * (2.0f - k)); return 1; }
            if (h < 0.9f) { c[0] = 120; c[1] = 44; c[2] = 14; return 1; }               /* embers */
            c[0] = 34 + (int)(30.0f * flick); c[1] = 14; c[2] = 8; return 1;            /* the sooty back of the hearth, glowing */
        }
        if (au < 6.2f && h < 9.4f) {            /* brick surround */
            int row = (int)(h * 1.6f);
            float bu = (u + 200.0f) * 0.8f + (row & 1) * 0.5f;
            int n = (int)(hash2((int)bu, row) & 31u);
            if (h * 1.6f - (float)row < 0.12f || bu - (float)(int)bu < 0.07f) { c[0] = 92; c[1] = 84; c[2] = 78; }
            else { c[0] = 138 + n; c[1] = 54 + n / 2; c[2] = 40; }
            for (int k = -1; k <= 1; k += 2) {  /* a stocking each side */
                float sd = du - 5.2f * (float)k;
                if (sd > -0.6f && sd < 0.6f && h > 6.4f) { c[0] = 204; c[1] = 26; c[2] = 32; if (h > 8.7f) { c[0] = 240; c[1] = 240; c[2] = 244; } }
                if (sd > -0.6f && sd < 1.3f && h > 6.4f && h < 7.3f) { c[0] = 204; c[1] = 26; c[2] = 32; }
            }
            return 0;
        }
        if (au < 7.2f && h >= 9.4f && h < 10.4f) { c[0] = 74; c[1] = 44; c[2] = 24; return 0; }       /* mantel */
        if (au < 7.0f && h >= 10.4f && h < 11.4f) {                                                    /* garland, with lights */
            c[0] = 14; c[1] = 84; c[2] = 34;
            int cell = (int)((u + 200.0f) * 0.9f);
            float fu = (u + 200.0f) * 0.9f - (float)cell;
            if (fu > 0.35f && fu < 0.65f && h > 10.6f && h < 11.1f) {
                const uint8_t *b = bulb_rgb[cell % 5];
                int k = 150 + (int)(100.0f * fsin((float)t * 0.2f + (float)cell));
                c[0] = b[0] * k >> 8; c[1] = b[1] * k >> 8; c[2] = b[2] * k >> 8;
                return 1;
            }
        }
        return 0;
    }
    if (which == 1) {                           /* a window on the night, with curtains */
        float au = u < 0 ? -u : u;
        if (au < 6.0f && h > 9.0f && h < 19.0f) {
            if (au > 5.6f || h < 9.4f || h > 18.6f || au < 0.2f || (h > 13.8f && h < 14.2f)) { c[0] = 216; c[1] = 214; c[2] = 206; return 0; }
            c[0] = 8; c[1] = 14; c[2] = 40 + (int)(h - 9.0f) * 2;
            if (hash2((int)((u + 50.0f) * 3.0f), (int)(h * 3.0f + (float)(t / 3u))) % 19u == 0) { c[0] = 220; c[1] = 226; c[2] = 240; }      /* snow falling outside */
            return 1;
        }
        if (au < 8.2f && h > 7.0f && h < 20.0f) { int fold = (int)((u + 50.0f) * 2.5f) & 1; c[0] = fold ? 134 : 104; c[1] = fold ? 22 : 16; c[2] = fold ? 30 : 24; }
        return 0;
    }
    if (which == 2) {                           /* the door */
        if (u > -5.0f && u < 1.0f && h < 20.0f) {
            int panel = (u > -4.2f && u < -2.3f) || (u > -1.7f && u < 0.2f);
            c[0] = 96; c[1] = 60; c[2] = 34;
            if (panel && ((h > 2.0f && h < 9.0f) || (h > 10.5f && h < 18.0f))) { c[0] = 80; c[1] = 50; c[2] = 28; }
            if (u > 0.2f && u < 0.7f && h > 9.3f && h < 9.9f) { c[0] = 220; c[1] = 180; c[2] = 70; }
        }
        return 0;
    }
    if (u > 2.0f && u < 10.0f && h > 11.0f && h < 17.0f) {                        /* a picture: a snowy hill at dusk */
        if (u < 2.5f || u > 9.5f || h < 11.5f || h > 16.5f) { c[0] = 190; c[1] = 150; c[2] = 60; }
        else if (h < 12.6f + 0.6f * fsin(u * 1.3f)) { c[0] = 220; c[1] = 226; c[2] = 236; }
        else { c[0] = 40; c[1] = 60; c[2] = 120 + (int)((17.0f - h) * 12.0f); }
    }
    return 0;
}

/* the underside of the boughs: needles radiating from the trunk, and fairy lights strung among them */
static int bough_colour(float wx, float wz, uint32_t t, int *c)
{
    float dx = wx - TREE_X, dz = wz - TREE_Z, r = fsqrt(dx * dx + dz * dz);
    float a = (fatan2(dz, dx) + 3.14159265f) * (14.0f / 6.2831853f);          /* 14 main branches round the trunk */
    int si = (int)a;
    float fa = a - (float)si - 0.5f, branch = fa < 0 ? -fa : fa;
    int n = (int)(hash2((int)(wx * 3.0f + 300.0f), (int)(wz * 3.0f + 300.0f)) & 15u);
    c[0] = 8 + n / 3; c[1] = 54 + n * 2 - (int)(branch * 44.0f); c[2] = 22 + n / 2;
    if (branch < 0.07f) { c[0] = 50; c[1] = 34; c[2] = 20; }                   /* the branch itself */
    int ring = (int)(r * (1.0f / 2.1f));
    uint32_t h = hash2(si, ring + 31);
    float rc = ((float)ring + 0.3f + (float)(h & 7u) * 0.05f) * 2.1f, ac = 0.2f * ((float)((h >> 3) & 7u) * 0.125f - 0.5f);
    float arc = (fa - ac) * r * (6.2831853f / 14.0f), dr = r - rc, d2 = arc * arc + dr * dr;
    if (d2 < 0.7f) {                            /* a bulb and its glow */
        const uint8_t *b = bulb_rgb[(h >> 6) % 5u];
        int k = 150 + (int)(105.0f * fsin((float)t * (0.08f + (float)((h >> 9) & 3u) * 0.03f) + (float)(h & 63u)));
        if (d2 < 0.09f) { c[0] = b[0] * k >> 8; c[1] = b[1] * k >> 8; c[2] = b[2] * k >> 8; return 1; }
        int g = (int)((0.7f - d2) * 0.9f * (float)k);
        c[0] += b[0] * g >> 8; c[1] += b[1] * g >> 8; c[2] += b[2] * g >> 8;
        return 1;
    }
    return 0;
}

/* the outside of the tree, seen from across the room: tiers of drooping boughs, lights and baubles */
static int skirt_colour(float a14, float h, uint32_t t, int *c)
{
    float tier = h * (1.0f / 2.6f);
    int ti = (int)tier;
    float ft = tier - (float)ti;
    int n = (int)(hash2((int)(a14 * 6.0f), (int)(h * 4.0f)) & 15u);
    c[0] = 8 + n / 3; c[1] = 40 + n * 2 + (int)(ft * 54.0f); c[2] = 20 + n / 2;     /* each tier darker underneath */
    int cell = (int)(a14 * 2.0f);
    uint32_t hh = hash2(cell, ti + 77);
    float fu = a14 * 2.0f - (float)cell - 0.25f - (float)(hh & 7u) * 0.06f, fv = ft - 0.3f - (float)((hh >> 3) & 7u) * 0.05f;
    float d2 = fu * fu * 2.4f + fv * fv * 6.0f;
    if ((hh >> 12) % 5u == 0) {                 /* a bauble */
        if (d2 < 0.5f) { const uint8_t *b = ball_rgb[(hh >> 6) % 6u]; int k = 255 - (int)(d2 * 300.0f); c[0] = b[0] * k >> 8; c[1] = b[1] * k >> 8; c[2] = b[2] * k >> 8; if (d2 < 0.05f) { c[0] = 255; c[1] = 250; c[2] = 240; } }
        return 0;
    }
    if (d2 < 0.5f) {
        const uint8_t *b = bulb_rgb[(hh >> 6) % 5u];
        int k = 140 + (int)(115.0f * fsin((float)t * (0.08f + (float)((hh >> 9) & 3u) * 0.03f) + (float)(hh & 63u)));
        if (d2 < 0.07f) { c[0] = b[0] * k >> 8; c[1] = b[1] * k >> 8; c[2] = b[2] * k >> 8; return 1; }
        int g = (int)((0.5f - d2) * 1.2f * (float)k);
        c[0] += b[0] * g >> 8; c[1] += b[1] * g >> 8; c[2] += b[2] * g >> 8;
        return 1;
    }
    return 0;
}

/* wrapping paper: u across the face from its middle, v up from the floor */
static void paper(int style, float u, float v, float half, float height, int *c)
{
    float a, b, fu, fv;
    int ribbon[3] = { 232, 190, 66 };
    switch (style) {
    case P_DOTS:
        c[0] = 186; c[1] = 22; c[2] = 30;
        a = u * 1.7f + 50.0f; b = v * 1.7f; fu = a - (float)(int)a - 0.5f; fv = b - (float)(int)b - 0.5f;
        if (fu * fu + fv * fv < 0.06f) { c[0] = 240; c[1] = 236; c[2] = 228; }
        break;
    case P_STRIPES:
        c[0] = 18; c[1] = 112; c[2] = 48; ribbon[0] = 214; ribbon[1] = 30; ribbon[2] = 36;
        a = (u + v) * 1.3f + 50.0f;
        if (a - (float)(int)a < 0.28f) { c[0] = 222; c[1] = 182; c[2] = 62; }
        break;
    case P_SNOW:
        c[0] = 28; c[1] = 58; c[2] = 168; ribbon[0] = 214; ribbon[1] = 218; ribbon[2] = 230;
        a = u * 2.3f + 50.3f; b = v * 2.3f + (float)((int)a & 1) * 0.5f; fu = a - (float)(int)a - 0.5f; fv = b - (float)(int)b - 0.5f;
        if (fu * fu + fv * fv < 0.035f) { c[0] = 232; c[1] = 238; c[2] = 250; }
        break;
    case P_CANDY:
        c[0] = 232; c[1] = 228; c[2] = 220; ribbon[0] = 24; ribbon[1] = 130; ribbon[2] = 60;
        a = (u - v) * 1.1f + 50.0f;
        if (a - (float)(int)a < 0.4f) { c[0] = 206; c[1] = 26; c[2] = 34; }
        break;
    case P_GOLD:
        c[0] = 206; c[1] = 166; c[2] = 58; ribbon[0] = 190; ribbon[1] = 24; ribbon[2] = 32;
        if (((int)(u * 1.5f + 50.0f) + (int)(v * 1.5f)) & 1) { c[0] = 184; c[1] = 144; c[2] = 44; }
        break;
    case P_STARS:
        c[0] = 104; c[1] = 38; c[2] = 136; ribbon[0] = 214; ribbon[1] = 218; ribbon[2] = 230;
        a = u * 1.4f + 50.2f; b = v * 1.4f + (float)((int)a & 1) * 0.5f; fu = a - (float)(int)a - 0.5f; fv = b - (float)(int)b - 0.5f;
        if ((fu < 0 ? -fu : fu) + (fv < 0 ? -fv : fv) < 0.2f) { c[0] = 226; c[1] = 226; c[2] = 236; }
        break;
    case P_CARD:                                /* corrugated cardboard, with a strip of tape */
        c[0] = 172; c[1] = 130; c[2] = 80;
        b = v * 5.0f;
        if (b - (float)(int)b < 0.18f) { c[0] = 150; c[1] = 112; c[2] = 68; }
        if (v > 1.05f && v < 1.4f) { c[0] = 206; c[1] = 190; c[2] = 152; }
        goto edges;
    case P_SOFA:
        c[0] = 24; c[1] = 72; c[2] = 82;
        a = (u + 50.0f) * 0.25f;
        if (a - (float)(int)a < 0.04f || (v > 4.3f && v < 4.6f)) { c[0] = 14; c[1] = 50; c[2] = 58; }
        goto edges;
    default:                                    /* tartan */
        c[0] = 132; c[1] = 22; c[2] = 28;
        if ((int)(u * 1.2f + 50.0f) % 3 == 0) { c[0] = 22; c[1] = 84; c[2] = 42; }
        if ((int)(v * 1.2f) % 3 == 0) { c[0] = c[0] * 5 / 8; c[1] = c[1] * 5 / 8; c[2] = c[2] * 5 / 8; }
        goto edges;
    }
    if ((u < 0 ? -u : u) < 0.2f || ((style & 1) && v > height * 0.5f - 0.2f && v < height * 0.5f + 0.2f)) { c[0] = ribbon[0]; c[1] = ribbon[1]; c[2] = ribbon[2]; }
edges:
    if ((u < 0 ? -u : u) > half - 0.08f) { c[0] = c[0] * 3 / 4; c[1] = c[1] * 3 / 4; c[2] = c[2] * 3 / 4; }       /* the corner of the box */
    if (v < 0.12f) { c[0] /= 3; c[1] /= 3; c[2] /= 3; }                                                           /* shadow where it meets the floor */
}

/* ---------------------------------------------------------------- shapes drawn with their distance */
static void ell(uint8_t *rgb, const uint8_t *zb, float cx, float cy, float rx, float ry, int r, int g, int b, int zq)
{
    if (rx < 0.45f) rx = 0.45f;
    if (ry < 0.45f) ry = 0.45f;
    int xa = (int)(cx - rx - 1.0f), xb = (int)(cx + rx + 1.0f), ya = (int)(cy - ry - 1.0f), yb = (int)(cy + ry + 1.0f);
    if (xa < 0) xa = 0;
    if (ya < 0) ya = 0;
    if (xb >= W) xb = W - 1;
    if (yb >= H) yb = H - 1;
    float ix = 1.0f / (rx * rx), iy = 1.0f / (ry * ry), soft = ((rx < ry ? rx : ry) * 0.6f + 0.5f) * 256.0f;
    for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d2 = dx * dx * ix + dy * dy * iy;
            if (d2 >= 1.0f || (zb && zb[y * W + x] < zq)) continue;
            int a = (int)((1.0f - d2) * soft);
            if (a >= 256) { uint8_t *px = rgb + (y * W + x) * 3; px[0] = sat8(r); px[1] = sat8(g); px[2] = sat8(b); }      /* the solid middle */
            else blend(rgb, x, y, r, g, b, a);
        }
}

static void tri(uint8_t *rgb, const uint8_t *zb, float x0, float y0, float x1, float y1, float x2, float y2, int r, int g, int b, int zq)
{
    float xl = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2), xh = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    float yl = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2), yh = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    if (area > -0.01f && area < 0.01f) return;
    for (int y = yl < 0 ? 0 : (int)yl; y <= (int)yh && y < H; y++)
        for (int x = xl < 0 ? 0 : (int)xl; x <= (int)xh && x < W; x++) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float e0 = ((x1 - x0) * (py - y0) - (px - x0) * (y1 - y0)) / area, e1 = ((x2 - x1) * (py - y1) - (px - x1) * (y2 - y1)) / area, e2 = 1.0f - e0 - e1;
            if (e0 < 0 || e1 < 0 || e2 < 0 || (zb && zb[y * W + x] < zq)) continue;
            put(rgb, x, y, r, g, b);
        }
}

/* the view of the moment, shared by everything that places things in the room */
typedef struct { float cx, cz, fx, fz, rx, rz, hor, roll; } eye;

static int wproj(const eye *e, float wx, float wy, float wz, float *px, float *py, float *s, float *zc)
{
    float dx = wx - e->cx, dz = wz - e->cz;
    *zc = dx * e->fx + dz * e->fz;
    if (*zc < 0.3f) return 0;
    *s = SCALE / *zc;
    *px = 32.0f + (dx * e->rx + dz * e->rz) * *s;
    *py = e->hor + e->roll * (*px - 32.0f) + (EYE - wy) * *s;
    return 1;
}

/* a rope-like thing in the room: the cat's leg and tail, the thread a bauble hangs by */
static void wlimb(uint8_t *rgb, const eye *e, float xa, float ya, float za, float xb, float yb, float zb_, float width, int r, int g, int b)
{
    float ax, ay, as, az, bx, by, bs, bz;
    if (!wproj(e, xa, ya, za, &ax, &ay, &as, &az) || !wproj(e, xb, yb, zb_, &bx, &by, &bs, &bz)) return;
    float w0 = width * as, w1 = width * bs;
    if (w0 < 1.4f && w1 < 1.4f) { thin_line(rgb, ax, ay, bx, by, r, g, b, w0 < 0.6f ? 140 : 256); return; }
    if (w0 < 4.0f && w1 < 4.0f) { thick_line(rgb, ax, ay, bx, by, w0, w1, r, g, b, 90); return; }
    /* close up it is wide: a flat strip from one end to the other, rounded off at each */
    float dx = bx - ax, dy = by - ay, len = fsqrt(dx * dx + dy * dy);
    if (len < 0.5f) { ell(rgb, 0, ax, ay, w0 * 0.5f, w0 * 0.5f, r, g, b, 0); return; }
    float nx = -dy / len * 0.5f, ny = dx / len * 0.5f;
    tri(rgb, 0, ax + nx * w0, ay + ny * w0, bx + nx * w1, by + ny * w1, bx - nx * w1, by - ny * w1, r, g, b, 0);
    tri(rgb, 0, ax + nx * w0, ay + ny * w0, bx - nx * w1, by - ny * w1, ax - nx * w0, ay - ny * w0, r, g, b, 0);
    ell(rgb, 0, ax, ay, w0 * 0.5f, w0 * 0.5f, r, g, b, 0);
    ell(rgb, 0, bx, by, w1 * 0.5f, w1 * 0.5f, r, g, b, 0);
}

/* ---------------------------------------------------------------- the cat */
/* The cat: a long-haired black cat with a white bib, muzzle, blaze and feet, sitting and watching the train.
 *
 * She is built from rounded masses of fur, each shaded as a ball would be: lit from the upper left by the
 * fire, edged on the right by the lights of the tree, and streaked with darker and paler strands. They are
 * drawn nearest first, each marking the pixels it fills so that the masses behind do not paint over it. */
typedef struct {
    uint8_t *rgb, *zb;
    float bx, by, s;            /* where she sits on the picture, and the size of a unit there */
    int zq, warm;               /* her distance, and how bright the fire is at this moment */
} catctx;

static void fur(const catctx *k, float u, float v, float ru, float rv, int layer, int white, float softness)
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
static void cat_eye(const catctx *k, float u, float v, int side, float lookx, float looky, float open, float wide)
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

/* `lookx`, `looky`: where she is looking (-1..1), which turns her whole head a little as well as her eyes.
 * `open`: her eyelids. `wide`: how far her pupils have opened. `twitch`: one ear flicking. `wiggle`: the
 * shuffle of her haunches before she pats. `reaching`: -1 or 1 if that foreleg (left or right as we see
 * her) is off the ground and reaching out, when it is drawn by the caller and not here; else 0. */
static void cat(uint8_t *rgb, uint8_t *zb, float bx, float by, float s, int zq, float lookx, float looky, float open, float wide, float twitch, float wiggle, int warm, int reaching)
{
    catctx k = { rgb, zb, bx, by, s, zq > 7 ? zq - 6 : 1, warm };
    float hx = lookx * 0.16f, hy = -0.10f * wide + looky * 0.05f;        /* her head, turned toward what she watches and lowered as she fixes on it */
    float fx = hx + lookx * 0.15f, fy = hy + looky * 0.07f;             /* her face, a little further round than the head */
    float sway = wiggle * 0.09f;
#define CX(u) (bx + (u) * s)
#define CY(v) (by - (v) * s)

    /* nearest first: feet and the white socks of the forelegs */
    for (int e = -1; e <= 1; e += 2) {
        if (e != reaching) {
            fur(&k, 0.50f * (float)e, 0.21f, 0.42f, 0.24f, 0, 1, 0.5f);
            fur(&k, 0.48f * (float)e, 0.60f, 0.28f, 0.40f, 0, 1, 0.5f);
        }
        fur(&k, 1.26f * (float)e - sway, 0.19f, 0.44f, 0.21f, 0, 1, 0.5f);          /* hind feet, peeping out at each side */
    }
    /* the white of her face: two small whisker pads, the chin, and the blaze running up between the eyes */
    fur(&k, fx - 0.21f, 3.50f + fy, 0.27f, 0.23f, 1, 1, 0.5f);
    fur(&k, fx + 0.21f, 3.50f + fy, 0.27f, 0.23f, 1, 1, 0.5f);
    fur(&k, fx, 3.30f + fy, 0.22f, 0.16f, 1, 1, 0.5f);
    fur(&k, fx, 4.00f + fy, 0.11f, 0.52f, 1, 1, 0.6f);
    for (int e = -1; e <= 1; e += 2)                                                                    /* forelegs: the one on the ground, and the shoulder of one that is not */
        if (e != reaching) fur(&k, 0.48f * (float)e, 1.25f, 0.30f, 0.95f, 1, 0, 0.5f);
        else fur(&k, 0.50f * (float)e, 2.05f, 0.36f, 0.40f, 1, 0, 0.6f);
    /* head: a broad skull, and the long fur of the cheeks standing out at each side */
    fur(&k, hx, 4.06f + hy, 1.22f, 1.02f, 2, 0, 0.6f);
    fur(&k, hx - 0.96f, 3.66f + hy, 0.60f, 0.52f, 2, 0, 0.9f);
    fur(&k, hx + 0.96f, 3.66f + hy, 0.60f, 0.52f, 2, 0, 0.9f);
    /* ears, behind the top of the head: black outside, grey-pink within, the left one flicking now and then */
    for (int e = -1; e <= 1; e += 2) {
        float f = (float)e, tip = (e < 0 ? twitch * 0.24f : 0.0f) + lookx * 0.05f * f, x0 = hx + 1.14f * f, x1 = hx + (0.94f + tip) * f, x2 = hx + 0.22f * f;
        tri(rgb, zb, CX(x0), CY(4.42f + hy), CX(x1), CY(5.74f + hy), CX(x2), CY(4.96f + hy), 20, 19, 24, k.zq + 3);
        tri(rgb, zb, CX(hx + 1.00f * f), CY(4.70f + hy), CX(hx + (0.90f + tip) * f), CY(5.40f + hy), CX(hx + 0.52f * f), CY(4.96f + hy), 122, 86, 92, k.zq + 3);
        if (s > 9.0f) { thin_line(rgb, CX(hx + 0.62f * f), CY(4.96f + hy), CX(hx + 0.82f * f), CY(5.24f + hy), 214, 210, 200, 150); thin_line(rgb, CX(hx + 0.74f * f), CY(4.90f + hy), CX(hx + 0.96f * f), CY(5.08f + hy), 214, 210, 200, 110); }
    }
    /* a white ruff below her chin and the bib down her chest, then the body behind them */
    fur(&k, 0, 2.70f, 0.80f, 0.42f, 3, 1, 0.9f);
    fur(&k, 0, 2.06f, 0.78f, 1.22f + 0.02f * fsin((float)warm * 0.05f), 3, 1, 0.8f);
    fur(&k, sway * 0.3f, 2.84f, 1.10f, 1.00f, 4, 0, 0.7f);            /* shoulders */
    fur(&k, sway * 0.6f, 1.84f, 1.40f, 1.80f, 4, 0, 0.7f);            /* body */
    fur(&k, -1.04f + sway, 0.93f, 0.94f, 0.93f, 5, 0, 0.7f);          /* haunches */
    fur(&k, 1.04f + sway, 0.93f, 0.94f, 0.93f, 5, 0, 0.7f);

    /* her face, on top of the fur */
    for (int e = -1; e <= 1; e += 2) cat_eye(&k, fx + 0.52f * (float)e, 4.14f + fy, e, lookx, looky, open, wide);
    ell(rgb, zb, CX(fx), CY(3.72f + fy), 0.14f * s + 0.2f, 0.09f * s + 0.2f, 228, 140, 150, k.zq);         /* nose */
    if (s > 8.0f) {
        thin_line(rgb, CX(fx), CY(3.63f + fy), CX(fx), CY(3.52f + fy), 90, 70, 74, 220);                    /* the line down from it, and the mouth */
        thin_line(rgb, CX(fx), CY(3.52f + fy), CX(fx - 0.20f), CY(3.43f + fy), 120, 104, 104, 180);
        thin_line(rgb, CX(fx), CY(3.52f + fy), CX(fx + 0.20f), CY(3.43f + fy), 120, 104, 104, 180);
        int count = s > 13.0f ? 4 : 2;
        for (int e = -1; e <= 1; e += 2)                                                                     /* whiskers: long, fine, fanning out and drooping at the ends */
            for (int w = 0; w < count; w++) {
                float f = (float)e, a0 = 0.42f - (0.62f / (float)(count - 1)) * (float)w, x0 = fx + 0.40f * f, y0 = 3.54f + fy - 0.03f * (float)w, len = 1.5f - 0.1f * (float)w;
                float x1 = x0 + len * 0.6f * f, y1 = y0 + a0 * 0.6f, x2 = x0 + len * f, y2 = y0 + a0 - 0.12f;
                thin_line(rgb, CX(x0), CY(y0), CX(x1), CY(y1), 226, 224, 216, s > 13.0f ? 150 : 110); thin_line(rgb, CX(x1), CY(y1), CX(x2), CY(y2), 226, 224, 216, s > 13.0f ? 90 : 60);
            }
        if (s > 13.0f) for (int e = -1; e <= 1; e += 2)                                                      /* and two above each eye */
            for (int w = 0; w < 2; w++) thin_line(rgb, CX(fx + 0.44f * (float)e), CY(4.50f + fy), CX(fx + (0.66f + 0.2f * (float)w) * (float)e), CY(5.04f + fy - 0.12f * (float)w), 216, 214, 206, 80);
    }
#undef CX
#undef CY
}

/* ---------------------------------------------------------------- one frame */
void train_init(void)
{
    tstate *c = TS;
    for (int i = 0; i < NBOX; i++) { c->bc[i] = fcos(boxes[i].turn); c->bs[i] = fsin(boxes[i].turn); }
    for (int i = 0; i < NPUFF; i++) c->puff[i][3] = 0;
    for (int k = 0; k <= NTRACK; k++) route_at((float)k * (1.0f / TRACK_STEPS), c->track[k]);
    float a[2], b[2];
    c->u = (float)NROUTE - 0.42f;               /* start in the dark of the tunnel */
    route_at(c->u, a); route_at(c->u + 0.1f, b);
    c->yaw = fatan2(b[0] - a[0], b[1] - a[1]); c->roll = 0; c->hor = 27.0f; c->shake = 0; c->t = 0; c->paw_side = 1;
}

#ifdef FX_HOST
/* for the preview program: how near the eye is to any box, to check the route never runs into one */
float train_clearance(void)
{
    const tstate *c = TS;
    float best = 1e9f;
    for (int i = 3; i < NBOX; i++) {
        const boxdef *b = &boxes[i];
        float dx = c->eye_x - b->x, dz = c->eye_z - b->z, ox = dx * c->bc[i] + dz * c->bs[i], oz = -dx * c->bs[i] + dz * c->bc[i];
        float ex = (ox < 0 ? -ox : ox) - b->hw, ez = (oz < 0 ? -oz : oz) - b->hd, d = ex > ez ? ex : ez;
        if (b->y0 < 1.0f && d < best) best = d;
    }
    return best;
}
float train_u(void) { return TS->u; }
#endif

void train_frame(uint8_t *rgb)
{
    tstate *c = TS;
    uint32_t t = c->t++;
    float dt = fx_dt > 0.2f && fx_dt < 4.0f ? fx_dt : 1.0f, ft = (float)t;
    float flick = 0.82f + 0.10f * fsin(ft * 0.31f) + 0.08f * fsin(ft * 0.83f + 1.0f);       /* the fire's flicker */

    /* ---- where the train is, at a steady speed round the route */
    float p[2], q[2];
    route_at(c->u, p); route_at(c->u + 0.02f, q);
    float rate = fsqrt((q[0] - p[0]) * (q[0] - p[0]) + (q[1] - p[1]) * (q[1] - p[1])) * 50.0f;
    if (rate < 2.0f) rate = 2.0f;
    c->u += SPEED * dt / rate;
    if (c->u >= (float)NROUTE) c->u -= (float)NROUTE;
    route_at(c->u, p); route_at(c->u + 1.6f / rate, q);
    float want = fatan2(q[0] - p[0], q[1] - p[1]), dyaw = want - c->yaw;
    while (dyaw > 3.14159265f) dyaw -= 6.2831853f;
    while (dyaw < -3.14159265f) dyaw += 6.2831853f;
    c->yaw += dyaw * 0.2f * dt;
    c->roll += (-dyaw * 0.5f - c->roll) * 0.1f * dt;                  /* a toy train rocks a little on the bends */

    /* the cat's doings, timed by how far off the train is: she pats the track ahead, and whisks her tail away */
    float to_paw = ahead(c->u, PAW_U) * rate, to_tail = ahead(c->u, TAIL_U) * rate;
    if (to_paw > 60.0f) to_paw -= (float)NROUTE * rate;               /* just past it: count as behind, not a lap away */
    if (to_tail > 60.0f) to_tail -= (float)NROUTE * rate;
    float paw_up = smooth((6.2f - to_paw) / 1.3f) * (1.0f - smooth((3.9f - to_paw) / 0.5f))        /* lifted ... */
                 + smooth((1.9f - to_paw) / 0.8f) * (1.0f - smooth((-3.0f - to_paw) / 3.0f));      /* ... down, and lifted again as we pass */
    float paw_out = smooth((5.6f - to_paw) / 1.6f) * (1.0f - smooth((-1.0f - to_paw) / 4.0f));     /* reaching over the track */
    if (to_paw < 3.5f && to_paw + SPEED * dt >= 3.5f) c->shake = 2.2f;                             /* the pat lands */
    c->shake *= 0.82f;
    float flicked = smooth((5.0f - to_tail) / 1.7f) * (1.0f - smooth((-6.0f - to_tail) / 4.0f));

    /* look up a little under the tree, and a good deal at the cat */
    float tdx = p[0] - TREE_X, tdz = p[1] - TREE_Z, under = smooth((TREE_R + 1.5f - fsqrt(tdx * tdx + tdz * tdz)) / 3.0f);
    float at_cat = smooth((11.0f - to_paw) / 5.0f) * (1.0f - smooth((0.5f - to_paw) / 3.0f));
    float hor_want = 27.0f + 6.0f * under + 13.0f * at_cat;
    c->hor += (hor_want - c->hor) * 0.08f * dt;

    float clack = fsin(c->u * rate * 22.0f);                          /* over the sleepers */
    eye e;
    float to_cat = fatan2(CAT_X - p[0], CAT_Z - p[1]) - c->yaw;
    while (to_cat > 3.14159265f) to_cat -= 6.2831853f;
    while (to_cat < -3.14159265f) to_cat += 6.2831853f;
    if (to_cat > 0.9f) to_cat = 0.9f;
    if (to_cat < -0.9f) to_cat = -0.9f;
    float view = c->yaw + to_cat * 0.55f * at_cat;                      /* a glance her way as we come up to her */
    e.cx = p[0]; e.cz = p[1]; e.fx = fsin(view); e.fz = fcos(view); e.rx = e.fz; e.rz = -e.fx;
    e.hor = c->hor + clack * 0.35f + c->shake * fsin(ft * 2.4f); e.roll = c->roll;
    c->eye_x = e.cx; c->eye_z = e.cz;
    uint8_t *zb = c->zbuf;

    /* ---- 1 and 2: the floor, and whatever stands above the horizon, column by column */
    float ex = e.fx - e.rx * TVIEW, ez = e.fz - e.rz * TVIEW, kx = e.rx * TVIEW * (2.0f / W), kz = e.rz * TVIEW * (2.0f / W);
    for (int col = 0; col < W; col++) {
        float dirx = ex + kx * ((float)col + 0.5f), dirz = ez + kz * ((float)col + 0.5f);
        float hor = e.hor + e.roll * (float)(col - 32);
        /* where this line of sight meets a wall of the room */
        float tx = dirx > 1e-5f ? (RX1 - e.cx) / dirx : dirx < -1e-5f ? (RX0 - e.cx) / dirx : 1e9f;
        float tz = dirz > 1e-5f ? (RZ1 - e.cz) / dirz : dirz < -1e-5f ? (RZ0 - e.cz) / dirz : 1e9f;
        float zw = tx < tz ? tx : tz;
        int which = tx < tz ? (dirx > 0 ? 1 : 3) : (dirz > 0 ? 0 : 2);
        float wu = tx < tz ? e.cz + dirz * zw : e.cx + dirx * zw;
        int wl[3];
        light_at(e.cx + dirx * (zw - 0.5f), e.cz + dirz * (zw - 0.5f), flick, wl);
        float flame = 0;                        /* how high the fire reaches at this point along the hearth */
        if (which == 0) {
            float du = wu - FIRE_X, au = du < 0 ? -du : du;
            if (au < 4.2f) flame = (2.9f + 1.5f * fsin(du * 1.7f + ft * 0.35f) + 1.0f * fsin(du * 3.1f - ft * 0.52f) + 0.6f * fsin(du * 6.3f + ft * 0.9f)) * (0.8f + 0.25f * flick) * (1.0f - au * au * 0.045f);
        }
        /* and where it passes under the spread of the tree */
        float ox = e.cx - TREE_X, oz = e.cz - TREE_Z, qa = dirx * dirx + dirz * dirz, qb = ox * dirx + oz * dirz, qc = ox * ox + oz * oz - TREE_R * TREE_R;
        float disc = qb * qb - qa * qc, t_in = 1e9f, t_out = -1.0f, skirt_a = 0, ragged = BOUGH;
        if (disc > 0) {
            float sq = fsqrt(disc);
            t_in = (-qb - sq) / qa; t_out = (-qb + sq) / qa;
            if (t_in > 0.1f) {
                skirt_a = (fatan2(oz + dirz * t_in, ox + dirx * t_in) + 3.14159265f) * (14.0f / 6.2831853f);
                ragged = BOUGH + 0.35f * fsin(skirt_a * 4.0f) + 0.2f * fsin(skirt_a * 10.3f + 1.0f);      /* the tips of the boughs hang unevenly */
            }
        }
        uint8_t *px = rgb + col * 3;
        int fl[3] = { 0, 0, 0 }, have_fl = 0;
        for (int y = 0; y < H; y++, px += W * 3) {
            float dy = (float)y + 0.5f - hor;
            int col3[3], l[3], self = 0;
            float z;
            if (dy > 0.25f) {                   /* looking down */
                z = EYE * SCALE / dy;
                if (z < zw) {
                    float wx = e.cx + dirx * z, wz = e.cz + dirz * z;
                    floor_colour(wx, wz, col3);
                    /* the light changes smoothly across the floor: work it out on every other row */
                    if (!have_fl || !(y & 1) || (wx > TUN_X0 - 1.0f && wx < TUN_X1 + 1.0f && wz > TUN_Z0 - 1.0f && wz < TUN_Z1 + 1.0f)) { light_at(wx, wz, flick, fl); have_fl = 1; }
                    l[0] = fl[0]; l[1] = fl[1]; l[2] = fl[2];
                    float lat = (float)(col - 32) * (1.0f / 32.0f);        /* the locomotive's lamp throws a pool of light ahead */
                    if (z < 9.0f && lat > -0.45f && lat < 0.45f) { int k = (int)((9.0f - z) * (0.45f - (lat < 0 ? -lat : lat)) * 40.0f); l[0] += k; l[1] += k * 4 / 5; l[2] += k / 2; }
                } else {
                    z = zw;
                    self = wall_colour(which, wu, EYE - dy * zw * (1.0f / SCALE), t, flick, flame, col3);
                    l[0] = wl[0]; l[1] = wl[1]; l[2] = wl[2];
                }
            } else {                            /* looking up */
                float k = dy < -0.25f ? -dy * (1.0f / SCALE) : 0.25f / SCALE, zc;
                int done = 0;
                z = zw;
                if (t_out > 0.1f) {
                    if (t_in > 0.1f && t_in < zw && EYE + k * t_in >= ragged) {             /* the outside of the tree */
                        z = t_in; done = 1;
                        self = skirt_colour(skirt_a, EYE + k * t_in - BOUGH, t, col3);
                        l[0] = 150; l[1] = 150; l[2] = 150;
                    } else {
                        zc = (BOUGH - EYE) / k;
                        if (zc > (t_in > 0 ? t_in : 0) && zc < t_out && zc < zw) {          /* the underside of its boughs */
                            z = zc; done = 1;
                            self = bough_colour(e.cx + dirx * zc, e.cz + dirz * zc, t, col3);
                            l[0] = 190; l[1] = 190; l[2] = 190;
                        }
                    }
                }
                if (!done) {
                    zc = (TUN_H - EYE) / k;
                    float wx = e.cx + dirx * zc, wz = e.cz + dirz * zc;
                    if (zc < zw && wx > TUN_X0 && wx < TUN_X1 && wz > TUN_Z0 - 0.7f && wz < TUN_Z1 + 0.7f) {     /* the roof of the tunnel */
                        int rib = (int)(wx * 5.0f + 500.0f) & 1;
                        z = zc; done = 1; col3[0] = rib ? 120 : 104; col3[1] = rib ? 90 : 78; col3[2] = rib ? 56 : 48;
                        l[0] = 70; l[1] = 66; l[2] = 60;
                    }
                }
                if (!done) {
                    float h = EYE + k * zw;
                    if (h < CEILING) { self = wall_colour(which, wu, h, t, flick, flame, col3); l[0] = wl[0]; l[1] = wl[1]; l[2] = wl[2]; }
                    else { z = (CEILING - EYE) / k; col3[0] = 60; col3[1] = 58; col3[2] = 56; l[0] = wl[0] / 2; l[1] = wl[1] / 2; l[2] = wl[2] / 2; }
                }
            }
            if (self) { px[0] = sat8(col3[0]); px[1] = sat8(col3[1]); px[2] = sat8(col3[2]); }
            else { px[0] = sat8(col3[0] * l[0] >> 8); px[1] = sat8(col3[1] * l[1] >> 8); px[2] = sat8(col3[2] * l[2] >> 8); }
            zb[y * W + col] = (uint8_t)zq_of(z);
        }
    }

    /* ---- 3: the track, all the way round: a sleeper at every step, and the two rails running over them.
     * Close by they are flat strips with four corners on the floor; far off, single lines. */
    {
        float lx[2] = { 0, 0 }, ly[2] = { 0, 0 }, rx_[2] = { 0, 0 }, ry_[2] = { 0, 0 };     /* the last step's rail edges: left rail, right rail */
        float l2x[2] = { 0, 0 }, l2y[2] = { 0, 0 }, r2x[2] = { 0, 0 }, r2y[2] = { 0, 0 };
        int have = 0;
        for (int k = 0; k < NTRACK; k++) {
            const float *a = c->track[k], *b = c->track[k + 1];
            float ddx = a[0] - e.cx, ddz = a[1] - e.cz, zc = ddx * e.fx + ddz * e.fz, xc = ddx * e.rx + ddz * e.rz;
            if (zc < 0.3f || zc > 38.0f || (xc < 0 ? -xc : xc) > zc + 1.5f) { have = 0; continue; }      /* behind, far off, or out to one side */
            float tx = b[0] - a[0], tz = b[1] - a[1], inv = 1.0f / fsqrt(tx * tx + tz * tz + 1e-6f), nx = tz * inv, nz = -tx * inv;
            int l[3];
            light_at(a[0], a[1], flick, l);
            int sr = sat8(150 * l[0] >> 8), sg = sat8(104 * l[1] >> 8), sb = sat8(62 * l[2] >> 8);       /* pale wooden sleepers, reaching out past both rails */
            int cr = sat8((150 * l[0] >> 8) + 44), cg = sat8((150 * l[1] >> 8) + 44), cb = sat8((160 * l[2] >> 8) + 48);      /* steel, with a glint */
            float s0 = SCALE / zc;
            if (s0 < 9.0f) {                    /* far: a line for the sleeper */
                float ax, ay, as, az, bx, by, bs, bz;
                if (wproj(&e, a[0] - nx * 0.30f, 0.03f, a[1] - nz * 0.30f, &ax, &ay, &as, &az) && wproj(&e, a[0] + nx * 0.30f, 0.03f, a[1] + nz * 0.30f, &bx, &by, &bs, &bz))
                    thin_line(rgb, ax, ay, bx, by, sr, sg, sb, s0 < 4.0f ? 110 : 256);
            } else for (int half = 0; half < (zc < 12.0f ? 2 : 1); half++) {
                float mx = a[0] + tx * 0.5f * (float)half, mz = a[1] + tz * 0.5f * (float)half, hx = tx * inv * 0.055f, hz = tz * inv * 0.055f;
                float q0x, q0y, q1x, q1y, q2x, q2y, q3x, q3y, qs, qz;
                if (!wproj(&e, mx - nx * 0.30f - hx, 0.03f, mz - nz * 0.30f - hz, &q0x, &q0y, &qs, &qz) || !wproj(&e, mx + nx * 0.30f - hx, 0.03f, mz + nz * 0.30f - hz, &q1x, &q1y, &qs, &qz)
                    || !wproj(&e, mx + nx * 0.30f + hx, 0.03f, mz + nz * 0.30f + hz, &q2x, &q2y, &qs, &qz) || !wproj(&e, mx - nx * 0.30f + hx, 0.03f, mz - nz * 0.30f + hz, &q3x, &q3y, &qs, &qz)) continue;
                tri(rgb, 0, q0x, q0y, q1x, q1y, q2x, q2y, sr, sg, sb, 0); tri(rgb, 0, q0x, q0y, q2x, q2y, q3x, q3y, sr, sg, sb, 0);
            }
            /* the rails: each has an inner and an outer edge here, joined to the same pair at the last step */
            float ex_[2], ey_[2], fx_[2], fy_[2], qs, qz;
            int ok = wproj(&e, a[0] - nx * 0.205f, 0.07f, a[1] - nz * 0.205f, &ex_[0], &ey_[0], &qs, &qz) && wproj(&e, a[0] - nx * 0.135f, 0.07f, a[1] - nz * 0.135f, &ex_[1], &ey_[1], &qs, &qz)
                  && wproj(&e, a[0] + nx * 0.135f, 0.07f, a[1] + nz * 0.135f, &fx_[0], &fy_[0], &qs, &qz) && wproj(&e, a[0] + nx * 0.205f, 0.07f, a[1] + nz * 0.205f, &fx_[1], &fy_[1], &qs, &qz);
            if (ok && have) {
                if (s0 < 16.0f) {
                    thin_line(rgb, lx[0], ly[0], ex_[0], ey_[0], cr, cg, cb, s0 < 6.0f ? 150 : 256);
                    thin_line(rgb, rx_[0], ry_[0], fx_[0], fy_[0], cr, cg, cb, s0 < 6.0f ? 150 : 256);
                } else {
                    tri(rgb, 0, lx[0], ly[0], l2x[0], l2y[0], ex_[1], ey_[1], cr, cg, cb, 0); tri(rgb, 0, lx[0], ly[0], ex_[1], ey_[1], ex_[0], ey_[0], cr, cg, cb, 0);
                    tri(rgb, 0, rx_[0], ry_[0], r2x[0], r2y[0], fx_[1], fy_[1], cr, cg, cb, 0); tri(rgb, 0, rx_[0], ry_[0], fx_[1], fy_[1], fx_[0], fy_[0], cr, cg, cb, 0);
                }
            }
            have = ok;
            lx[0] = ex_[0]; ly[0] = ey_[0]; l2x[0] = ex_[1]; l2y[0] = ey_[1];
            rx_[0] = fx_[0]; ry_[0] = fy_[0]; r2x[0] = fx_[1]; r2y[0] = fy_[1];
        }
    }

    /* ---- 4: upright things. Boxes first: for each column, where its line of sight enters each box. */
    for (int i = 0; i < NBOX; i++) {
        const boxdef *b = &boxes[i];
        float dx = b->x - e.cx, dz = b->z - e.cz, zc = dx * e.fx + dz * e.fz, xc = dx * e.rx + dz * e.rz, rad = b->hw + b->hd;
        if (zc < -rad || (xc < 0 ? -xc : xc) > (zc + rad) * 0.82f + rad) continue;          /* behind us or off to one side */
        float bcs = c->bc[i], bsn = c->bs[i];
        float ox = -dx * bcs - dz * bsn, oz = dx * bsn - dz * bcs;                           /* the eye, in the box's own frame */
        if (ox > -b->hw && ox < b->hw && oz > -b->hd && oz < b->hd) continue;                /* we are under it (the tunnel's lintel) */
        for (int col = 0; col < W; col++) {
            float dirx = ex + kx * ((float)col + 0.5f), dirz = ez + kz * ((float)col + 0.5f);
            float ddx = dirx * bcs + dirz * bsn, ddz = -dirx * bsn + dirz * bcs;
            float ix = 1.0f / (ddx > 1e-6f || ddx < -1e-6f ? ddx : 1e-6f), iz = 1.0f / (ddz > 1e-6f || ddz < -1e-6f ? ddz : 1e-6f);
            float t1 = (-b->hw - ox) * ix, t2 = (b->hw - ox) * ix, t3 = (-b->hd - oz) * iz, t4 = (b->hd - oz) * iz, sw;
            if (t1 > t2) { sw = t1; t1 = t2; t2 = sw; }
            if (t3 > t4) { sw = t3; t3 = t4; t4 = sw; }
            float tin = t1 > t3 ? t1 : t3, tout = t2 < t4 ? t2 : t4;
            if (tin >= tout || tin < 0.2f) continue;
            int xface = t1 > t3, face = xface ? (ddx > 0 ? 0 : 1) : (ddz > 0 ? 2 : 3);
            float u = xface ? oz + ddz * tin : ox + ddx * tin, half = xface ? b->hd : b->hw;
            float hor = e.hor + e.roll * (float)(col - 32), inv = SCALE / tin, zs = tin * (1.0f / SCALE);
            float yt = hor + (EYE - b->y1) * inv, yb = hor + (EYE - b->y0) * inv;
            int y0 = yt < 0 ? 0 : (int)yt, y1 = yb > (float)H ? H : (int)yb, zq = zq_of(tin), l[3];
            if (y0 >= y1) continue;
            static const int16_t face_shade[4] = { 256, 176, 214, 150 };
            light_at(e.cx + dirx * tin, e.cz + dirz * tin, flick, l);
            int sh = face_shade[face];
            for (int y = y0; y < y1; y++) {
                if (zb[y * W + col] < zq) continue;
                float v = EYE - ((float)y + 0.5f - hor) * zs - b->y0;
                int c3[3];
                paper(b->style, u, v, half, b->y1 - b->y0, c3);
                uint8_t *px = rgb + (y * W + col) * 3;
                px[0] = sat8(c3[0] * l[0] * sh >> 16); px[1] = sat8(c3[1] * l[1] * sh >> 16); px[2] = sat8(c3[2] * l[2] * sh >> 16);
                zb[y * W + col] = (uint8_t)zq;
            }
        }
    }
    /* the trunk, and the red stand it sits in */
    for (int part = 0; part < 2; part++) {
        float rad = part ? 0.55f : 1.5f, top = part ? BOUGH + 0.6f : 0.8f;
        float ox = e.cx - TREE_X, oz = e.cz - TREE_Z;
        for (int col = 0; col < W; col++) {
            float dirx = ex + kx * ((float)col + 0.5f), dirz = ez + kz * ((float)col + 0.5f);
            float qa = dirx * dirx + dirz * dirz, qb = ox * dirx + oz * dirz, disc = qb * qb - qa * (ox * ox + oz * oz - rad * rad);
            if (disc <= 0) continue;
            float tin = (-qb - fsqrt(disc)) / qa;
            if (tin < 0.2f) continue;
            float hor = e.hor + e.roll * (float)(col - 32), inv = SCALE / tin;
            float yt = hor + (EYE - top) * inv, yb = hor + EYE * inv;
            int y0 = yt < 0 ? 0 : (int)yt, y1 = yb > (float)H ? H : (int)yb, zq = zq_of(tin);
            float round_ = fsqrt(disc) / (rad * fsqrt(qa));                        /* 1 facing us, 0 at the edge */
            int sh = 110 + (int)(146.0f * round_);
            for (int y = y0; y < y1; y++) {
                if (zb[y * W + col] < zq) continue;
                uint8_t *px = rgb + (y * W + col) * 3;
                if (part) { int n = (int)(hash2(col * 3, y / 3) & 15u); px[0] = (uint8_t)((70 + n) * sh >> 8); px[1] = (uint8_t)((46 + n / 2) * sh >> 8); px[2] = (uint8_t)(28 * sh >> 8); }
                else { px[0] = (uint8_t)(170 * sh >> 8); px[1] = (uint8_t)(22 * sh >> 8); px[2] = (uint8_t)(28 * sh >> 8); }
                zb[y * W + col] = (uint8_t)zq;
            }
        }
    }
    /* baubles: glass balls, lit from above, each with a bright point where it catches the lights */
    for (int i = 0; i < NBALL; i++) {
        const balldef *b = &balls[i];
        float px, py, s, zc;
        if (!wproj(&e, b->x, b->y, b->z, &px, &py, &s, &zc)) continue;
        float r = b->r * s;
        if (px + r < 0 || px - r > (float)W || py + r < 0 || py - r > (float)H) continue;
        int zq = zq_of(zc);
        const uint8_t *col = ball_rgb[b->colour];
        if (b->y > 1.0f) {                      /* its cap, and the thread up into the boughs */
            wlimb(rgb, &e, b->x, b->y + b->r, b->z, b->x, BOUGH, b->z, 0.03f, 190, 180, 150);
            ell(rgb, zb, px, py - r, r * 0.22f + 0.4f, r * 0.16f + 0.4f, 214, 180, 80, zq);
        }
        float ir = 1.0f / (r > 0.6f ? r : 0.6f);
        int bya = py - r - 1.0f < 0 ? 0 : (int)(py - r - 1.0f), byb = py + r + 1.0f > (float)(H - 1) ? H - 1 : (int)(py + r + 1.0f);
        int bxa = px - r - 1.0f < 0 ? 0 : (int)(px - r - 1.0f), bxb = px + r + 1.0f > (float)(W - 1) ? W - 1 : (int)(px + r + 1.0f);
        for (int y = bya; y <= byb; y++)
            for (int x = bxa; x <= bxb; x++) {
                float dx = ((float)x + 0.5f - px) * ir, dy = ((float)y + 0.5f - py) * ir, d2 = dx * dx + dy * dy;
                if (d2 >= 1.0f || zb[y * W + x] < zq) continue;
                float nz = 1.0f - d2 * 0.5f, lam = 0.34f + 0.66f * fmax_(0.0f, -dx * 0.45f - dy * 0.55f + nz * 0.55f);
                float hx = dx + 0.36f, hy = dy + 0.4f, spec = 1.0f - (hx * hx + hy * hy) * 14.0f;
                int k = (int)(lam * 256.0f), sp = spec > 0 ? (int)(spec * 230.0f) : 0;
                int a = (int)((1.0f - d2) * r * 200.0f);
                blend(rgb, x, y, (col[0] * k >> 8) + sp, (col[1] * k >> 8) + sp, (col[2] * k >> 8) + sp, a > 256 ? 256 : a);
            }
    }

    /* ---- 5: the cat. Her tail lies across the track until the last moment; her paw comes down ahead of us. */
    {
        float px, py, s, zc, tp[2], pp[2];
        int warm = (int)(150.0f * flick);
        route_at(TAIL_U, tp); route_at(PAW_U, pp);
        /* tail: round her side and out over the rails; when the train comes, the end of it whips back */
        float mx = CAT_X + (tp[0] - CAT_X) * 0.55f + 0.9f, mz = CAT_Z + (tp[1] - CAT_Z) * 0.55f + 0.2f;       /* the bend in the middle */
        float ox2 = tp[0] - 0.2f - mx, oz2 = tp[1] - 0.6f - mz;                                              /* from there to the tip, lying across the track */
        float ang = flicked * 2.5f, cs = fcos(ang), sn = fsin(ang);
        float e2x = mx + ox2 * cs + oz2 * sn, e2z = mz - ox2 * sn + oz2 * cs, lift = 0.22f + 0.35f * fsin(flicked * 3.14159f);
        wlimb(rgb, &e, CAT_X + 1.0f, 0.50f, CAT_Z - 0.4f, mx, 0.34f, mz, 0.62f, 26, 26, 32);      /* a long-haired cat's tail: full, and nearly as thick at the tip */
        wlimb(rgb, &e, mx, 0.34f, mz, e2x, lift + 0.06f, e2z, 0.56f, 26, 26, 32);
        if (wproj(&e, CAT_X, 0.0f, CAT_Z, &px, &py, &s, &zc) && px > -6.0f * s && px < (float)W + 6.0f * s) {
            float blink = 1.0f - bump(((float)(t % 150u) - 6.0f) * (1.0f / 5.0f));       /* a slow blink now and then */
            float lookx = (32.0f - px) / (3.0f * s);                      /* she follows the train: with her eyes, and her head after them */
            if (lookx > 1.0f) lookx = 1.0f;
            if (lookx < -1.0f) lookx = -1.0f;
            float wide = smooth((12.0f - to_paw) / 5.0f) * (1.0f - smooth((-2.0f - to_paw) / 3.0f));       /* her pupils open as it comes */
            float wiggle = smooth((8.6f - to_paw) / 0.8f) * (1.0f - smooth((6.6f - to_paw) / 0.6f)) * fsin(ft * 1.7f);     /* the shuffle before the pat */
            float twitch = bump(((float)((t + 40u) % 97u) - 8.0f) * (1.0f / 6.0f));
            cat(rgb, zb, px, py, s, zq_of(zc), lookx, 0.5f + 0.5f * at_cat, 0.86f * blink + 0.14f * wide * blink, wide, twitch, wiggle, warm, paw_out > 0.02f ? c->paw_side : 0);
        }
        /* The foreleg she pats with is one of the two she sits on: the one on the side the track is. It lifts
         * from where it stands, swings out from the shoulder, comes down on the rails and goes back. While it
         * is off the ground the cat above is drawn without that leg, and it is drawn here in its place. */
        float side = (float)c->paw_side;
        float shx = CAT_X + e.rx * 0.50f * side, shz = CAT_Z + e.rz * 0.50f * side;               /* her shoulder, and below it where the foot stands */
        float wx = shx + (pp[0] - shx) * paw_out, wz = shz + (pp[1] - shz) * paw_out, wy = 0.22f + 2.3f * paw_up;
        if (paw_out > 0.02f) {
            float jx = shx + (wx - shx) * 0.66f, jy = 2.05f + (wy + 0.25f - 2.05f) * 0.66f, jz = shz + (wz - shz) * 0.66f;       /* her wrist */
            wlimb(rgb, &e, shx, 2.05f, shz, jx, jy, jz, 0.60f, 22, 22, 28);
            wlimb(rgb, &e, jx, jy, jz, wx, wy + 0.25f, wz, 0.56f, 236, 232, 224);               /* the white sock */
            if (wproj(&e, wx, wy, wz, &px, &py, &s, &zc)) {
                ell(rgb, 0, px, py, 0.50f * s, 0.32f * s, 240, 238, 232, 0);
                if (wy > 0.9f) {                 /* lifted over us: the pads underneath */
                    ell(rgb, 0, px, py + 0.04f * s, 0.19f * s, 0.14f * s, 232, 150, 160, 0);
                    for (int k = -1; k <= 1; k++) ell(rgb, 0, px + 0.22f * s * (float)k, py - 0.15f * s + (k ? 0.04f * s : 0.0f), 0.085f * s, 0.075f * s, 232, 150, 160, 0);
                } else for (int k = -1; k <= 1; k++) thin_line(rgb, px + 0.16f * s * (float)k, py - 0.04f * s, px + 0.19f * s * (float)k, py + 0.26f * s, 150, 150, 156, 200);     /* toes */
            }
        } else {
            /* all four feet on the floor: choose the leg nearer the track for next time */
            c->paw_side = (int8_t)((pp[0] - CAT_X) * e.rx + (pp[1] - CAT_Z) * e.rz >= 0 ? 1 : -1);
        }
    }

    /* ---- 6: the front of the locomotive, and its smoke blowing back over us */
    float sway = c->roll * 40.0f, ny = clack * 0.6f + c->shake;
    if ((t % 6u) == 0) { float *f = c->puff[(t / 6u) % NPUFF]; f[0] = 32.0f + sway + (frnd() - 0.5f) * 1.5f; f[1] = 48.5f; f[2] = 1.6f; f[3] = 1.0f; }
    for (int i = 0; i < NPUFF; i++) {
        float *f = c->puff[i];
        if (f[3] <= 0) continue;
        f[1] -= 1.1f * dt; f[0] -= dyaw * 18.0f; f[2] += 0.30f * dt; f[3] -= 0.085f * dt;
        if (f[3] > 0) soft_disc(rgb, f[0], f[1], f[2], 206, 206, 212, (int)(f[3] * 150.0f), 0);
    }
    ell(rgb, 0, 32.0f + sway, 73.0f + ny, 21.0f, 14.0f, 228, 186, 74, 0);                     /* brass band round the smokebox */
    ell(rgb, 0, 32.0f + sway, 74.0f + ny, 19.5f, 13.0f, 150, 20, 26, 0);                     /* the red boiler */
    ell(rgb, 0, 26.0f + sway, 66.5f + ny, 8.0f, 2.6f, 214, 70, 70, 0);                       /* a gleam along it */
    for (int y = 50; y < 62; y++) {                                                         /* the chimney, flared at the top */
        int halfw = y < 52 ? 5 : 3;
        for (int x = -halfw; x <= halfw; x++) {
            int k = 256 - (x + halfw) * 20;
            if (y == 52 || y == 53) put(rgb, 32 + (int)sway + x, y + (int)ny, 228 * k >> 8, 186 * k >> 8, 74 * k >> 8);
            else put(rgb, 32 + (int)sway + x, y + (int)ny, 40 * k >> 8, 40 * k >> 8, 46 * k >> 8);
        }
    }
}

#ifdef FX_HOST
/* for the preview program: the cat alone, at a chosen size and attitude, to judge her without riding the lap */
void train_cat_card(uint8_t *rgb, float size, float lookx, float looky, float open, float wide, float twitch, float wiggle)
{
    static uint8_t zb[W * H];
    for (int i = 0; i < W * H; i++) { zb[i] = 200; rgb[i * 3] = (uint8_t)(i / W > 54 ? 70 : 44); rgb[i * 3 + 1] = (uint8_t)(i / W > 54 ? 44 : 56); rgb[i * 3 + 2] = (uint8_t)(i / W > 54 ? 26 : 48); }
    cat(rgb, zb, 32.0f, 56.0f, size, 60, lookx, looky, open, wide, twitch, wiggle, 130, 0);
}
#endif
