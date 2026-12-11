/* A ski run, seen through the skier's goggles: push off at the top at dusk, weave down through the pines,
 * swerve round a polar bear that rears up, pass between a mother bear and her cub, take a jump, and glide
 * in under the finish banner to a lit lodge.
 *
 * The slope is a flat sheet of snow seen in perspective, one row of the picture for each distance, and the
 * trees, bears and buildings are flat cut-outs stood on it, drawn from the farthest to the nearest. The
 * skier follows a line fixed in advance, and nothing is ever planted on that line, so the way is always
 * clear; the trees that seem to be dead ahead are put where he was heading a moment before he turned.
 *
 * Like the other animation files this touches no hardware and also builds on a computer. */
#include "effects.h"
#include "effects_draw.h"
#include "effects_figures.h"

#define FOCAL 34.0f             /* pixels across for one unit of width at distance 1 */
#define EYE 1.7f                /* the skier's eyes above the snow */
#define HORIZON 23.0f
#define CELL 2.5f               /* things are planted this far apart down the hill */
#define SEE 72.0f               /* how far down the hill anything is drawn */
#define U_BEAR 250.0f           /* a bear sitting in the way */
#define U_FAMILY 362.0f         /* a mother and cub, one each side */
#define U_LIP 430.0f            /* the lip of the jump */
#define U_LAND 449.0f
#define U_GATE 520.0f           /* the finish */
#define U_STOP 528.0f
#define NSPRAY 26
#define NSTREAK 22

typedef struct {
    float time, u, speed, still;                /* seconds since the start; how far down; how fast; time spent stopped at the bottom */
    uint32_t t;
    struct { float x, y, vx, vy, life; } spray[NSPRAY];
    uint8_t landed;
} ski_t;
typedef char ski_fits[sizeof(ski_t) <= FX_STATE_BYTES ? 1 : -1];
#define SK ((ski_t *)fx_state())

/* the skier's line: where he is across the hill when he is u down it */
static float line_at(float u)
{
    float a = ramp(u, 20.0f, 60.0f) * (1.0f - ramp(u, 470.0f, 512.0f)) * (1.0f - 0.8f * bump((u - 438.0f) / 40.0f));
    return a * (5.5f * fsin(u * 0.050f) + 2.6f * fsin(u * 0.117f + 1.0f));
}

/* how thickly the hill is wooded at u: 0 bare .. 1 forest */
static float wooded(float u)
{
    float d = 0.25f + 0.55f * ramp(u, 60.0f, 190.0f);
    d *= 1.0f - 0.9f * bump((u - U_BEAR) / 28.0f);              /* clearings round the bears and the jump */
    d *= 1.0f - 0.8f * bump((u - U_FAMILY) / 20.0f);
    d *= 1.0f - 0.9f * bump((u - 440.0f) / 34.0f);
    d *= 1.0f - 0.85f * ramp(u, 480.0f, 505.0f);
    return d + 0.5f * bump((u - 315.0f) / 26.0f);
}

/* how the picture is seen at this moment */
typedef struct { float u, x, turn, roll, hor, eye, pan; } view_t;

/* where a thing at (wx, wu) on the snow stands on the picture; returns pixels per unit there, or 0 if out of sight */
static float seen(const view_t *v, float wx, float wu, float *sx, float *sy)
{
    float z = wu - v->u;
    if (z < 1.1f || z > SEE) return 0;
    float q = FOCAL / z;
    *sx = 32.0f + (wx - v->x - z * v->turn) * q + v->pan;
    *sy = v->hor + v->eye * q + v->roll * (*sx - 32.0f);
    return q;
}

/* distance lends everything the colour of the dusk */
static inline void hazed(uint8_t *rgb, int x, int y, int r, int g, int b, float fog)
{
    int k = (int)(fog * 256.0f);
    put(rgb, x, y, (r * (256 - k) + 118 * k) >> 8, (g * (256 - k) + 110 * k) >> 8, (b * (256 - k) + 160 * k) >> 8);
}

/* a pine standing on (sx, sy): hgt units tall at q pixels to the unit */
static void pine(uint8_t *rgb, float sx, float sy, float q, float hgt, float fog)
{
    float hpx = hgt * q, top = sy - hpx, wide = hgt * 0.31f * q;
    if (sy < 0 || top > 63.0f || sx < -wide || sx > 64.0f + wide) return;
    int y0 = top < 0 ? 0 : (int)top, y1 = sy > 63.0f ? 63 : (int)sy;
    for (int y = y0; y <= y1; y++) {
        float f = ((float)y + 0.5f - top) / hpx;
        if (f > 0.92f) {                                                    /* the trunk */
            float half = fmax_(0.5f, hgt * 0.045f * q);
            for (int x = (int)(sx - half); x <= (int)(sx + half); x++) hazed(rgb, x, y, 70, 46, 34, fog);
            continue;
        }
        float tier = f * 4.6f, tf = tier - (float)(int)tier, half = wide * (0.10f + 0.90f * f) * (0.50f + 0.50f * tf) + 0.4f;
        int xa = (int)(sx - half), xb = (int)(sx + half);
        if (xa < 0) xa = 0;
        if (xb > 63) xb = 63;
        for (int x = xa; x <= xb; x++) {
            float u = ((float)x + 0.5f - sx) / half;
            int snowy = tf < 0.34f - 0.20f * u && hpx > 5.0f;                /* snow lies along the top of each tier, most on the lit side */
            if (snowy) hazed(rgb, x, y, 226 - (int)(30.0f * tf), 232 - (int)(26.0f * tf), 250, fog);
            else { int g = 44 + (int)(26.0f * (1.0f - tf)) - (int)(12.0f * u); hazed(rgb, x, y, 10 + g / 5, g, 30 + g / 3, fog); }
        }
    }
}

/* a polar bear facing us on (sx, sy). up: 0 sitting .. 1 reared on its hind legs with its arms up.
 * small: a cub. dressed: in a red scarf and a Santa hat, waving. */
static void bear(uint8_t *rgb, float sx, float sy, float q, float up, int small, int dressed, float wave, float fog)
{
    float s = q * (small ? 0.6f : 1.0f), bh = lerp(0.78f, 1.22f, up), by = sy - bh * s, hy = sy - (lerp(1.72f, 2.62f, up)) * s;
    if (sx < -3.0f * s || sx > 64.0f + 3.0f * s || s < 0.6f) return;
    int k = 256 - (int)(fog * 200.0f);
    oval(rgb, sx + 0.10f * s, by + 0.06f * s, 0.92f * s + 0.5f, (bh + 0.02f) * s + 0.5f, 128, 142, 186, k);          /* its shadowed edge, so it shows against the snow */
    oval(rgb, sx - 0.04f * s, by, 0.82f * s, (bh - 0.04f) * s, 244, 241, 228, k);
    oval(rgb, sx + 0.3f * s, by + 0.3f * s, 0.5f * s, 0.6f * bh * s, 214, 220, 234, k * 2 / 5);
    for (int i = -1; i <= 1; i += 2) {                                       /* hind feet, and arms that go up as it rears */
        float fi = (float)i;
        oval(rgb, sx + fi * 0.62f * s, sy - 0.14f * s, 0.34f * s + 0.4f, 0.2f * s + 0.4f, 232, 232, 226, k);
        float ax = sx + fi * 0.72f * s, ay = sy - lerp(1.15f, 2.05f, up) * s, lift = up + (dressed && i > 0 ? 0.8f + 0.25f * wave : 0);
        float px = sx + fi * lerp(0.82f, 1.45f, lift > 1 ? 1 : lift) * s + (dressed && i > 0 ? wave * 0.25f * s : 0), py = ay + lerp(0.75f, -0.85f, lift > 1 ? 1 : lift) * s;
        thick_line(rgb, ax, ay, px, py, 0.46f * s + 0.6f, 0.40f * s + 0.6f, 128, 142, 186, k);
        thick_line(rgb, ax, ay, px, py, 0.42f * s, 0.36f * s, 240, 238, 226, k);
        soft_disc(rgb, px, py, 0.26f * s + 0.3f, 250, 248, 238, k * 5 / 2, 0);
    }
    soft_disc(rgb, sx - 0.36f * s, hy - 0.36f * s, 0.19f * s + 0.4f, 226, 228, 226, k * 5 / 2, 0);
    soft_disc(rgb, sx + 0.36f * s, hy - 0.36f * s, 0.19f * s + 0.4f, 226, 228, 226, k * 5 / 2, 0);
    oval(rgb, sx + 0.05f * s, hy + 0.03f * s, 0.55f * s + 0.4f, 0.50f * s + 0.4f, 128, 142, 186, k);
    oval(rgb, sx, hy, 0.50f * s, 0.46f * s, 248, 245, 234, k);
    if (s > 2.2f) {
        oval(rgb, sx, hy + 0.14f * s, 0.24f * s, 0.19f * s, 222, 224, 228, k);
        soft_disc(rgb, sx, hy + 0.06f * s, fmax_(0.6f, 0.085f * s), 26, 22, 28, k * 3, 0);
        soft_disc(rgb, sx - 0.2f * s, hy - 0.1f * s, fmax_(0.5f, 0.06f * s), 20, 18, 24, k * 3, 0);
        soft_disc(rgb, sx + 0.2f * s, hy - 0.1f * s, fmax_(0.5f, 0.06f * s), 20, 18, 24, k * 3, 0);
        if (up > 0.5f && !dressed) oval(rgb, sx, hy + 0.27f * s, 0.14f * s, 0.11f * s * up, 120, 26, 34, k);      /* a roar */
    }
    if (dressed) {
        thick_line(rgb, sx - 0.5f * s, hy + 0.48f * s, sx + 0.5f * s, hy + 0.48f * s, 0.24f * s, 0.24f * s, 214, 36, 44, k);
        thick_line(rgb, sx + 0.3f * s, hy + 0.5f * s, sx + 0.42f * s, hy + 1.0f * s, 0.2f * s, 0.2f * s, 190, 28, 38, k);
        santa_hat(rgb, sx, hy - 0.40f * s, 0.9f * s, 1, 0.3f * wave);
    }
}

/* the lodge at the bottom: log walls, snow on the roof, lit windows */
static void lodge(uint8_t *rgb, float sx, float sy, float q, uint32_t t)
{
    float w = 4.2f * q, h = 2.6f * q;
    if (q < 0.5f || sx + w < 0 || sx - w > 64) return;
    for (int y = (int)(sy - h); y <= (int)sy; y++) for (int x = (int)(sx - w); x <= (int)(sx + w); x++) put(rgb, x, y, 96 - ((y & 1) ? 16 : 0), 60 - ((y & 1) ? 10 : 0), 40);
    for (int i = 0; i <= (int)(2.4f * q); i++) {                             /* the gable, under a thick cap of snow */
        float f = (float)i / (2.4f * q), half = (w + 0.5f * q) * f;
        int y = (int)(sy - h - 2.4f * q) + i;
        for (int x = (int)(sx - half); x <= (int)(sx + half); x++) { int edge = (float)x < sx - half + 1.2f * q * 0.4f + 1.0f || (float)x > sx + half - 1.2f * q * 0.4f - 1.0f || i < 2; put(rgb, x, y, edge ? 236 : 84, edge ? 240 : 52, edge ? 252 : 36); }
    }
    for (int i = -1; i <= 1; i++) {                                          /* windows, and the door in the middle */
        float cx = sx + (float)i * 2.5f * q;
        if (i == 0) { for (int y = (int)(sy - 1.7f * q); y <= (int)sy; y++) for (int x = (int)(sx - 0.5f * q); x <= (int)(sx + 0.5f * q); x++) put(rgb, x, y, 150, 40, 40); continue; }
        for (int y = (int)(sy - 1.9f * q); y <= (int)(sy - 0.8f * q); y++) for (int x = (int)(cx - 0.7f * q); x <= (int)(cx + 0.7f * q); x++) put(rgb, x, y, 255, 214, 110);
        soft_disc(rgb, cx, sy - 1.3f * q, 2.2f * q, 255, 190, 90, 60, 1);
    }
    for (int i = 0; i <= 10; i++) {                                          /* fairy lights along the eaves */
        static const uint8_t c[3][3] = { { 255, 80, 70 }, { 255, 220, 90 }, { 110, 230, 130 } };
        int tw = 150 + (int)(100 * fsin((float)t * 0.2f + (float)i * 1.9f));
        splat(rgb, sx - w + (float)i * w * 0.2f, sy - h + 0.6f + 0.25f * q * bump(((float)(i % 2)) * 2.0f - 1.0f), c[i % 3][0], c[i % 3][1], c[i % 3][2], tw);
    }
}

void ski_init(void)
{
    ski_t *s = SK;
    s->time = 0; s->u = 0; s->speed = 0; s->still = 0; s->t = 0; s->landed = 0;
    for (int i = 0; i < NSPRAY; i++) s->spray[i].life = 0;
}

static void spray(ski_t *s, float x, float y, float vx, float vy, float life)
{
    for (int i = 0; i < NSPRAY; i++) if (s->spray[i].life <= 0) { s->spray[i].x = x; s->spray[i].y = y; s->spray[i].vx = vx; s->spray[i].vy = vy; s->spray[i].life = life; return; }
}

void ski_frame(uint8_t *rgb)
{
    ski_t *s = SK;
    float dt = fx_dt * 0.033f;
    /* ---- how fast: off from a standstill, quicker in the open, slower in the trees, and a stop at the bottom */
    float want = s->time < 1.3f ? 0 : 13.5f + 3.5f * (1.0f - wooded(s->u)) + 2.0f * bump((s->u - 415.0f) / 30.0f);
    want -= 7.0f * bump((s->u - (U_BEAR - 7.0f)) / 15.0f) + 6.0f * bump((s->u - (U_FAMILY - 7.0f)) / 15.0f);       /* he checks his speed for the bears */
    if (s->u > U_GATE - 26.0f) want = fmax_(0.0f, (U_STOP - s->u) * 0.62f);
    s->speed += (want - s->speed) * (want > s->speed ? 1.1f : 2.6f) * dt;
    if (s->u > U_STOP - 0.5f) { s->speed = 0; s->still += dt; }
    s->u += s->speed * dt;
    if (s->still > 4.6f) { ski_init(); }
    float u = s->u, go = clamp01(s->speed / 15.0f);

    /* ---- the eye: across the hill, turned along the line, leaning into the bend, bumping, and flying off the jump */
    view_t v;
    v.u = u; v.x = line_at(u);
    v.turn = (line_at(u + 1.0f) - line_at(u - 1.0f)) * 0.5f;
    float bend = line_at(u + 3.0f) - 2.0f * line_at(u) + line_at(u - 3.0f);                  /* how hard he is turning, and which way */
    v.roll = clamp01(go * 1.5f) * bend * 0.26f;
    if (v.roll > 0.24f) v.roll = 0.24f;
    if (v.roll < -0.24f) v.roll = -0.24f;
    float air = u > U_LIP && u < U_LAND ? (u - U_LIP) / (U_LAND - U_LIP) : -1.0f, hang = air >= 0 ? 4.0f * air * (1.0f - air) : 0;
    float bump_ = 0.5f * fsin(u * 1.3f) * go + 0.35f * fsin(u * 3.1f) * go;
    float ramp_up = bump((u - (U_LIP - 3.0f)) / 6.0f), thud = u >= U_LAND ? bump((u - U_LAND - 2.0f) / 4.0f) : 0;
    v.eye = EYE + 2.4f * hang - 0.25f * thud;
    v.hor = HORIZON + bump_ * (air >= 0 ? 0.2f : 1.0f) + 5.0f * ramp_up - 6.5f * hang + 3.0f * thud + 2.0f * (1.0f - ramp(s->time, 0.3f, 1.6f));
    float stop = ramp(u, U_GATE + 1.0f, U_STOP);                                             /* turning to a stop, facing the lodge */
    v.pan = -22.0f * stop;

    /* ---- sky, far mountains, and the snow, row by row */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            float yy = (float)y + 0.5f - v.hor - v.roll * ((float)x - 31.5f);
            if (yy <= 0.4f) {
                float k = clamp01(1.0f + yy / 30.0f), az = (float)x - v.pan * 0.5f + v.turn * 46.0f;
                int r = (int)(16 + 150 * k * k * k), g = (int)(22 + 84 * k * k), b = (int)(62 + 86 * k);
                r += (int)(70.0f * k * k * bump((az - 22.0f) / 40.0f)); g += (int)(34.0f * k * k * bump((az - 22.0f) / 40.0f));       /* the afterglow */
                float far = 9.0f * vnoise(az * 0.045f + 20.0f) + 4.0f * vnoise(az * 0.13f + 3.0f) + 2.0f, near = 5.5f * vnoise(az * 0.07f + 60.0f) + 1.5f;
                if (-yy < near) { r = 44; g = 50; b = 92; if (-yy > near - 1.2f) { r = 150; g = 150; b = 196; } }
                else if (-yy < far) { r = 78; g = 76; b = 128; if (-yy > far - 2.0f - 1.5f * vnoise(az * 0.5f)) { r = 236; g = 188; b = 196; } }
                else { uint32_t h = hash2(x + (int)(v.turn * 46.0f), y); if (h % 61 == 0 && k < 0.7f) { int tw = 90 + (int)(h >> 8 & 63); r += tw; g += tw; b += tw; } }
                p[0] = sat8(r); p[1] = sat8(g); p[2] = sat8(b);
                continue;
            }
            float z = v.eye * FOCAL / yy, wu = u + z, wx = v.x + z * v.turn + ((float)x - 31.5f - v.pan) * z / FOCAL;
            float fog = clamp01(z / SEE); fog = fog * fmax_(fog, 0.35f);
            float n = vnoise(wx * 0.9f + wu * 0.37f) * vnoise(wu * 0.8f - wx * 0.21f + 50.0f);                              /* humps and hollows rushing up */
            float off = wx - line_at(wu);                                                                                   /* how far off the skier's line */
            float track = fabs_(fabs_(off + 0.9f * fsin(wu * 0.07f)) - 0.45f) < 0.07f + z * 0.004f && z < 26.0f ? 1.0f : 0.0f;      /* someone's tracks, a little way off it */
            float rib = z < 14.0f ? 0.5f + 0.5f * fsin(wx * 9.0f) : 0.5f;                                                   /* the groomer's corduroy */
            float lit = 0.80f + 0.34f * n - 0.035f * rib - 0.10f * track;
            if (wu > U_LIP - 7.0f && wu < U_LIP) lit += 0.16f * ((wu - (U_LIP - 7.0f)) / 7.0f);                             /* the kicker catches the light */
            if (wu >= U_LIP && wu < U_LIP + 1.6f && air < 0) lit -= 0.4f;                                                   /* and the drop behind its lip is in shadow */
            int r = (int)(206.0f * lit), g = (int)(218.0f * lit), b = (int)(246.0f * (0.6f + 0.4f * lit));
            int k = (int)(fog * 256.0f);
            p[0] = sat8((r * (256 - k) + 130 * k) >> 8); p[1] = sat8((g * (256 - k) + 118 * k) >> 8); p[2] = sat8((b * (256 - k) + 170 * k) >> 8);
        }

    /* ---- everything standing on the hill, from the farthest to the nearest */
    int k1 = (int)((u + SEE) / CELL), k0 = (int)((u + 1.1f) / CELL);
    for (int k = k1; k >= k0; k--) {
        float wu = (float)k * CELL, z = wu - u, fog = clamp01(z / SEE), on = line_at(wu), sx, sy, q, dense = wooded(wu);
        fog = fog * fmax_(fog, 0.35f) * 0.9f;
        if (wu < 8.0f || wu > U_STOP + 40.0f) continue;
        /* the lodge and the finish, beyond the last of the trees */
        if (k == (int)((U_STOP + 10.0f) / CELL) && (q = seen(&v, 10.5f, wu, &sx, &sy)) > 0) lodge(rgb, sx, sy, q, s->t);
        if (k == (int)((U_STOP + 5.0f) / CELL) && (q = seen(&v, 2.4f, wu, &sx, &sy)) > 0) bear(rgb, sx, sy, q, 0.9f, 0, 1, fsin(s->time * 7.0f), fog);
        for (int i = 0; i < 3; i++) {                                         /* pines scattered either side */
            uint32_t h = hash2(k, 17 + i * 31);
            if ((float)(h & 255) > dense * (i == 2 ? 150.0f : 235.0f)) continue;
            float wx = ((float)(h >> 8 & 1023) / 1023.0f * 2.0f - 1.0f) * 27.0f;
            if (fabs_(wx - on) < 2.5f) continue;
            if (wu > U_GATE - 6.0f && wx > -2.0f) continue;                    /* the lodge's yard is clear */
            if ((q = seen(&v, wx, wu + (float)(h >> 18 & 3) * 0.5f, &sx, &sy)) > 0) pine(rgb, sx, sy, q, 3.6f + (float)(h >> 20 & 15) * 0.22f, fog);
        }
        /* a tree dead ahead: it stands where he was heading before he turned */
        if ((hash2(k, 5) & 3) == 0 && dense > 0.3f && wu > 60.0f) {
            float was = line_at(wu - 14.0f) + (line_at(wu - 13.0f) - line_at(wu - 15.0f)) * 7.0f;
            if (fabs_(was - on) > 2.3f && (q = seen(&v, was, wu, &sx, &sy)) > 0) pine(rgb, sx, sy, q, 5.2f, fog);
        }
        if (k % 10 == 0 && wu < U_GATE - 10.0f && wu > 30.0f)                  /* course poles, red on the left and blue on the right */
            for (int i = -1; i <= 1; i += 2)
                if ((q = seen(&v, on + (float)i * 3.3f, wu, &sx, &sy)) > 0) {
                    thick_line(rgb, sx, sy, sx, sy - 1.5f * q, fmax_(0.8f, 0.07f * q), fmax_(0.8f, 0.07f * q), i < 0 ? 230 : 60, i < 0 ? 50 : 110, i < 0 ? 50 : 240, 256 - (int)(fog * 200.0f));
                    if (q > 1.6f) thick_line(rgb, sx, sy - 1.45f * q, sx + (float)i * 0.5f * q, sy - 1.3f * q, 0.3f * q, 0.25f * q, i < 0 ? 230 : 60, i < 0 ? 50 : 110, i < 0 ? 50 : 240, 256 - (int)(fog * 200.0f));
                }
        /* the bears */
        if (k == (int)(U_BEAR / CELL)) {
            float was = line_at(wu - 16.0f) + (line_at(wu - 15.0f) - line_at(wu - 17.0f)) * 8.0f;
            if (fabs_(was - on) < 2.6f) was = on + (was > on ? 2.6f : -2.6f);
            if ((q = seen(&v, was, wu, &sx, &sy)) > 0) bear(rgb, sx, sy, q * 1.25f, 1.0f - ramp(z, 9.0f, 20.0f), 0, 0, 0, fog);
        }
        if (k == (int)(U_FAMILY / CELL)) {
            if ((q = seen(&v, on - 2.9f, wu, &sx, &sy)) > 0) bear(rgb, sx, sy, q * 1.25f, 0.55f * (1.0f - ramp(z, 6.0f, 14.0f)), 0, 0, 0, fog);
            if ((q = seen(&v, on + 2.7f, wu + 1.0f, &sx, &sy)) > 0) bear(rgb, sx, sy, q * 1.25f, 1.0f - ramp(z, 8.0f, 18.0f), 1, 0, 0, fog);
        }
        if (k == (int)(U_GATE / CELL)) {                                      /* the finish: two posts and a chequered banner */
            float lx, ly, rx, ry, ql = seen(&v, on - 4.0f, wu, &lx, &ly), qr = seen(&v, on + 4.0f, wu, &rx, &ry);
            if (ql > 0 && qr > 0) {
                thick_line(rgb, lx, ly, lx, ly - 4.0f * ql, fmax_(1.0f, 0.16f * ql), fmax_(1.0f, 0.16f * ql), 220, 50, 50, 256);
                thick_line(rgb, rx, ry, rx, ry - 4.0f * qr, fmax_(1.0f, 0.16f * qr), fmax_(1.0f, 0.16f * qr), 220, 50, 50, 256);
                for (int x = (int)lx; x <= (int)rx; x++) {
                    float f = ((float)x - lx) / (rx - lx + 0.01f), top = lerp(ly - 4.0f * ql, ry - 4.0f * qr, f), deep = 0.9f * ql;
                    for (int y = (int)top; y <= (int)(top + deep); y++) { int chk = ((int)(f * 16.0f) + (int)(((float)y - top) / deep * 2.0f)) & 1; put(rgb, x, y, chk ? 240 : 24, chk ? 240 : 24, chk ? 240 : 30); }
                }
            }
        }
    }

    /* ---- snow in the air: flakes streaming past from the point he is heading for */
    for (int i = 0; i < NSTREAK; i++) {
        uint32_t h = hash2(i, 733);
        float a = (float)(h & 1023) * (6.2832f / 1024.0f), ph = (float)((s->t * (5 + (h >> 10 & 7)) + (h >> 14 & 255)) & 255) / 255.0f;
        float rad = 2.0f + ph * ph * 46.0f * (0.35f + 0.65f * go), cx = 32.0f + v.pan * 0.4f, cy = v.hor - 2.0f;
        float px = cx + rad * fcos(a), py = cy + rad * fsin(a) * 0.9f + (1.0f - go) * ph * 14.0f;
        thin_line(rgb, px, py, px + fcos(a) * ph * 3.0f * go, py + fsin(a) * ph * 3.0f * go, 240, 244, 255, 70 + (int)(120.0f * ph));
    }

    /* ---- what he can see of himself: the tips of his skis, and his mittens on the poles */
    float edge = v.roll * 26.0f, jig = bump_ * 0.6f, lift = 5.0f * hang;
    for (int i = -1; i <= 1; i += 2) {
        float fi = (float)i, bx = 32.0f + fi * 8.5f + edge * 0.6f + 9.0f * stop, tx = 32.0f + fi * 4.4f + edge * 1.5f + v.turn * 9.0f + 5.0f * stop, ty = 51.5f + jig - lift + fi * edge * 0.12f;
        thick_line(rgb, bx, 65.0f, tx, ty, 5.6f, 3.2f, 30, 34, 60, 256);                          /* the ski, dark underneath its edge */
        thick_line(rgb, bx - 0.3f, 65.0f, tx - 0.2f, ty + 0.6f, 4.2f, 2.2f, 226, 52, 44, 256);
        thick_line(rgb, bx - 0.8f, 65.0f, tx - 0.5f, ty + 1.8f, 1.2f, 0.8f, 255, 150, 120, 200);
        soft_disc(rgb, tx, ty - 0.2f, 1.5f, 250, 246, 236, 640, 0);                               /* the turned-up tip */
    }
    for (int i = -1; i <= 1; i += 2) {
        float fi = (float)i, plant = fi * v.roll > 0.06f ? ramp(fi * v.roll, 0.06f, 0.18f) : 0;      /* the inside pole goes in on a turn */
        float hx = 32.0f + fi * 24.0f + edge * 0.3f, hy = 55.5f + jig * 1.4f - 4.0f * plant - lift * 0.6f + 3.0f * (1.0f - go) * fsin(s->time * 5.0f + fi) * (s->time < 3.0f ? 1.0f : 0.0f);
        thick_line(rgb, hx - fi * 1.2f, hy - 5.5f, hx + fi * 5.0f, 65.0f, 1.3f, 1.3f, 180, 186, 200, 256);     /* the pole */
        thick_line(rgb, hx - fi * 1.4f, hy - 6.0f, hx - fi * 0.9f, hy - 3.5f, 2.0f, 2.0f, 30, 30, 40, 256);
        oval(rgb, hx, hy, 4.4f, 3.6f, 196, 30, 40, 256);                                          /* the mitten, and its cuff */
        oval(rgb, hx - fi * 0.8f, hy - 0.9f, 2.6f, 2.0f, 232, 60, 60, 256);
        soft_disc(rgb, hx - fi * 3.6f, hy + 0.2f, 1.9f, 206, 34, 44, 640, 0);
        thick_line(rgb, hx + fi * 2.2f, hy + 3.4f, hx + fi * 7.5f, 65.0f, 6.4f, 7.5f, 40, 70, 150, 256);       /* his sleeve */
        thick_line(rgb, hx + fi * 1.6f, hy + 2.6f, hx + fi * 3.6f, hy + 4.4f, 5.6f, 5.6f, 244, 244, 238, 256);
    }
    /* spray off the edges in a turn, from a stop, and a burst on landing */
    float carve = fabs_(v.roll) * go;
    if (carve > 0.07f && air < 0 && (s->t & 1)) spray(s, 32.0f + edge * 1.5f + (v.roll > 0 ? -7.0f : 7.0f), 58.0f, (v.roll > 0 ? -1.0f : 1.0f) * (0.6f + 1.0f * frnd()), -0.5f - 0.9f * frnd(), 14);
    if (stop > 0.05f && s->speed > 0.8f) for (int i = 0; i < 2; i++) spray(s, 20.0f + 26.0f * frnd(), 57.0f, -0.6f - 1.4f * frnd(), -0.8f - 1.2f * frnd(), 16);
    if (u >= U_LAND && !s->landed) { s->landed = 1; for (int i = 0; i < NSPRAY; i++) spray(s, 14.0f + 36.0f * frnd(), 60.0f, -1.2f + 2.4f * frnd(), -0.8f - 1.6f * frnd(), 12 + 10 * frnd()); }
    for (int i = 0; i < NSPRAY; i++) {
        if (s->spray[i].life <= 0) continue;
        s->spray[i].x += s->spray[i].vx * fx_dt; s->spray[i].y += s->spray[i].vy * fx_dt; s->spray[i].vy += 0.09f * fx_dt; s->spray[i].life -= fx_dt;
        soft_disc(rgb, s->spray[i].x, s->spray[i].y, 1.5f, 248, 250, 255, (int)(s->spray[i].life * 26.0f), 0);
    }
    /* the rim of the goggles in the corners */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float dx = ((float)x - 31.5f) / 37.0f, dy = ((float)y - 30.0f) / 36.0f, d = dx * dx * dx * dx + dy * dy * dy * dy;
            if (d > 0.62f) { int k = d > 0.9f ? 256 : (int)((d - 0.62f) * 915.0f); blend(rgb, x, y, 14, 14, 20, k); }
        }
    float dim = s->time < 0.8f ? 1.0f - s->time / 0.8f : ramp(s->still, 3.6f, 4.5f);
    if (dim > 0) { int k = (int)((1.0f - dim) * 256.0f); for (int i = 0; i < W * H * 3; i++) rgb[i] = (uint8_t)(rgb[i] * k >> 8); }
    s->time += dt; s->t++;
}
