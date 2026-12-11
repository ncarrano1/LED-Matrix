/* Four bits of Christmas slapstick, each a short story that loops: two cats and a Christmas tree, an elf
 * who whisks the football away from a reindeer, elves lifting peppermint barbells, and a can-can line.
 *
 * Like the other animation files this touches no hardware and also builds on a computer. */
#include "effects.h"
#include "effects_draw.h"
#include "effects_figures.h"
#include "effects_fur.h"

/* loose bits that fly about: snow thrown up, confetti, a puff of breath */
#define NBIT 44
typedef struct { float x, y, vx, vy, life; uint8_t kind; } bit_t;

/* every story here needs the same few things: how far through it is, a frame count, the loose bits, and
 * a few marks for things that happen once */
typedef struct { float time; uint32_t t; bit_t bit[NBIT]; uint8_t once[8]; } story_t;
typedef char story_fits[sizeof(story_t) <= FX_STATE_BYTES ? 1 : -1];
#define ST ((story_t *)fx_state())

static void story_init(void)
{
    story_t *s = ST;
    s->time = 0; s->t = 0;
    for (int i = 0; i < NBIT; i++) s->bit[i].life = 0;
    for (int i = 0; i < 8; i++) s->once[i] = 0;
}

/* true the first time it is asked after the story passes `when` */
static int once(story_t *s, int i, float when)
{
    if (s->time < when || s->once[i]) return 0;
    s->once[i] = 1;
    return 1;
}

static void bit_add(bit_t *b, float x, float y, float vx, float vy, float life, int kind)
{
    for (int i = 0; i < NBIT; i++)
        if (b[i].life <= 0) { b[i].x = x; b[i].y = y; b[i].vx = vx; b[i].vy = vy; b[i].life = life; b[i].kind = (uint8_t)kind; return; }
}

static void bits_step(bit_t *b, float gravity, float drag)
{
    for (int i = 0; i < NBIT; i++) {
        if (b[i].life <= 0) continue;
        b[i].x += b[i].vx * fx_dt; b[i].y += b[i].vy * fx_dt;
        b[i].vy += gravity * fx_dt; b[i].vx *= 1.0f - drag * fx_dt; b[i].life -= fx_dt;
    }
}

/* the picture fading to and from snow-white, which hides the story starting again */
static void whiteout(uint8_t *rgb, float k)
{
    if (k <= 0) return;
    int a = (int)(k * 256.0f);
    for (int i = 0; i < W * H; i++) {
        uint8_t *p = rgb + i * 3;
        p[0] = (uint8_t)((p[0] * (256 - a) + 214 * a) >> 8); p[1] = (uint8_t)((p[1] * (256 - a) + 226 * a) >> 8); p[2] = (uint8_t)((p[2] * (256 - a) + 246 * a) >> 8);
    }
}

/* ================================================================ the football */
#define GROUND 52.0f
#define ELF_X 39.0f
#define BALL_X 30.0f
#define BANK_X 57.0f
#define BANK_Y 55.0f
#define T_PAW 1.0f              /* the reindeer starts pawing the snow */
#define T_RUN 3.4f              /* ... sets off */
#define T_SNATCH 5.42f          /* the elf pulls the ball away */
#define T_KICK 5.62f            /* the kick meets nothing and the reindeer leaves the ground */
#define T_LAND 6.6f             /* ... and goes into the snowbank */
#define T_HEAD 9.9f             /* its head comes up out of the snow */
#define T_AGAIN 12.8f           /* the elf sets the ball up again */
#define T_FADE 15.1f
#define T_LOOP 16.0f

/* dusk over a snowy field: sky, far hills with pines, goalposts hung with a garland */
HOT static void field(uint8_t *rgb, uint32_t t)
{
    for (int x = 0; x < W; x++) {
        float ridge = 40.0f - 3.4f * vnoise((float)x * 0.085f + 3.0f) - 1.2f * vnoise((float)x * 0.33f + 9.0f);
        for (int y = 0; y < H; y++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            float fy = (float)y;
            if (fy < ridge) {
                float k = fy / 39.0f, k2 = k * k;
                int r = (int)(12 + 218 * k2 * k), g = (int)(18 + 122 * k2), b = (int)(56 + 110 * k - 46 * k2 * k);
                uint32_t h = hash2(x, y);
                if (y < 27 && h % 83 == 0) { int tw = 90 + (int)(70 * fsin((float)t * 0.08f + (float)(h >> 8 & 63))); r += tw; g += tw; b += tw; }
                p[0] = sat8(r); p[1] = sat8(g); p[2] = sat8(b);
            } else if (y < 45) {
                float k = (fy - ridge) / (45.0f - ridge);                 /* the far hills: blue snow, a little warm light on top */
                p[0] = sat8((int)(150 - 60 * k)); p[1] = sat8((int)(136 - 16 * k)); p[2] = sat8((int)(186 + 14 * k));
            } else {
                float k = (fy - 45.0f) / 18.0f, n = vnoise((float)x * 0.21f + fy * 1.7f);
                int v = (int)(n * 14.0f);
                p[0] = sat8((int)(150 + 70 * k) + v); p[1] = sat8((int)(170 + 62 * k) + v); p[2] = sat8((int)(220 + 30 * k) + v / 2);
            }
        }
    }
    static const int8_t pine[][2] = { { 2, 7 }, { 7, 5 }, { 13, 8 }, { 19, 5 }, { 24, 6 }, { 37, 5 }, { 62, 7 } };
    for (unsigned i = 0; i < sizeof pine / sizeof pine[0]; i++) {
        int px = pine[i][0], ht = pine[i][1], base = 41 - (int)(3.4f * vnoise((float)px * 0.085f + 3.0f));
        for (int k = 0; k < ht; k++) {
            int half = (k * 3 + 2) / 5;
            for (int dx = -half; dx <= half; dx++) put(rgb, px + dx, base - ht + k, 16 + (dx < 0 ? 14 : 0), 52 + (dx < 0 ? 16 : 0), 50);
        }
        put(rgb, px, base - ht, 220, 226, 244);
        put(rgb, px, base, 50, 34, 30);
    }
    /* the goal: two uprights and a crossbar, far side of the field */
    thick_line(rgb, 44.5f, 5, 44.5f, 46, 1.2f, 1.2f, 226, 196, 60, 256);
    thick_line(rgb, 61.5f, 5, 61.5f, 46, 1.2f, 1.2f, 226, 196, 60, 256);
    thick_line(rgb, 44.5f, 19.5f, 61.5f, 19.5f, 1.2f, 1.2f, 236, 206, 66, 256);
    for (int x = 45; x <= 61; x++) {
        float sag = 2.4f * bump(((float)x - 53.0f) / 9.0f);
        dab(rgb, (float)x + 0.5f, 21.2f + sag, 30, 120, 56, 256);
        if ((x & 3) == 1) dab(rgb, (float)x + 0.5f, 22.2f + sag, 230, 40, 40, 256);
    }
}

/* the snowbank at the right: a rounded heap lit from the upper left */
static void bank(uint8_t *rgb, float shake)
{
    float cx = BANK_X + shake, rx = 13.5f, ry = 15.5f;
    for (int y = 36; y < H; y++)
        for (int x = 40; x < W; x++) {
            float dx = ((float)x + 0.5f - cx) / rx, dy = ((float)y + 0.5f - BANK_Y) / ry, d2 = dx * dx + dy * dy;
            if (d2 >= 1.0f) continue;
            float lit = 0.72f - 0.34f * dx - 0.30f * dy + 0.05f * vnoise((float)x * 0.7f + (float)y * 1.3f);
            float edge = (1.0f - d2) * 5.0f;
            blend(rgb, x, y, (int)(250 * lit + 30), (int)(252 * lit + 36), (int)(244 * lit + 68), edge >= 1.0f ? 256 : (int)(edge * 256.0f));
        }
}

static void football(uint8_t *rgb, float x, float y, float ang)
{
    float c = fcos(ang), s = fsin(ang);
    thick_line(rgb, x - s * 2.3f, y - c * 2.3f, x + s * 2.3f, y + c * 2.3f, 1.6f, 1.6f, 132, 66, 32, 256);
    soft_disc(rgb, x, y, 2.3f, 156, 82, 42, 560, 0);
    dab(rgb, x - s * 1.2f, y - c * 1.2f, 244, 240, 230, 230);
    dab(rgb, x, y, 244, 240, 230, 230);
    dab(rgb, x + s * 1.2f, y + c * 1.2f, 244, 240, 230, 230);
}

static void ball_frame(uint8_t *rgb)
{
    story_t *s = ST;
    if (s->time >= T_LOOP) story_init();
    float t = s->time;

    field(rgb, s->t);

    /* ---- the reindeer */
    deer_t d;
    deer_stand(&d, 9.0f, GROUND, 1.0f, 1);
    int deer_whole = t < T_LAND, deer_peeks = t >= T_HEAD;
    float legs_out = t >= T_LAND && t < T_HEAD ? ramp(t, T_LAND, T_LAND + 0.15f) * (1.0f - ramp(t, T_HEAD - 0.7f, T_HEAD - 0.2f)) : 0;
    if (t < T_RUN) {
        float paw = t > T_PAW ? fsin((t - T_PAW) * 7.8f) : 0, on = ramp(t, T_PAW, T_PAW + 0.3f) * (1.0f - ramp(t, T_RUN - 0.3f, T_RUN));
        d.nod = 0.55f * on;
        d.hoof[3][0] += on * (1.2f + 2.4f * paw);
        d.hoof[3][1] -= on * (paw > 0 ? 0.3f : 1.6f);
        if (on > 0.5f && paw < -0.9f && (s->t & 3) == 0) bit_add(s->bit, d.x + 3.0f, GROUND - 0.5f, -0.25f - 0.3f * frnd(), -0.35f - 0.3f * frnd(), 14, 0);
        if (t > 0.3f && ((int)(t * 1.0f) & 1) == 0 && (s->t % 20) == 0) bit_add(s->bit, d.x + 10.5f, GROUND - 13.0f, 0.12f, -0.05f, 22, 1);       /* its breath */
    } else if (t < T_KICK) {
        float u = (t - T_RUN) / (T_KICK - T_RUN), dist = 15.5f * u * u;
        d.x = 9.0f + dist;
        deer_gallop(&d, dist * 0.78f + 1.0f, 0.35f + 0.65f * u);
        d.y -= fabs_(fsin(dist * 0.78f)) * 1.1f;
        d.nod = 0.35f;
        if ((s->t & 1) == 0) bit_add(s->bit, d.x - 5.0f, GROUND - 0.5f, -0.2f - 0.3f * frnd(), -0.3f - 0.4f * frnd(), 12, 0);
    } else if (t < T_LAND) {
        float u = (t - T_KICK) / (T_LAND - T_KICK);
        d.x = lerp(24.5f, BANK_X - 0.5f, u);
        d.y = lerp(GROUND - DEER_GROUND, 45.0f, u) - 100.0f * u * (1.0f - u);
        d.rot = 2.5f * smooth(u * 1.05f);
        d.hoof[1][0] = 8.6f; d.hoof[1][1] = 3.6f; d.hoof[3][0] = 8.0f; d.hoof[3][1] = 5.2f;        /* forelegs flung out in the kick */
        d.hoof[0][0] = -6.4f; d.hoof[0][1] = 7.2f; d.hoof[2][0] = -7.4f; d.hoof[2][1] = 6.2f;
        d.eyes = 2;
    }
    if (once(s, 0, T_LAND)) {
        for (int i = 0; i < 30; i++) bit_add(s->bit, BANK_X - 4.0f + 8.0f * frnd(), 41.0f + 3.0f * frnd(), -1.1f + 2.2f * frnd(), -0.5f - 1.3f * frnd(), 20 + 22 * frnd(), 0);
    }
    if (deer_whole) deer_draw(rgb, &d);
    if (legs_out > 0) {                                                  /* two legs waving out of the snow */
        float wag = fsin((t - T_LAND) * 13.0f) * 2.6f * (1.0f - ramp(t, T_LAND, T_LAND + 2.4f) * 0.75f), top = 43.0f - 14.0f * legs_out;
        for (int i = 0; i < 2; i++) {
            float bx = BANK_X - 4.5f + 5.0f * (float)i, tx = bx + (i ? -wag : wag) + (i ? 2.0f : -2.0f), jx, jy;
            joint2(bx, 44.0f, tx, top, 6.5f, 6.5f, i ? -1.0f : 1.0f, &jx, &jy);
            thick_line(rgb, bx, 44.0f, jx, jy, 2.6f, 1.9f, i ? 140 : 118, i ? 90 : 74, i ? 54 : 44, 256);
            thick_line(rgb, jx, jy, tx, top, 1.8f, 1.4f, i ? 140 : 118, i ? 90 : 74, i ? 54 : 44, 256);
            soft_disc(rgb, tx, top - 0.3f, 1.15f, 40, 28, 26, 600, 0);
        }
    }
    if (deer_peeks) {
        float up = ramp(t, T_HEAD, T_HEAD + 0.5f), shake = t > 11.5f && t < 12.5f ? fsin((t - 11.5f) * 22.0f) * 0.22f * bump((t - 12.0f) * 2.0f) : 0;
        d.face = -1; d.x = 61.5f; d.y = lerp(60.0f, 43.5f, up); d.rot = shake;
        d.snow = t < 11.8f; d.eyes = t < 11.2f ? 2 : t < 12.6f ? 1 : (int)(t * 2.0f) % 7 == 0 ? 1 : 0;
        d.nod = t > T_AGAIN + 0.6f ? 0.35f : 0;
        if (once(s, 1, 11.8f)) {
            for (int i = 0; i < 16; i++) bit_add(s->bit, 50.0f + 8.0f * frnd(), 28.0f + 4.0f * frnd(), -0.7f + 1.4f * frnd(), -0.5f * frnd(), 20 + 14 * frnd(), 0);
        }
        deer_head(rgb, &d, fcos(d.rot), fsin(d.rot));
        if (t < 11.3f && up > 0.9f)                                      /* stars going round its head */
            for (int i = 0; i < 3; i++) {
                float a = t * 5.0f + (float)i * 2.094f;
                splat(rgb, 54.0f + 6.0f * fcos(a), 26.0f + 1.6f * fsin(a), 255, 230, 90, fsin(a) > 0 ? 300 : 150);
            }
    }
    bank(rgb, t >= T_LAND && t < T_LAND + 0.3f ? fsin((t - T_LAND) * 60.0f) * 0.8f : 0);

    /* ---- the elf and the ball */
    elf_t e;
    float kneel = t < T_LAND ? 1.0f : t < T_AGAIN ? 1.0f - ramp(t, T_LAND + 0.2f, T_LAND + 0.9f) : ramp(t, T_AGAIN, T_AGAIN + 0.8f);
    float turned = ramp(t, T_LAND + 0.5f, T_LAND + 0.8f) * (1.0f - ramp(t, T_AGAIN - 0.3f, T_AGAIN));       /* looking round at the snowbank */
    float snatch = ramp(t, T_SNATCH, T_SNATCH + 0.16f) * (1.0f - ramp(t, T_AGAIN + 0.7f, T_AGAIN + 1.5f));
    float duck = ramp(t, T_KICK - 0.1f, T_KICK + 0.2f) * (1.0f - ramp(t, T_LAND, T_LAND + 0.4f));
    float giggle = ramp(t, T_LAND + 0.9f, T_LAND + 1.2f) * (1.0f - ramp(t, T_AGAIN - 0.8f, T_AGAIN - 0.3f));
    elf_stand(&e, ELF_X, GROUND, 1.15f, turned > 0.5f ? 1.0f : -1.0f, 0);
    e.drop = 2.7f * kneel + 1.2f * duck;
    e.lean = lerp(0.2f, 1.3f, kneel) * (1.0f - snatch) - 1.4f * snatch * kneel;
    e.foot[0][0] = lerp(1.0f, 2.4f, kneel); e.foot[1][0] = lerp(-0.8f, -3.4f, kneel);
    e.nod = 0.5f * duck;
    float jig = giggle * fsin(t * 26.0f) * 0.45f;
    e.y = GROUND; e.drop += jig > 0 ? jig : 0;
    e.eyes = giggle > 0.5f ? 1 : duck > 0.5f ? 2 : 0;
    e.mouth = giggle > 0.5f ? (((int)(t * 9.0f) & 1) ? ELF_OPEN : ELF_SMILE) : duck > 0.5f ? ELF_OPEN : ELF_SMILE;
    e.swing = 0.6f * duck + giggle * 0.3f * fsin(t * 26.0f);
    /* the ball: on the ground under one finger, then snatched up and tucked under the arm */
    float sx, sy, bx, by, bang;
    elf_shoulder(&e, &sx, &sy);
    float holdx = sx + e.face * (1.2f + 1.0f * giggle), holdy = sy + 6.2f;
    bx = lerp(BALL_X, holdx, snatch); by = lerp(GROUND - 3.3f, holdy, snatch) - 3.0f * snatch * (1.0f - snatch) * 4.0f * 0.5f; bang = 1.2f * snatch;
    e.hand[1][0] = (bx - (sx - 0.5f * e.face * e.s)) * e.face / e.s - 0.2f * snatch; e.hand[1][1] = (by - 3.4f * (1.0f - snatch) - (sy + 1.2f * e.s)) / e.s - 0.6f * snatch;
    if (t < T_RUN && t > 0.4f) {                                         /* come on, then */
        float w = fsin(t * 9.0f);
        e.hand[0][0] = 3.6f + 0.8f * w; e.hand[0][1] = -2.2f - 1.2f * w; e.elbow[0] = 1;
    } else if (t > T_AGAIN + 1.4f && t < T_FADE) {
        float w = fsin(t * 9.0f);
        e.hand[0][0] = 3.6f + 0.8f * w; e.hand[0][1] = -2.2f - 1.2f * w; e.elbow[0] = 1;
    } else if (giggle > 0.3f) { e.hand[0][0] = 2.6f; e.hand[0][1] = -1.2f + 0.3f * fsin(t * 26.0f); e.elbow[0] = -1; }      /* a hand to its mouth */
    elf_parts(rgb, &e, 1 | 2 | 4);
    football(rgb, bx, by, bang);
    elf_parts(rgb, &e, 8);

    /* ---- snow in the air: what was kicked up, and a little falling */
    bits_step(s->bit, 0.045f, 0.02f);
    for (int i = 0; i < NBIT; i++) {
        bit_t *b = &s->bit[i];
        if (b->life <= 0) continue;
        if (b->kind == 1) { soft_disc(rgb, b->x, b->y, 1.2f + (22.0f - b->life) * 0.08f, 230, 236, 250, (int)(b->life * 5.0f), 0); b->vy -= 0.045f * fx_dt; }
        else dab(rgb, b->x, b->y, 250, 252, 255, b->life > 8 ? 256 : (int)(b->life * 32.0f));
    }
    for (int i = 0; i < 16; i++) {
        uint32_t h = hash2(i, 911);
        float fy = (float)((s->t * (6 + (h >> 4 & 7)) + (h >> 8 & 0xFFF)) & 0xFFF) * (64.0f / 4096.0f);
        float fx = (float)(h >> 20 & 63) + 2.0f * fsin(fy * 0.2f + (float)i);
        dab(rgb, fx, fy, 236, 240, 252, 120);
    }
    whiteout(rgb, t < 0.5f ? 1.0f - t * 2.0f : t > T_FADE ? ramp(t, T_FADE, T_LOOP - 0.1f) : 0);
    s->time += fx_dt * 0.033f; s->t++;
}


/* ================================================================ the can-can */
/* Six dancers of my own drawing in Santa hats, arms linked, on a little stage: a reindeer, a snowman, a
 * penguin, an elf, a gingerbread man and a polar bear. Each is seen from the front and built from a few
 * ovals; `xs` squeezes one sideways as it turns round, and `back` leaves the face off. */
enum { D_DEER, D_SNOWMAN, D_PENGUIN, D_ELF, D_GINGER, D_BEAR };
static const uint8_t line_up[6] = { D_ELF, D_DEER, D_SNOWMAN, D_BEAR, D_PENGUIN, D_GINGER };
static const float shoulder_h[6] = { 13.0f, 12.6f, 10.4f, 12.2f, 11.6f, 14.2f };       /* above the feet */
typedef struct { float x, gy, xs, kick[2], hand[2][2], swing; int back; } dancer_t;

/* a leg from the hip: k = 0 standing, 1 kicked as high as this dancer can */
static void dance_leg(uint8_t *rgb, float hx, float hy, float side, float k, float len, float w, float reach, const uint8_t *c, const uint8_t *shoe, float shoe_r)
{
    float a = k * reach, fx = hx + side * (0.3f + len * 0.62f * fsin(a)), fy = hy + len * fcos(a);
    limb(rgb, hx, hy, fx, fy, len * 0.52f, len * 0.52f, -side, w, w * 0.85f, c[0], c[1], c[2]);
    soft_disc(rgb, fx + side * 0.5f, fy - 0.3f, shoe_r * (1.0f + 0.35f * k), shoe[0], shoe[1], shoe[2], 640, 0);
}

static void dancer(uint8_t *rgb, int kind, const dancer_t *d)
{
#define X(dx) (d->x + (dx) * xs)
    static const uint8_t dark[3] = { 38, 28, 28 };
    float xs = d->xs, gy = d->gy, ax = fabs_(xs) < 0.3f ? 0.3f : fabs_(xs);
    int back = d->back;
    float flop = (kind & 1) ? 1.0f : -1.0f;
    /* legs: what they are made of, by kind */
    static const float hip[6] = { 6.6f, 2.9f, 0, 6.6f, 6.0f, 4.7f }, leg_w[6] = { 1.8f, 1.0f, 0, 1.9f, 2.7f, 3.1f }, reach[6] = { 2.4f, 1.5f, 0, 2.4f, 2.3f, 2.0f }, shoe_r[6] = { 1.05f, 1.25f, 0, 1.25f, 1.5f, 1.7f };
    static const uint8_t leg_c[6][3] = { { 140, 90, 54 }, { 104, 70, 44 }, { 0, 0, 0 }, { 206, 46, 50 }, { 182, 114, 54 }, { 234, 236, 232 } };
    static const uint8_t shoe_c[6][3] = { { 40, 28, 26 }, { 30, 30, 38 }, { 0, 0, 0 }, { 36, 120, 60 }, { 182, 114, 54 }, { 240, 240, 234 } };
    for (int pass = 0; pass < 2; pass++) {              /* a leg on the ground goes behind the body, a kicking one in front: see the end */
        if (pass == 1) break;
        for (int i = 0; i < 2; i++) {
            float side = i ? 1.0f : -1.0f;
            if (d->kick[i] > 0.02f) continue;
            if (kind == D_PENGUIN) oval(rgb, X(side * 1.7f), gy - 0.7f, 1.7f, 0.95f, 244, 152, 30, 256);
            else dance_leg(rgb, X(side * 1.5f), gy - hip[kind], side * xs, 0, hip[kind], leg_w[kind], reach[kind], leg_c[kind], shoe_c[kind], shoe_r[kind]);
        }
    }
    float shy = gy - shoulder_h[kind];
    switch (kind) {
    case D_DEER:
        oval(rgb, X(0), gy - 10.4f, 3.3f * ax, 4.4f, 150, 98, 58, 256);
        if (!back) oval(rgb, X(0), gy - 9.8f, 2.0f * ax, 2.9f, 206, 172, 132, 256); else soft_disc(rgb, X(0), gy - 7.4f, 1.3f, 242, 234, 222, 600, 0);
        for (int i = 0; i < 2; i++) { float sd = i ? 1.0f : -1.0f; thick_line(rgb, X(sd * 2.8f), shy, d->hand[i][0], d->hand[i][1], 1.9f, 1.5f, 144, 94, 56, 256); soft_disc(rgb, d->hand[i][0], d->hand[i][1], 1.0f, 40, 28, 26, 600, 0); }
        for (int i = 0; i < 2; i++) {
            float sd = i ? 1.0f : -1.0f;
            thick_line(rgb, X(sd * 1.6f), gy - 19.2f, X(sd * 3.7f), gy - 22.8f, 0.9f, 0.7f, 228, 206, 162, 256);
            thick_line(rgb, X(sd * 2.8f), gy - 21.2f, X(sd * 5.2f), gy - 21.6f, 0.7f, 0.5f, 228, 206, 162, 256);
            thick_line(rgb, X(sd * 3.7f), gy - 22.8f, X(sd * 2.6f), gy - 24.4f, 0.7f, 0.5f, 228, 206, 162, 256);
            thick_line(rgb, X(sd * 2.5f), gy - 18.0f, X(sd * 4.5f), gy - 18.8f, 1.6f, 0.6f, 126, 80, 48, 256);
        }
        soft_disc(rgb, X(0), gy - 16.9f, 3.0f, 160, 106, 64, 700, 0);
        if (!back) {
            oval(rgb, X(0), gy - 15.7f, 1.9f * ax, 1.5f, 208, 174, 134, 256);
            soft_disc(rgb, X(0), gy - 16.2f, 0.95f, 38, 26, 24, 640, 0);
            dab(rgb, X(-1.4f), gy - 17.8f, 28, 20, 20, 256); dab(rgb, X(1.4f), gy - 17.8f, 28, 20, 20, 256);
        }
        santa_hat(rgb, X(0), gy - 19.3f, 4.8f, flop, d->swing);
        break;
    case D_SNOWMAN:
        oval(rgb, X(0.5f), gy - 6.3f, 4.1f * ax, 4.0f, 186, 198, 228, 256);
        oval(rgb, X(-0.2f), gy - 6.8f, 3.7f * ax, 3.6f, 240, 244, 252, 256);
        oval(rgb, X(0.4f), gy - 12.0f, 3.1f * ax, 3.0f, 190, 202, 230, 256);
        oval(rgb, X(-0.1f), gy - 12.4f, 2.8f * ax, 2.7f, 242, 246, 253, 256);
        for (int i = 0; i < 2; i++) { float sd = i ? 1.0f : -1.0f; thick_line(rgb, X(sd * 2.6f), shy - 2.2f, d->hand[i][0], d->hand[i][1], 1.0f, 0.8f, 112, 76, 46, 256); dab(rgb, d->hand[i][0] + sd * 0.6f, d->hand[i][1] - 0.9f, 112, 76, 46, 220); }
        soft_disc(rgb, X(0.2f), gy - 16.7f, 2.8f, 196, 206, 232, 700, 0);
        soft_disc(rgb, X(-0.1f), gy - 16.9f, 2.5f, 244, 247, 253, 700, 0);
        thick_line(rgb, X(-2.5f), gy - 14.4f, X(2.5f), gy - 14.4f, 1.5f, 1.5f, 40, 150, 76, 256);
        thick_line(rgb, X(1.5f), gy - 14.2f, X(2.5f), gy - 11.4f, 1.3f, 1.1f, 34, 130, 66, 256);
        if (!back) {
            dab(rgb, X(-1.0f), gy - 17.5f, 26, 24, 30, 256); dab(rgb, X(1.0f), gy - 17.5f, 26, 24, 30, 256);
            thick_line(rgb, X(0), gy - 16.5f, X(2.3f), gy - 16.1f, 1.1f, 0.5f, 242, 132, 30, 256);
            dab(rgb, X(0), gy - 12.9f, 30, 28, 34, 256); dab(rgb, X(0), gy - 10.9f, 30, 28, 34, 256);
        }
        santa_hat(rgb, X(0), gy - 19.1f, 4.6f, flop, d->swing);
        break;
    case D_PENGUIN:
        oval(rgb, X(0), gy - 8.0f, 3.9f * ax, 7.0f, 28, 30, 46, 256);
        if (!back) {
            oval(rgb, X(0), gy - 6.9f, 2.7f * ax, 5.2f, 244, 244, 238, 256);
            soft_disc(rgb, X(-1.25f), gy - 12.4f, 1.3f, 246, 246, 240, 640, 0); soft_disc(rgb, X(1.25f), gy - 12.4f, 1.3f, 246, 246, 240, 640, 0);
            dab(rgb, X(-1.2f), gy - 12.5f, 20, 20, 30, 256); dab(rgb, X(1.2f), gy - 12.5f, 20, 20, 30, 256);
            oval(rgb, X(0), gy - 11.0f, 1.15f, 0.85f, 246, 160, 30, 256);
        }
        for (int i = 0; i < 2; i++) { float sd = i ? 1.0f : -1.0f; thick_line(rgb, X(sd * 3.2f), shy, d->hand[i][0], d->hand[i][1], 2.1f, 1.0f, 34, 36, 54, 256); }
        santa_hat(rgb, X(0), gy - 14.6f, 5.0f, flop, d->swing);
        break;
    case D_ELF:
        oval(rgb, X(0), gy - 9.4f, 3.2f * ax, 3.7f, 44, 150, 72, 256);
        thick_line(rgb, X(-2.9f), gy - 8.2f, X(2.9f), gy - 8.2f, 1.0f, 1.0f, 44, 30, 24, 256);
        if (!back) dab(rgb, X(0), gy - 8.2f, 240, 200, 70, 256);
        for (int i = 0; i < 2; i++) { float sd = i ? 1.0f : -1.0f; thick_line(rgb, X(sd * 2.7f), shy, d->hand[i][0], d->hand[i][1], 1.9f, 1.6f, 40, 138, 66, 256); soft_disc(rgb, d->hand[i][0], d->hand[i][1], 1.1f, 238, 190, 152, 600, 0); }
        for (int i = 0; i < 2; i++) { float sd = i ? 1.0f : -1.0f; thick_line(rgb, X(sd * 2.7f), gy - 15.7f, X(sd * 4.8f), gy - 17.2f, 1.6f, 0.5f, 220, 168, 132, 256); }
        soft_disc(rgb, X(0), gy - 15.7f, 3.1f, 238, 190, 152, 700, 0);
        if (!back) {
            dab(rgb, X(-1.2f), gy - 16.2f, 30, 22, 26, 256); dab(rgb, X(1.2f), gy - 16.2f, 30, 22, 26, 256);
            dab(rgb, X(-2.0f), gy - 15.0f, 240, 130, 120, 110); dab(rgb, X(2.0f), gy - 15.0f, 240, 130, 120, 110);
            dab(rgb, X(-0.9f), gy - 14.3f, 150, 50, 46, 220); dab(rgb, X(0), gy - 14.0f, 150, 50, 46, 240); dab(rgb, X(0.9f), gy - 14.3f, 150, 50, 46, 220);
        }
        santa_hat(rgb, X(0), gy - 18.4f, 5.2f, flop, d->swing);
        break;
    case D_GINGER:
        oval(rgb, X(0), gy - 9.4f, 3.3f * ax, 4.0f, 182, 114, 54, 256);
        for (int i = 0; i < 2; i++) {
            float sd = i ? 1.0f : -1.0f, hx = d->hand[i][0], hy = d->hand[i][1];
            thick_line(rgb, X(sd * 2.8f), shy, hx, hy, 2.6f, 2.4f, 176, 108, 50, 256);
            dab(rgb, lerp(X(sd * 2.8f), hx, 0.72f), lerp(shy, hy, 0.72f) - 0.6f, 250, 248, 240, 256); dab(rgb, lerp(X(sd * 2.8f), hx, 0.72f), lerp(shy, hy, 0.72f) + 0.6f, 250, 248, 240, 256);
        }
        soft_disc(rgb, X(0), gy - 15.7f, 3.2f, 186, 118, 56, 700, 0);
        if (!back) {
            dab(rgb, X(-1.2f), gy - 16.4f, 252, 250, 244, 256); dab(rgb, X(1.2f), gy - 16.4f, 252, 250, 244, 256);
            dab(rgb, X(-1.2f), gy - 14.7f, 252, 250, 244, 230); dab(rgb, X(0), gy - 14.2f, 252, 250, 244, 256); dab(rgb, X(1.2f), gy - 14.7f, 252, 250, 244, 230);
            dab(rgb, X(0), gy - 11.0f, 226, 40, 50, 256); dab(rgb, X(0), gy - 8.8f, 50, 170, 80, 256);
        }
        santa_hat(rgb, X(0), gy - 18.6f, 5.2f, flop, d->swing);
        break;
    default:
        oval(rgb, X(0.5f), gy - 9.0f, 4.5f * ax, 6.0f, 198, 206, 224, 256);
        oval(rgb, X(-0.2f), gy - 9.5f, 4.1f * ax, 5.6f, 242, 242, 236, 256);
        if (back) soft_disc(rgb, X(0), gy - 5.2f, 1.3f, 214, 220, 232, 600, 0);
        for (int i = 0; i < 2; i++) { float sd = i ? 1.0f : -1.0f; thick_line(rgb, X(sd * 3.6f), shy, d->hand[i][0], d->hand[i][1], 2.9f, 2.5f, 232, 234, 232, 256); soft_disc(rgb, d->hand[i][0], d->hand[i][1], 1.5f, 244, 244, 238, 640, 0); }
        soft_disc(rgb, X(-2.7f), gy - 20.9f, 1.25f, 232, 234, 232, 640, 0); soft_disc(rgb, X(2.7f), gy - 20.9f, 1.25f, 232, 234, 232, 640, 0);
        soft_disc(rgb, X(0), gy - 18.1f, 3.5f, 244, 244, 238, 700, 0);
        if (!back) {
            oval(rgb, X(0), gy - 17.1f, 1.9f * ax, 1.4f, 216, 220, 228, 256);
            soft_disc(rgb, X(0), gy - 17.6f, 0.9f, 30, 26, 30, 640, 0);
            dab(rgb, X(-1.5f), gy - 19.0f, 24, 22, 28, 256); dab(rgb, X(1.5f), gy - 19.0f, 24, 22, 28, 256);
            dab(rgb, X(-1.1f), gy - 14.2f, 214, 36, 44, 256); dab(rgb, X(1.1f), gy - 14.2f, 214, 36, 44, 256); dab(rgb, X(0), gy - 14.1f, 150, 20, 30, 256);
        }
        santa_hat(rgb, X(0), gy - 21.2f, 5.8f, flop, d->swing);
        break;
    }
    for (int i = 0; i < 2; i++) {                       /* and the leg that is in the air */
        float side = i ? 1.0f : -1.0f, k = d->kick[i];
        if (k <= 0.02f) continue;
        if (kind == D_PENGUIN) oval(rgb, X(side * (1.7f + 1.6f * k)), gy - 0.7f - 3.4f * k, 1.8f, 1.0f, 244, 152, 30, 256);
        else dance_leg(rgb, X(side * 1.5f), gy - hip[kind], side * (xs < 0 ? -1.0f : 1.0f), k, hip[kind], leg_w[kind], reach[kind], leg_c[kind], shoe_c[kind], shoe_r[kind]);
        if (kind == D_BEAR && k > 0.5f) { float a = k * reach[kind]; dab(rgb, X(side * 1.5f) + side * (0.8f + hip[kind] * 0.62f * fsin(a)), gy - hip[kind] + hip[kind] * fcos(a) - 0.3f, 70, 60, 70, 200); }
    }
    (void)dark;
#undef X
}

/* the backdrop, the boards and the footlights */
HOT static void stage(uint8_t *rgb, uint32_t t)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            float fx = (float)x - 31.5f, fy = (float)y;
            if (y < 55) {
                float pool = bump(fx / 30.0f) * bump((fy - 36.0f) / 30.0f);                  /* where the spotlights fall */
                int r = (int)(20 + 62 * pool), g = (int)(16 + 34 * pool), b = (int)(52 + 84 * pool);
                uint32_t h = hash2(x, y);
                if (h % 53 == 0) { int tw = (int)(60 + 60 * fsin((float)t * 0.11f + (float)(h >> 8 & 63))); r += tw; g += tw * 3 / 4; b += tw / 3; }
                p[0] = sat8(r); p[1] = sat8(g); p[2] = sat8(b);
            } else {
                float depth = (fy - 54.0f) / 9.0f, u = fx / (0.55f + 0.45f * depth);
                int seam = ((int)(u * 0.22f + 40.0f) != (int)((u + 1.6f) * 0.22f + 40.0f));
                int v = (int)(depth * 60.0f) - (seam ? 26 : 0);
                p[0] = sat8(128 + v); p[1] = sat8(80 + v * 3 / 4); p[2] = sat8(44 + v / 2);
            }
        }
    for (int x = 6; x < 58; x++) {                       /* a garland across the back, with lights */
        float sag = 9.0f + 4.0f * bump(((float)x - 31.5f) / 27.0f) - 4.0f;
        dab(rgb, (float)x + 0.5f, sag + 0.3f * fsin((float)x * 1.3f), 28, 110, 54, 256);
        dab(rgb, (float)x + 0.5f, sag + 1.0f, 22, 86, 44, 200);
        if (x % 5 == 2) {
            static const uint8_t c[4][3] = { { 255, 70, 60 }, { 255, 210, 80 }, { 90, 200, 255 }, { 120, 255, 130 } };
            const uint8_t *q = c[(x / 5) & 3];
            int k = 150 + (int)(100 * fsin((float)t * 0.16f + (float)x));
            splat(rgb, (float)x + 0.5f, sag + 1.8f, q[0], q[1], q[2], k);
        }
    }
}

/* the red curtains, in front of everything: `open` 0 shut .. 1 drawn right back; then the footlights */
HOT static void curtains(uint8_t *rgb, float open, uint32_t t)
{
    for (int y = 0; y < 60; y++) {
        float edge = lerp(32.6f, 3.4f, open) + (1.0f + 0.8f * open) * fsin((float)y * 0.19f + open * 4.0f) * (float)y / 60.0f;
        for (int x = 0; x < W; x++) {
            float in = x < 32 ? (float)x + 0.5f : 63.5f - (float)x;        /* how far in from the nearer side */
            float drop = 5.0f + 1.9f * fabs_(fsin((float)x * 0.3927f));    /* the scalloped pelmet across the top */
            if (in >= edge && (float)y >= drop) continue;
            float fold = (float)y < drop ? 0.62f + 0.38f * fsin((float)x * 0.785f + 1.0f) : 0.56f + 0.44f * fsin((edge - in) * (1.1f + 1.3f * open) + 0.6f);
            int r = (int)(40 + 150 * fold), g = (int)(4 + 18 * fold), b = (int)(10 + 26 * fold);
            if ((float)y < drop && (float)y > drop - 1.2f) { r = 226; g = 184; b = 70; }
            else if (in > edge - 1.0f && (float)y >= drop) { r = 214; g = 172; b = 64; }
            put(rgb, x, y, r, g, b);
        }
    }
    for (int i = 0; i < 8; i++) {
        float x = 4.0f + 8.0f * (float)i;
        int k = 200 + (int)(30 * fsin((float)t * 0.3f + (float)i * 2.0f));
        soft_disc(rgb, x, 63.5f, 6.5f, 255, 190, 90, k / 5, 1);
        oval(rgb, x, 63.6f, 2.4f, 1.9f, 60, 46, 38, 256);
        soft_disc(rgb, x, 62.2f, 1.3f, 255, 236, 170, 620, 0);
    }
}

#define CAN_LOOP 20.0f
static void cancan_frame(uint8_t *rgb)
{
    story_t *s = ST;
    if (s->time >= CAN_LOOP) story_init();
    float t = s->time;
    stage(rgb, s->t);

    float turn = 6.2832f * ramp(t, 11.1f, 12.9f), jump = t > 17.2f && t < 17.9f ? fsin((t - 17.2f) * 4.488f) : 0, pose = ramp(t, 17.85f, 18.0f);
    dancer_t d[6];
    for (int i = 0; i < 6; i++) {
        float kl = 0, kr = 0, beat = 0;
        if (t >= 1.0f && t < 7.0f) {                                       /* everyone together, small kicks at first */
            float b = (t - 1.0f) * 2.0f; int n = (int)b; float k = fsin((b - (float)n) * 3.1416f);
            k *= n < 4 ? 0.5f : 1.0f; beat = k;
            if (n & 1) kr = k; else kl = k;
        } else if (t >= 7.0f && t < 11.0f) {                               /* a kick running down the line and back */
            float tb = t - 7.0f; int back = tb >= 2.0f; if (back) tb -= 2.0f;
            tb -= 0.24f * (float)(back ? 5 - i : i);
            if (tb > 0 && tb < 0.62f) { float k = fsin(tb * 5.067f); beat = k; if (back) kr = k; else kl = k; }
        } else if (t >= 13.0f && t < 17.1f) {                              /* faster */
            float b = (t - 13.0f) * 2.9f; int n = (int)b; float k = fsin((b - (float)n) * 3.1416f);
            beat = k;
            if (n & 1) kr = k; else kl = k;
        } else if (t >= 11.0f && t < 13.0f) beat = 0.4f * fabs_(fsin((t - 11.0f) * 6.2832f));
        if (pose > 0) kr = 0.8f * pose;
        int kind = line_up[i];
        float lift = kind == D_SNOWMAN ? 2.3f : kind == D_PENGUIN ? 1.6f : 1.1f;        /* the ones who cannot kick make up for it by hopping */
        d[i].x = 8.5f + 9.4f * (float)i;
        d[i].gy = 56.0f - beat * lift - jump * (5.0f + (float)(i & 1));
        d[i].xs = fcos(turn); d[i].back = d[i].xs < 0;
        d[i].kick[0] = kl; d[i].kick[1] = kr;
        d[i].swing = 0.8f * beat + 1.2f * jump;
    }
    for (int i = 0; i < 6; i++) {                                          /* hands: linked with the neighbours, or flung up at the end */
        int kind = line_up[i];
        float shy = d[i].gy - shoulder_h[kind];
        for (int sd = 0; sd < 2; sd++) {
            int j = i + (sd ? 1 : -1);
            float side = sd ? 1.0f : -1.0f, hx, hy;
            if (j < 0 || j > 5) { hx = d[i].x + side * 3.6f; hy = shy - 3.5f - 2.0f * fabs_(fsin(t * 6.0f)); }        /* the ends wave */
            else { hx = (d[i].x + d[j].x) * 0.5f; hy = (shy + d[j].gy - shoulder_h[line_up[j]]) * 0.5f + 1.2f; }
            d[i].hand[sd][0] = lerp(hx, d[i].x + side * 4.2f, pose);
            d[i].hand[sd][1] = lerp(hy, shy - 5.5f, pose);
        }
    }
    for (int i = 0; i < 6; i++) dancer(rgb, line_up[i], &d[i]);

    /* confetti at the end */
    if (t > 17.5f && t < 19.0f && (s->t & 1)) bit_add(s->bit, 4.0f + 56.0f * frnd(), 4.0f, -0.2f + 0.4f * frnd(), 0.25f + 0.3f * frnd(), 70, (int)(fx_rnd() % 5));
    if (once(s, 0, 17.6f)) for (int i = 0; i < 20; i++) bit_add(s->bit, 6.0f + 52.0f * frnd(), 4.0f + 14.0f * frnd(), -0.3f + 0.6f * frnd(), 0.2f + 0.4f * frnd(), 60, i % 5);
    bits_step(s->bit, 0.004f, 0.03f);
    for (int i = 0; i < NBIT; i++) {
        static const uint8_t c[5][3] = { { 255, 80, 80 }, { 255, 220, 80 }, { 90, 220, 120 }, { 100, 180, 255 }, { 255, 255, 255 } };
        bit_t *b = &s->bit[i];
        if (b->life <= 0) continue;
        b->vx += 0.02f * fsin((float)s->t * 0.3f + (float)i);
        dab(rgb, b->x, b->y, c[b->kind % 5][0], c[b->kind % 5][1], c[b->kind % 5][2], b->life > 10 ? 256 : (int)(b->life * 25.0f));
    }
    curtains(rgb, t < 1.0f ? ramp(t, 0.05f, 0.95f) : 1.0f - ramp(t, 19.0f, 19.9f), s->t);
    s->time += fx_dt * 0.033f; s->t++;
}

/* ================================================================ the peppermint weightlifting */
/* Elves lifting barbells whose plates are giant peppermints. A small one lifts a small bar with no trouble,
 * a middling one gets a bigger bar up with a struggle, a burly one cannot shift the biggest, and then the
 * small one comes back and holds that up in one hand. */
#define LIFT_LOOP 28.0f
#define FLOOR 51.0f

/* a peppermint seen flat on: red and white stripes swirling out from the middle, a thin green one between */
HOT static void mint(uint8_t *rgb, float cx, float cy, float R, float spin)
{
    int x0 = (int)(cx - R - 1), x1 = (int)(cx + R + 1), y0 = (int)(cy - R - 1), y1 = (int)(cy + R + 1);
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < H; y++)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < W; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, r = fsqrt(dx * dx + dy * dy) / R;
            if (r >= 1.0f) continue;
            float a = fatan2(dy, dx) + spin + r * 1.5f, w = fsin(a * 5.0f);
            float lit = 0.82f + 0.18f * (-(dx + dy) / R) - 0.25f * r * r * r;                    /* light from the upper left, darker at the rim */
            int cr = 250, cg = 248, cb = 244;
            if (w > 0.15f) { cr = 226; cg = 34; cb = 44; } else if (w < -0.88f) { cr = 60; cg = 170; cb = 90; }
            float edge = (1.0f - r) * R * 1.2f;
            blend(rgb, x, y, (int)((float)cr * lit), (int)((float)cg * lit), (int)((float)cb * lit), edge >= 1.0f ? 256 : (int)(edge * 256.0f));
        }
    splat(rgb, cx - R * 0.42f, cy - R * 0.45f, 255, 255, 255, 150);
    soft_disc(rgb, cx, cy, 1.1f, 90, 94, 108, 640, 0);
}

/* the bar and its two plates; `bend` lets the ends hang below the middle */
static void barbell(uint8_t *rgb, float cx, float cy, float L, float R, float bend, float spin)
{
    for (int i = 0; i < 8; i++) {
        float u0 = -1.0f + (float)i * 0.25f, u1 = u0 + 0.25f;
        thick_line(rgb, cx + u0 * L, cy + bend * u0 * u0, cx + u1 * L, cy + bend * u1 * u1, 1.3f, 1.3f, 196, 202, 216, 256);
    }
    mint(rgb, cx - L, cy + bend, R, spin);
    mint(rgb, cx + L, cy + bend, R, -spin + 0.7f);
}

typedef struct {
    float x, s, bulk;           /* where he stands; size; build */
    float squat;                /* 0 upright .. 1 right down */
    float bar_x, bar_y;         /* the middle of the bar */
    float flush, shake, droop;  /* red in the face; trembling; head hung */
    int hands;                  /* 0 arms down, 1 one hand on the bar, 2 both */
    uint8_t mouth, eyes, look;  /* look: outfit */
} lifter_t;

/* an elf seen from the front */
static void lifter(uint8_t *rgb, const lifter_t *l, uint32_t t, float walk)
{
    static const uint8_t tunic[3][3] = { { 44, 150, 72 }, { 40, 128, 170 }, { 200, 44, 48 } }, cap[3][3] = { { 204, 36, 42 }, { 226, 170, 44 }, { 40, 144, 70 } };
    const uint8_t *tu = tunic[l->look], *cp = cap[l->look];
    float s = l->s, b = l->bulk, jit = l->shake * fsin((float)t * 2.9f) * 0.6f;
    float x = l->x + jit, hipy = FLOOR - 5.6f * s * (1.0f - 0.52f * l->squat), shy = hipy - 5.3f * s, cy = shy - 2.7f * s + l->droop * 1.6f * s;
    int sr = (int)lerp(238, 226, l->flush), sg = (int)lerp(190, 70, l->flush), sb = (int)lerp(152, 80, l->flush);
    for (int i = 0; i < 2; i++) {                                           /* legs: knees out as he squats */
        float sd = i ? 1.0f : -1.0f, step = walk > 0 ? fsin(walk * 9.0f + (float)i * 3.14f) : 0;
        float fx = x + sd * (2.0f + 1.6f * l->squat) * b * s, fy = FLOOR - 0.8f * s - (step > 0 ? step * 1.6f : 0), jx, jy;
        joint2(x + sd * 1.5f * b * s, hipy, fx, fy, 3.0f * s, 3.0f * s, -sd, &jx, &jy);
        thick_line(rgb, x + sd * 1.5f * b * s, hipy, jx, jy, 2.5f * s * b, 2.0f * s * b, tu[0] * 5 >> 3, tu[1] * 5 >> 3, tu[2] * 5 >> 3, 256);
        thick_line(rgb, jx, jy, fx, fy, 1.9f * s * b, 1.6f * s, 240, 240, 234, 256);
        soft_disc(rgb, jx + (fx - jx) * 0.5f, jy + (fy - jy) * 0.5f, 0.9f * s, 214, 40, 44, 330, 0);
        thick_line(rgb, fx - sd * 0.4f, fy + 0.4f * s, fx + sd * 1.8f * s, fy + 0.4f * s, 1.8f * s, 1.3f * s, 84, 50, 34, 256);
    }
    oval(rgb, x, (hipy + shy) * 0.5f + 0.6f * s, 3.3f * b * s, 3.5f * s, tu[0], tu[1], tu[2], 256);                 /* tunic and belt */
    thick_line(rgb, x - 2.9f * b * s, hipy - 1.0f * s, x + 2.9f * b * s, hipy - 1.0f * s, 1.0f, 1.0f, 44, 30, 24, 256);
    dab(rgb, x, hipy - 1.0f * s, 240, 200, 70, 256);
    /* head: ears, face, and the cap standing up with its tip flopped over */
    float px = x + 0.6f * s, py = cy - 6.4f * s;
    thick_line(rgb, x, cy - 2.6f * s, px, py, 4.6f * s, 1.8f * s, cp[0], cp[1], cp[2], 256);
    thick_line(rgb, px, py, px + 2.6f * s, py + 1.2f * s + jit, 1.6f * s, 0.9f * s, cp[0] * 3 >> 2, cp[1] * 3 >> 2, cp[2] * 3 >> 2, 256);
    soft_disc(rgb, px + 2.8f * s, py + 1.7f * s + jit, 1.0f * s, 250, 224, 96, 560, 0);
    for (int i = 0; i < 2; i++) { float sd = i ? 1.0f : -1.0f; thick_line(rgb, x + sd * 2.6f * s, cy + 0.1f * s, x + sd * 4.7f * s, cy - 1.5f * s, 1.6f * s, 0.5f * s, sr - 18, sg - 22 < 0 ? 0 : sg - 22, sb - 20, 256); }
    soft_disc(rgb, x, cy, 3.1f * s, sr, sg, sb, 700, 0);
    thick_line(rgb, x - 2.7f * s, cy - 1.9f * s, x + 2.7f * s, cy - 1.9f * s, 1.3f * s, 1.3f * s, sat8(cp[0] + 60), sat8(cp[1] + 60), sat8(cp[2] + 60), 256);
    float ey = cy - 0.4f * s, my = cy + 1.7f * s;
    for (int i = 0; i < 2; i++) {
        float ex = x + (i ? 1.25f : -1.25f) * s;
        if (l->eyes == 1) { dab(rgb, ex - 0.4f, ey + (i ? -0.3f : 0.2f), 40, 26, 22, 240); dab(rgb, ex + 0.4f, ey + (i ? 0.2f : -0.3f), 40, 26, 22, 240); }      /* screwed shut */
        else soft_disc(rgb, ex, ey, (l->eyes == 2 ? 0.9f : 0.7f) * s, 30, 22, 26, 640, 0);
        dab(rgb, x + (i ? 2.0f : -2.0f) * s, cy + 1.0f * s, 240, 120, 110, 100 + (int)(l->flush * 100));
    }
    if (l->mouth == ELF_SMILE) { dab(rgb, x - 0.9f * s, my - 0.2f, 150, 50, 46, 220); dab(rgb, x, my + 0.2f, 150, 50, 46, 240); dab(rgb, x + 0.9f * s, my - 0.2f, 150, 50, 46, 220); }
    else if (l->mouth == ELF_OPEN) soft_disc(rgb, x, my, 1.0f * s, 96, 26, 30, 640, 0);
    else if (l->mouth == ELF_GRIT) { thick_line(rgb, x - 1.1f * s, my, x + 1.1f * s, my, 1.0f, 1.0f, 252, 252, 246, 256); }
    else dab(rgb, x, my, 150, 60, 50, 200);
    /* arms, last, so the hands close over the bar */
    for (int i = 0; i < 2; i++) {
        float sd = i ? 1.0f : -1.0f, ax = x + sd * 2.9f * b * s, ay = shy + 1.0f * s, hx, hy, jx, jy;
        int on = l->hands == 2 || (l->hands == 1 && i == 1);
        if (on) { hx = l->bar_x + sd * (l->hands == 1 ? 0.0f : 4.3f * b * s) + jit; hy = l->bar_y; }
        else if (l->hands == 1) { hx = x + sd * 3.4f * b * s; hy = hipy - 0.6f * s; }                                 /* the other hand on his hip */
        else { hx = ax + sd * 0.8f * s; hy = ay + 5.0f * s + (walk > 0 ? fsin(walk * 9.0f + (float)i * 3.14f) : 0); }
        joint2(ax, ay, hx, hy, 2.9f * s, 2.9f * s, hy < ay ? sd : -sd, &jx, &jy);
        thick_line(rgb, ax, ay, jx, jy, 2.2f * s * b, 1.9f * s * b, tu[0] * 7 >> 3, tu[1] * 7 >> 3, tu[2] * 7 >> 3, 256);
        thick_line(rgb, jx, jy, hx, hy, 1.9f * s * b, 1.6f * s, tu[0] * 7 >> 3, tu[1] * 7 >> 3, tu[2] * 7 >> 3, 256);
        soft_disc(rgb, hx, hy, 1.3f * s, sr, sg, sb, 600, 0);
    }
}

/* 3 x 5 figures for the board */
static void figure(uint8_t *rgb, int x, int y, int n, int r, int g, int b)
{
    static const uint16_t font[10] = { 075557, 026222, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717 };
    for (int i = 0; i < 15; i++) if (font[n] >> (14 - i) & 1) put(rgb, x + i % 3, y + i / 3, r, g, b);
}

HOT static void lift_hall(uint8_t *rgb, uint32_t t, int weight, const int8_t *lamp, float cheer)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            float fx = (float)x - 31.5f, fy = (float)y;
            if (y < 52) {
                float pool = bump(fx / 34.0f) * bump((fy - 40.0f) / 40.0f);
                p[0] = sat8((int)(14 + 40 * pool)); p[1] = sat8((int)(34 + 56 * pool)); p[2] = sat8((int)(40 + 50 * pool));
            } else if (y < 56) {
                int v = (y - 52) * -14 + ((x + 2) % 9 == 0 ? -16 : 0);
                p[0] = sat8(170 + v); p[1] = sat8(118 + v); p[2] = sat8(66 + v);
            } else { p[0] = 16; p[1] = 20; p[2] = 30; }
        }
    for (int x = 1; x < 63; x++) {                       /* bunting */
        float sag = 16.0f + 4.5f * bump(((float)x - 31.5f) / 32.0f) - 4.5f + 2.0f;
        dab(rgb, (float)x + 0.5f, sag, 200, 200, 190, 160);
        int k = x % 6;
        if (k < 5) {
            static const uint8_t c[3][3] = { { 214, 44, 50 }, { 240, 240, 232 }, { 44, 160, 80 } };
            const uint8_t *q = c[(x / 6) % 3];
            int deep = k == 2 ? 4 : (k == 1 || k == 3) ? 3 : 1;
            for (int d = 1; d <= deep; d++) blend(rgb, x, (int)(sag + 0.5f) + d, q[0], q[1], q[2], 230);
        }
    }
    /* the board: the weight on the bar and the three judges' lamps */
    for (int y = 2; y < 10; y++) for (int x = 2; x < 17; x++) put(rgb, x, y, 10, 12, 16);
    int v = weight, col = 13;
    do { figure(rgb, col, 3, v % 10, 255, 190, 60); v /= 10; col -= 4; } while (v);
    for (int y = 2; y < 10; y++) for (int x = 42; x < 62; x++) put(rgb, x, y, 10, 12, 16);
    for (int i = 0; i < 3; i++) {
        float lx = 45.5f + 6.5f * (float)i;
        if (lamp[i] > 0) { soft_disc(rgb, lx, 6.0f, 2.3f, 250, 250, 240, 700, 0); soft_disc(rgb, lx, 6.0f, 5.0f, 200, 200, 190, 60, 1); }
        else if (lamp[i] < 0) { soft_disc(rgb, lx, 6.0f, 2.3f, 250, 40, 40, 700, 0); soft_disc(rgb, lx, 6.0f, 5.0f, 220, 30, 30, 70, 1); }
        else soft_disc(rgb, lx, 6.0f, 2.3f, 44, 46, 54, 700, 0);
    }
    (void)t; (void)cheer;
}

/* the crowd along the bottom, in front of everything: heads in pointed caps, arms up when they cheer */
static void crowd(uint8_t *rgb, uint32_t t, float cheer)
{
    for (int i = 0; i < 9; i++) {
        uint32_t h = hash2(i, 31);
        float x = 3.5f + 7.1f * (float)i + (float)(h & 3) - 1.5f, bob = cheer > 0 ? fabs_(fsin((float)t * 0.42f + (float)i * 1.9f)) * 2.4f * cheer : cheer * 1.5f;
        float y = 62.5f - bob + (float)(h >> 2 & 1);
        static const uint8_t c[3][3] = { { 150, 30, 36 }, { 30, 110, 54 }, { 34, 90, 130 } };
        const uint8_t *q = c[h >> 4 & 3 ? (h >> 4) % 3 : 0];
        if (cheer > 0.3f) {
            thick_line(rgb, x - 2.0f, y + 1.0f, x - 3.2f, y - 3.6f - bob * 0.5f, 1.2f, 1.0f, 150, 116, 96, 256);
            thick_line(rgb, x + 2.0f, y + 1.0f, x + 3.2f, y - 3.6f - bob * 0.5f, 1.2f, 1.0f, 150, 116, 96, 256);
        }
        thick_line(rgb, x, y - 2.0f, x + ((h >> 6 & 1) ? 1.5f : -1.5f), y - 6.4f, 4.0f, 0.8f, q[0], q[1], q[2], 256);
        soft_disc(rgb, x, y, 2.7f, 170, 132, 108, 700, 0);
        thick_line(rgb, x - 2.4f, y - 1.9f, x + 2.4f, y - 1.9f, 1.2f, 1.2f, sat8(q[0] + 50), sat8(q[1] + 50), sat8(q[2] + 50), 256);
    }
}

static void weights_frame(uint8_t *rgb)
{
    story_t *s = ST;
    if (s->time >= LIFT_LOOP) story_init();
    float t = s->time;
    static const float size[4] = { 0.92f, 1.04f, 1.2f, 0.92f }, bulk[4] = { 0.9f, 1.1f, 1.5f, 0.9f }, R[4] = { 3.6f, 5.6f, 8.2f, 8.2f }, L[4] = { 10.5f, 12.5f, 15.5f, 15.5f };
    static const float begin[5] = { 0.0f, 6.0f, 14.0f, 21.0f, 28.0f };
    static const int16_t kilos[4] = { 25, 100, 500, 500 };
    int n = t < begin[1] ? 0 : t < begin[2] ? 1 : t < begin[3] ? 2 : 3;
    float u = t - begin[n];                                                   /* seconds into this attempt */
    lifter_t l = { 32.0f, size[n], bulk[n], 0, 32.0f, FLOOR - R[n], 0, 0, 0, 0, ELF_SMILE, 0, (uint8_t)(n == 3 ? 0 : n) };
    float shy = FLOOR - 10.9f * l.s, chest = shy + 1.4f * l.s, over = shy - 5.0f * l.s, floor_y = FLOOR - R[n];
    float bend = 0, spin = 0, walk = 0, cheer = 0;
    int8_t lamp[3] = { 0, 0, 0 };
    if (n == 0) {
        float in = ramp(u, 0.0f, 1.0f), out = ramp(u, 4.7f, 5.8f);
        l.x = lerp(-9.0f, 32.0f, in) + 46.0f * out; l.bar_x = l.x; spin = l.x * 0.25f; walk = in < 1 || out > 0 ? u : 0;
        float up = ramp(u, 1.6f, 2.2f) * (1.0f - ramp(u, 4.2f, 4.45f));
        l.squat = ramp(u, 1.0f, 1.5f) * (1.0f - up) * (1.0f - out);
        l.bar_y = lerp(floor_y, over, up) - (up > 0.99f ? fabs_(fsin(u * 8.0f)) * 1.2f : 0);
        l.hands = u > 1.3f && u < 4.6f ? 2 : 0;
        l.eyes = up > 0.9f && (int)(u * 3.0f) % 3 == 0 ? 1 : 0;
        for (int i = 0; i < 3; i++) lamp[i] = u > 2.7f + 0.2f * (float)i && u < 5.6f;
        cheer = ramp(u, 2.4f, 2.8f) * (1.0f - ramp(u, 4.6f, 5.4f));
    } else if (n == 1) {
        float in = ramp(u, 0.0f, 1.0f), out = ramp(u, 7.0f, 8.0f);
        l.x = lerp(-11.0f, 32.0f, in) + 50.0f * out; l.bar_x = l.x; spin = l.x * 0.18f; walk = in < 1 || out > 0 ? u : 0;
        float clean = ramp(u, 1.6f, 3.0f), press = ramp(u, 3.8f, 5.6f), down = ramp(u, 6.6f, 6.85f);
        l.squat = ramp(u, 1.0f, 1.5f) * (1.0f - clean) * (1.0f - out) + 0.35f * bump((u - 3.7f) * 2.5f);
        l.bar_y = lerp(lerp(lerp(floor_y, chest, clean), over, press), floor_y, down);
        l.hands = u > 1.3f && u < 6.95f ? 2 : 0;
        l.flush = ramp(u, 1.8f, 5.0f) * (1.0f - ramp(u, 5.7f, 6.6f));
        l.shake = (clean > 0 && press < 1) ? 0.5f + 0.9f * press * (1.0f - press) * 4.0f : 0;
        l.mouth = press >= 1 ? ELF_SMILE : clean > 0 ? ELF_GRIT : ELF_SHUT; l.eyes = clean > 0.1f && press < 1 ? 1 : 0;
        if (u > 3.0f && u < 5.5f && (s->t % 9) == 0) bit_add(s->bit, l.x + (frnd() < 0.5f ? -4.0f : 4.0f), shy - 5.0f, -0.1f + 0.2f * frnd(), 0.12f, 16, 2);        /* sweat */
        for (int i = 0; i < 3; i++) lamp[i] = u > 5.8f + 0.2f * (float)i && u < 7.8f;
        cheer = ramp(u, 5.6f, 5.9f) * (1.0f - ramp(u, 6.9f, 7.6f));
    } else if (n == 2) {
        float in = ramp(u, 0.0f, 1.1f), out = ramp(u, 5.9f, 7.0f);
        l.x = lerp(-18.0f, 32.0f, in) + 50.0f * out; l.bar_x = lerp(-18.0f, 32.0f, in); spin = l.bar_x * 0.12f; walk = in < 1 || out > 0 ? u : 0;
        float heave = ramp(u, 2.0f, 3.2f) * (1.0f - ramp(u, 4.9f, 5.0f)), strain = ramp(u, 2.0f, 4.8f);
        l.squat = ramp(u, 1.5f, 2.0f) * (1.0f - out) * (1.0f - 0.25f * heave);
        bend = 2.6f * heave; l.bar_y = floor_y - bend;
        l.hands = u > 1.8f && u < 5.3f ? 2 : 0;
        l.flush = strain * (1.0f - ramp(u, 5.2f, 6.4f)) * 1.15f; if (l.flush > 1) l.flush = 1;
        l.shake = heave * (0.6f + 1.2f * strain);
        l.mouth = heave > 0.05f ? ELF_GRIT : u > 5.0f ? ELF_OPEN : ELF_SHUT; l.eyes = heave > 0.05f ? 1 : 0;
        l.droop = ramp(u, 5.0f, 5.5f);
        if (u > 1.2f && u < 1.5f && (s->t & 1)) bit_add(s->bit, l.x - 3.0f + 6.0f * frnd(), shy + 4.0f, -0.2f + 0.4f * frnd(), -0.25f, 18, 1);                  /* chalk */
        if (u > 3.4f && u < 4.9f && (s->t % 3) == 0) bit_add(s->bit, l.x + (frnd() < 0.5f ? -5.5f : 5.5f) * l.s, shy - 2.6f * l.s, (frnd() - 0.5f) * 0.4f, -0.3f, 16, 1);   /* steam from his ears */
        for (int i = 0; i < 3; i++) lamp[i] = u > 5.1f + 0.2f * (float)i ? -1 : 0;
        cheer = -ramp(u, 5.0f, 5.4f);
    } else {
        float in = ramp(u, 0.0f, 1.2f);
        l.x = lerp(-8.0f, 27.0f, in); l.bar_x = 32.0f; walk = in < 1 ? u : 0;
        float up = ramp(u, 2.3f, 2.9f);
        l.squat = ramp(u, 1.6f, 2.1f) * (1.0f - up);
        l.bar_y = lerp(floor_y, over - 2.0f, up) - (up > 0.99f ? fabs_(fsin(u * 7.0f)) * 1.5f : 0);
        l.x = lerp(l.x, 32.0f, ramp(u, 1.4f, 2.0f));
        l.hands = u > 2.0f ? 1 : 0;
        spin = up > 0.99f ? (u - 2.9f) * 3.0f : 0;
        l.eyes = up > 0.9f && (int)(u * 2.0f) % 3 == 0 ? 1 : 0;
        for (int i = 0; i < 3; i++) lamp[i] = u > 3.1f && ((int)(u * 5.0f) + i) % 2;
        cheer = ramp(u, 2.9f, 3.2f);
        if (u > 3.0f && u < 6.2f && (s->t & 1)) bit_add(s->bit, 3.0f + 58.0f * frnd(), 11.0f, -0.2f + 0.4f * frnd(), 0.3f + 0.3f * frnd(), 60, 3 + (int)(fx_rnd() % 4));
    }

    lift_hall(rgb, s->t, kilos[n], lamp, cheer);
    /* the bar goes behind him when he has let go of it for good, and whenever the small one comes back for it */
    int bar_first = n == 3 || (n == 2 && l.hands == 0 && u > 5.0f);
    if (bar_first) barbell(rgb, n == 3 ? l.bar_x : 32.0f, n == 3 ? l.bar_y : floor_y, L[n], R[n], 0, spin);
    if (bar_first || l.hands == 0) lifter(rgb, &l, s->t, walk);
    if (!bar_first) barbell(rgb, l.bar_x, l.bar_y, L[n], R[n], bend, spin);
    if (!bar_first && l.hands) lifter(rgb, &l, s->t, walk);

    bits_step(s->bit, 0.0f, 0.02f);
    for (int i = 0; i < NBIT; i++) {
        static const uint8_t c[4][3] = { { 255, 80, 80 }, { 255, 220, 80 }, { 90, 220, 120 }, { 255, 255, 255 } };
        bit_t *b = &s->bit[i];
        if (b->life <= 0) continue;
        if (b->kind == 1) soft_disc(rgb, b->x, b->y, 1.2f + (18.0f - b->life) * 0.1f, 236, 240, 248, (int)(b->life * 7.0f), 0);
        else if (b->kind == 2) { b->vy += 0.02f * fx_dt; dab(rgb, b->x, b->y, 150, 210, 255, 220); }
        else { b->vx += 0.02f * fsin((float)s->t * 0.3f + (float)i); dab(rgb, b->x, b->y, c[(b->kind - 3) & 3][0], c[(b->kind - 3) & 3][1], c[(b->kind - 3) & 3][2], b->life > 10 ? 256 : (int)(b->life * 25.0f)); }
    }
    crowd(rgb, s->t, cheer);
    float dim = t < 0.5f ? 1.0f - t * 2.0f : ramp(t, LIFT_LOOP - 0.9f, LIFT_LOOP - 0.1f);
    if (dim > 0) { int k = (int)((1.0f - dim) * 256.0f); for (int i = 0; i < W * H * 3; i++) rgb[i] = (uint8_t)(rgb[i] * k >> 8); }
    s->time += fx_dt * 0.033f; s->t++;
}

/* ================================================================ two cats and a Christmas tree */
/* Two tuxedo cats, one slim and one round, sit and watch the tree. The slim one springs into it, then the
 * round one; the tree rocks, leans and comes down; and the two of them look out of the branches, very
 * pleased with themselves. Their fur is the fur of the cat who watches the toy train (effects_fur.h). */
#define CAT_LOOP 26.0f
#define ROOM_FLOOR 54.0f
#define TREE_X 15.0f
#define TREE_H 41.0f
#define T_SPRING1 5.0f          /* the slim cat leaves the ground */
#define T_SPRING2 9.0f          /* the round one */
#define T_FALL 12.6f            /* the tree starts to go */
#define T_HIT 14.1f             /* ... and lands */
#define T_POP1 17.0f            /* a head comes up out of the branches */
#define T_POP2 18.2f

typedef struct { story_t s; uint8_t zb[W * H]; float sway, swayv; } cats_t;
typedef char cats_fit[sizeof(cats_t) <= FX_STATE_BYTES ? 1 : -1];
#define CT ((cats_t *)fx_state())
typedef struct { float c, s, lift, sway; } lean_t;                           /* how the tree stands at this moment */

/* where a point of the tree, u to the side of the trunk and v up it, falls on the picture */
static void tree_pt(const lean_t *l, float u, float v, float *x, float *y)
{
    float k = v / TREE_H;
    u += l->sway * 7.0f * k * k;
    *x = TREE_X + u * l->c + v * l->s;
    *y = ROOM_FLOOR - v * l->c + u * l->s - l->lift;
}

HOT static void room(uint8_t *rgb)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            float glow_ = bump(((float)x - 30.0f) / 46.0f) * bump(((float)y - 30.0f) / 50.0f);
            if (y < 45) { int v = (x % 8 < 4 ? 6 : 0) + (int)(34.0f * glow_); p[0] = sat8(96 + v); p[1] = sat8(64 + v * 3 / 4); p[2] = sat8(60 + v / 2); }
            else if (y < 53) { int v = (y == 45 ? 34 : 0) + (x % 13 == 0 ? -14 : 0) + (int)(20.0f * glow_); p[0] = sat8(86 + v); p[1] = sat8(54 + v * 3 / 4); p[2] = sat8(40 + v / 2); }
            else { int v = ((x + (y & 1) * 6) % 12 == 0 ? -16 : 0) + (y - 53) * 4; p[0] = sat8(146 + v); p[1] = sat8(102 + v * 3 / 4); p[2] = sat8(62 + v / 2); }
        }
    for (int y = 9; y <= 21; y++)                                            /* a picture on the wall: hills under a moon */
        for (int x = 43; x <= 58; x++) {
            int frame = y == 9 || y == 21 || x == 43 || x == 58, hill = y > 16 + (int)(2.0f * fsin((float)x * 0.5f));
            put(rgb, x, y, frame ? 206 : hill ? 226 : 30, frame ? 166 : hill ? 232 : 40, frame ? 70 : hill ? 246 : 86);
        }
    soft_disc(rgb, 54.0f, 12.5f, 1.4f, 250, 244, 210, 640, 0);
    oval(rgb, 42.0f, 59.5f, 21.0f, 4.0f, 44, 54, 110, 256);                  /* a rug */
    oval(rgb, 42.0f, 59.5f, 17.5f, 2.8f, 60, 74, 140, 256);
}

/* the tree, as it stands, rocks or lies: each pixel asks what part of the tree, if any, is there */
HOT static void tree(uint8_t *rgb, const lean_t *l, uint32_t t, int shed, int star)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float dx = (float)x + 0.5f - TREE_X, dy = (float)y + 0.5f + l->lift - ROOM_FLOOR;
            float v = dx * l->s - dy * l->c, k = v / TREE_H, u = dx * l->c + dy * l->s - l->sway * 7.0f * k * k, au = fabs_(u);
            if (v < -0.5f || v > TREE_H) continue;
            if (v < 4.0f) { if (au < 3.3f - (4.0f - v) * 0.2f) put(rgb, x, y, v > 3.0f ? 226 : 178 - (int)(au * 14.0f), v > 3.0f ? 60 : 30, v > 3.0f ? 64 : 38); continue; }
            float f = (v - 6.0f) / 7.0f - (float)(int)((v - 6.0f) / 7.0f);                                  /* how far up its tier of branches */
            float half = v < 6.0f ? 0 : (TREE_H - v) * 0.30f + 1.6f + 2.4f * (1.0f - f) + 0.8f * (float)(hash2((int)(v * 1.5f), (int)(u > 0)) & 3) * 0.33f;
            if (au < half) {
                float in = au / half, n = (float)(hash2((int)(u * 1.7f + 99.0f), (int)(v * 1.7f)) & 15) * (1.0f / 15.0f);
                float lit = 0.55f + 0.45f * (1.0f - f) - 0.25f * (1.0f - in) + 0.18f * n - (u > 0 ? 0.10f : 0.0f);
                put(rgb, x, y, (int)(26.0f * lit), (int)(128.0f * lit) + 14, (int)(58.0f * lit));
            } else if (v < 7.0f && au < 1.3f) put(rgb, x, y, 96, 62, 36);
        }
    static const int8_t bauble[11][2] = { { -7, 9 }, { 3, 10 }, { 9, 11 }, { -2, 15 }, { 6, 17 }, { -7, 19 }, { 1, 22 }, { -4, 25 }, { 4, 27 }, { 0, 31 }, { -2, 36 } };
    static const uint8_t col[5][3] = { { 226, 36, 44 }, { 246, 200, 60 }, { 60, 120, 240 }, { 220, 224, 236 }, { 220, 60, 180 } };
    for (int i = 0; i < 11; i++) {
        if (shed && (i & 1) == 0) continue;                                 /* those have come off and rolled away */
        float bx, by;
        tree_pt(l, (float)bauble[i][0] + l->sway * 2.0f * fsin((float)t * 0.5f + (float)i), (float)bauble[i][1], &bx, &by);
        soft_disc(rgb, bx, by, 1.6f, col[i % 5][0], col[i % 5][1], col[i % 5][2], 640, 0);
        dab(rgb, bx - 0.5f, by - 0.6f, 255, 255, 255, 170);
    }
    for (int i = 0; i < 14; i++) {                                          /* fairy lights */
        uint32_t h = hash2(i, 613);
        float v = 8.0f + (float)(h % 30), u = ((float)(h >> 8 & 255) / 127.5f - 1.0f) * ((TREE_H - v) * 0.30f + 1.0f), lx, ly;
        tree_pt(l, u, v, &lx, &ly);
        int tw = 150 + (int)(105 * fsin((float)t * 0.17f + (float)i * 2.1f));
        splat(rgb, lx, ly, i & 1 ? 255 : 255, i & 2 ? 230 : 150, i & 1 ? 120 : 60, tw);
    }
    if (star) {
        float sx, sy;
        tree_pt(l, 0, TREE_H + 1.5f, &sx, &sy);
        soft_disc(rgb, sx, sy, 2.3f, 255, 226, 80, 640, 0);
        for (int k = 0; k < 4; k++) { float a = 0.785f + 1.571f * (float)k; dab(rgb, sx + 2.4f * fcos(a), sy + 2.4f * fsin(a), 255, 236, 120, 230); }
        dab(rgb, sx, sy - 3.0f, 255, 236, 120, 256); dab(rgb, sx, sy + 3.0f, 255, 236, 120, 256); dab(rgb, sx - 3.0f, sy, 255, 236, 120, 256); dab(rgb, sx + 3.0f, sy, 255, 236, 120, 256);
        soft_disc(rgb, sx, sy, 5.0f, 255, 220, 100, 50, 1);
    }
}

static void cat_ears(uint8_t *rgb, float hx, float hy, float sc, float twitch)
{
    thick_line(rgb, hx - 1.9f * sc, hy - 2.0f * sc, hx - 2.7f * sc + twitch, hy - 5.2f * sc, 2.6f * sc, 0.4f, 16, 16, 21, 256);
    thick_line(rgb, hx + 1.4f * sc, hy - 2.2f * sc, hx + 2.0f * sc, hy - 5.3f * sc, 2.6f * sc, 0.4f, 16, 16, 21, 256);
    dab(rgb, hx - 2.2f * sc + twitch * 0.5f, hy - 3.4f * sc, 200, 120, 130, 170); dab(rgb, hx + 1.6f * sc, hy - 3.5f * sc, 200, 120, 130, 170);
}

/* A cat sitting on (x, y), facing left. fat: 0 the slim one, 1 the round one. crouch: gathered to spring.
 * wig: the shuffle of the haunches before it goes. look: where its eyes are turned. tail: how its tail is held. */
static void cat_sits(uint8_t *rgb, uint8_t *zb, int zq, float x, float y, float fat, float crouch, float wig, float lookx, float looky, float wide, float tail, float blink)
{
    catctx k = { rgb, zb, x, y, 1.0f, zq, 120 };
#define F(a, b) lerp((a), (b), fat)
    float sway = wig * 0.9f, hu = F(-3.2f, -3.8f) - 2.6f * crouch, hv = F(14.4f, 13.6f) - 4.6f * crouch, hr = F(3.5f, 4.0f);
    /* behind everything: the tail, curling up behind and flicking at the tip */
    float tx0 = x + F(5.2f, 7.6f), ty0 = y - 2.2f, tx1 = tx0 + 3.2f, ty1 = y - 5.0f - 2.0f * crouch, tx2 = tx1 - 1.0f + 2.4f * tail, ty2 = ty1 - 4.6f;
    thick_line(rgb, tx0 - 2.0f, ty0, tx1, ty1, 2.4f, 2.0f, 15, 15, 20, 256);
    thick_line(rgb, tx1, ty1, tx2, ty2, 2.0f, 1.5f, 15, 15, 20, 256);
    cat_ears(rgb, x + hu, y - hv, F(1.0f, 1.1f), 0);
    fur(&k, hu - F(1.8f, 2.0f), hv - 1.1f, F(1.7f, 1.9f), F(1.25f, 1.4f), 0, 1, 0.5f);                                      /* white muzzle */
    fur(&k, F(-3.5f, -4.7f) - 1.8f * crouch, F(8.4f, 7.4f) - 3.2f * crouch, F(1.9f, 2.5f), F(3.5f, 4.0f) * (1.0f - 0.4f * crouch), 1, 1, 0.5f);      /* white shirt front */
    fur(&k, hu, hv, hr, F(3.1f, 3.4f), 2, 0, 0.35f);                                                                         /* head */
    for (int i = 0; i < 2; i++) {                                                                                             /* forelegs, in white socks */
        float lu = F(-3.7f, -5.1f) + (float)i * F(1.5f, 1.9f) - 2.4f * crouch, len = F(3.4f, 2.8f) * (1.0f - 0.45f * crouch);
        fur(&k, lu - 0.2f, 0.9f, F(1.3f, 1.5f), 0.9f, 2 + i, 1, 0.4f);
        fur(&k, lu, len, F(1.05f, 1.25f), len, 3 + i, 0, 0.4f);
    }
    fur(&k, F(-0.6f, -0.4f) + sway * 0.4f, 0.8f, F(1.8f, 2.1f), 0.85f, 3, 1, 0.4f);                                           /* a white hind foot */
    fur(&k, F(-1.4f, -1.6f) - 1.6f * crouch, F(7.4f, 6.6f) - 2.8f * crouch, F(3.3f, 5.0f), F(5.2f, 5.8f) * (1.0f - 0.35f * crouch), 5, 0, 0.35f);     /* chest and belly */
    fur(&k, F(1.6f, 2.4f) + sway, F(4.0f, 4.6f) + 0.9f * crouch, F(4.4f, 6.2f), F(4.0f, 4.6f), 5, 0, 0.35f);                  /* haunches */
    /* the face: eyes, a pink nose, whiskers */
    catctx e = { rgb, zb, x + hu - F(2.9f, 3.2f), y - hv - 0.5f, 3.3f, zq, 120 };
    if (blink < 0.5f) { cat_eye(&e, 0, 0, -1, lookx, looky, 1.0f, wide); e.bx += F(2.6f, 2.9f); cat_eye(&e, 0, 0, 1, lookx, looky, 1.0f, wide); }
    dab(rgb, x + hu - F(1.8f, 2.0f), y - hv + 0.7f, 236, 140, 150, 256);
    thin_line(rgb, x + hu - F(2.8f, 3.2f), y - hv + 1.3f, x + hu - F(5.6f, 6.2f), y - hv + 0.9f, 236, 236, 230, 110);
    thin_line(rgb, x + hu - 0.6f, y - hv + 1.4f, x + hu + 2.4f, y - hv + 1.2f, 236, 236, 230, 110);
#undef F
}

/* a cat in the air, stretched out along its way: (x, y) is its middle, (dx, dy) the way it is going */
static void cat_flies(uint8_t *rgb, uint8_t *zb, int zq, float x, float y, float dx, float dy, float fat)
{
    catctx k = { rgb, zb, x, y, 1.0f, zq, 120 };
    float n = fsqrt(dx * dx + dy * dy), ax = dx / n, ay = dy / n, r = lerp(3.1f, 4.4f, fat);
#define AT(a, b) (a) * ax - (b) * ay, -((a) * ay + (b) * ax)        /* a along the way it is going, b below that line: as fur() wants them */
    thick_line(rgb, x - 5.0f * ax, y - 5.0f * ay, x - 10.5f * ax + 2.0f * ay, y - 10.5f * ay - 2.0f * ax, 2.2f, 1.5f, 15, 15, 20, 256);       /* tail streaming */
    for (int i = 0; i < 2; i++) {                                                                                                              /* legs: fore ones reaching, hind ones trailing */
        float o = 1.2f + (float)i * 1.2f;
        thick_line(rgb, x + 4.0f * ax - o * ay, y + 4.0f * ay + o * ax, x + 10.5f * ax - (o + 1.0f) * ay, y + 10.5f * ay + (o + 1.0f) * ax, 1.9f, 1.5f, 15, 15, 20, 256);
        soft_disc(rgb, x + 11.0f * ax - (o + 1.0f) * ay, y + 11.0f * ay + (o + 1.0f) * ax, 1.3f, 242, 236, 224, 640, 0);
        thick_line(rgb, x - 4.0f * ax - o * ay, y - 4.0f * ay + o * ax, x - 9.5f * ax - (o + 1.6f) * ay, y - 9.5f * ay + (o + 1.6f) * ax, 2.0f, 1.5f, 15, 15, 20, 256);
        soft_disc(rgb, x - 10.0f * ax - (o + 1.6f) * ay, y - 10.0f * ay + (o + 1.6f) * ax, 1.3f, 242, 236, 224, 640, 0);
    }
    cat_ears(rgb, x + 7.4f * ax, y + 7.4f * ay, 1.0f, 0);
    fur(&k, AT(8.8f, 0.9f), 1.6f, 1.2f, 0, 1, 0.5f);
    fur(&k, AT(3.6f, 1.9f), 1.9f, 1.7f, 1, 1, 0.5f);
    fur(&k, AT(7.2f, 0.0f), 3.3f, 3.0f, 2, 0, 0.35f);
    fur(&k, AT(3.2f, 0.0f), r, r * 0.92f, 4, 0, 0.35f);
    fur(&k, AT(-0.8f, 0.3f * fat), r * 1.05f, r, 4, 0, 0.35f);
    fur(&k, AT(-4.2f, 0.0f), r * 0.96f, r * 0.9f, 4, 0, 0.35f);
    catctx e = { rgb, zb, x + 8.4f * ax + 0.9f * ay, y + 8.4f * ay - 0.9f * ax, 3.3f, zq, 120 };
    cat_eye(&e, 0, 0, -1, -0.5f, 0, 1.0f, 1.0f);
#undef AT
}

/* a cat's face looking out at us, eyes shut in a smile */
static void cat_smiles(uint8_t *rgb, uint8_t *zb, int zq, float x, float y, float fat, float twitch)
{
    catctx k = { rgb, zb, x, y, 1.0f, zq, 120 };
    float rx = lerp(4.9f, 5.9f, fat), ry = lerp(4.2f, 4.7f, fat);
    thick_line(rgb, x - rx * 0.62f, y - ry * 0.5f, x - rx * 0.86f + twitch, y - ry - 2.8f, 3.0f, 0.4f, 16, 16, 21, 256);
    thick_line(rgb, x + rx * 0.62f, y - ry * 0.5f, x + rx * 0.86f, y - ry - 2.8f, 3.0f, 0.4f, 16, 16, 21, 256);
    dab(rgb, x - rx * 0.72f + twitch * 0.5f, y - ry - 0.7f, 200, 120, 130, 180); dab(rgb, x + rx * 0.72f, y - ry - 0.7f, 200, 120, 130, 180);
    fur(&k, 0, -1.9f, 3.1f, 2.1f, 0, 1, 0.5f);                                /* white muzzle and a blaze up the nose */
    fur(&k, 0, 0.6f, 1.0f, 2.3f, 0, 1, 0.5f);
    fur(&k, 0, 0, rx, ry, 2, 0, 0.35f);
    for (int i = -1; i <= 1; i += 2) {                                       /* eyes shut: two little arches */
        float ex = x + (float)i * rx * 0.52f, ey = y - 1.1f;
        dab(rgb, ex - 1.0f, ey + 0.5f, 226, 240, 150, 256); dab(rgb, ex, ey - 0.4f, 226, 240, 150, 256); dab(rgb, ex + 1.0f, ey + 0.5f, 226, 240, 150, 256);
        thin_line(rgb, x + (float)i * 3.4f, y + 1.6f, x + (float)i * (rx + 2.4f), y + 1.0f, 236, 236, 230, 90);
    }
    dab(rgb, x, y + 0.9f, 236, 130, 144, 256);
    dab(rgb, x - 1.6f, y + 2.1f, 70, 44, 50, 256); dab(rgb, x - 0.8f, y + 2.8f, 70, 44, 50, 256); dab(rgb, x, y + 2.2f, 70, 44, 50, 230); dab(rgb, x + 0.8f, y + 2.8f, 70, 44, 50, 256); dab(rgb, x + 1.6f, y + 2.1f, 70, 44, 50, 256);
}

static void cats_frame(uint8_t *rgb)
{
    cats_t *c = CT;
    story_t *s = &c->s;
    if (s->time >= CAT_LOOP) { story_init(); c->sway = c->swayv = 0; }
    float t = s->time;
    for (int i = 0; i < W * H; i++) c->zb[i] = 255;

    /* the tree: rocked by each landing, shaken by the pair of them inside it, then over it goes */
    if (once(s, 0, T_SPRING1 + 0.62f)) c->swayv -= 0.075f;
    if (once(s, 1, T_SPRING2 + 0.72f)) c->swayv -= 0.12f;
    if (t > T_SPRING2 + 1.0f && t < T_FALL) c->swayv += 0.012f * fsin(t * 7.0f) * fx_dt * (1.0f + (t - T_SPRING2));
    c->swayv += (-0.035f * c->sway - 0.045f * c->swayv) * fx_dt;
    c->sway += c->swayv * fx_dt;
    float fall = clamp01((t - T_FALL) / (T_HIT - T_FALL)), ang = 1.44f * fall * fall;
    if (t > T_HIT) ang -= 0.07f * fabs_(fsin((t - T_HIT) * 9.0f)) * (1.0f - ramp(t, T_HIT, T_HIT + 0.9f));
    lean_t l = { fcos(ang), fsin(ang), 4.0f * fsin(ang), c->sway * (1.0f - fall) + 0.15f * fall };
    int down = t >= T_HIT;

    room(rgb);

    /* a cat diving into the tree goes behind it for the last part of its leap, and so vanishes into it */
    for (int who = 0; who < 2; who++) {
        float t0 = who ? T_SPRING2 : T_SPRING1, dur = who ? 0.95f : 0.85f, u = (t - t0) / dur;
        if (u < 0.78f || u > 1.25f) continue;
        float x0 = who ? 50.0f : 38.0f, y0 = who ? 47.0f : 46.0f, x1 = who ? 22.0f : 19.0f, y1 = who ? 40.0f : 31.0f, arc = who ? 7.0f : 9.0f;
        float x = lerp(x0, x1, u), y = lerp(y0, y1, u) - arc * fsin(3.1416f * u), vx = x1 - x0, vy = (y1 - y0) - arc * 3.1416f * fcos(3.1416f * u);
        cat_flies(rgb, c->zb, who ? 60 : 20, x, y, vx, vy, (float)who);
    }
    tree(rgb, &l, s->t, down, !down);
    for (int who = 0; who < 2; who++) {
        float t0 = who ? T_SPRING2 : T_SPRING1, dur = who ? 0.95f : 0.85f, u = (t - t0) / dur;
        float sx = who ? 53.0f : 41.0f;
        if (u < 0) {                                                            /* still sitting: watching, then gathering itself */
            float crouch = ramp(t, t0 - 1.6f, t0 - 1.0f), wig = crouch * fsin(t * (who ? 15.0f : 19.0f)) * (who ? 1.3f : 1.0f);
            float bauble_swing = fsin(t * 1.9f + (float)who);
            cat_sits(rgb, c->zb, who ? 60 : 20, sx, ROOM_FLOOR, (float)who, crouch, wig, -0.7f + 0.2f * bauble_swing, 0.5f - 0.2f * crouch, 0.25f + 0.75f * ramp(t, t0 - 3.0f, t0 - 1.2f),
                     fsin(t * (who ? 2.3f : 3.1f) + (float)who * 2.0f) * (1.0f + crouch), (int)(t * 1.3f + (float)who * 0.37f) % 5 == 0 && crouch < 0.1f && t - (float)(int)t < 0.14f);
        } else if (u < 0.78f) {
            float x0 = who ? 50.0f : 38.0f, y0 = who ? 47.0f : 46.0f, x1 = who ? 22.0f : 19.0f, y1 = who ? 40.0f : 31.0f, arc = who ? 7.0f : 9.0f;
            cat_flies(rgb, c->zb, who ? 60 : 20, lerp(x0, x1, u), lerp(y0, y1, u) - arc * fsin(3.1416f * u), x1 - x0, (y1 - y0) - arc * 3.1416f * fcos(3.1416f * u), (float)who);
        } else if (!down && t > t0 + dur + 0.5f) {                             /* inside: two eyes shining out of the branches */
            float ex, ey, shift = fsin(t * 2.3f + (float)who * 3.0f), big = t > T_FALL ? 1.0f : 0.0f;
            tree_pt(&l, (who ? 5.0f : 2.0f) + 2.0f * shift, who ? 15.0f : 28.0f, &ex, &ey);
            if ((int)(t * 1.7f + (float)who) % 6 != 0 || big > 0) {
                soft_disc(rgb, ex - 1.4f, ey, 0.9f + 0.4f * big, 210, 236, 90, 640, 0); soft_disc(rgb, ex + 1.4f, ey, 0.9f + 0.4f * big, 210, 236, 90, 640, 0);
                dab(rgb, ex - 1.4f, ey, 10, 14, 10, 256); dab(rgb, ex + 1.4f, ey, 10, 14, 10, 256);
            }
        }
    }
    /* things knocked off: needles when a cat lands, baubles and the star when the tree comes down */
    if (once(s, 2, T_SPRING1 + 0.66f) || once(s, 3, T_SPRING2 + 0.76f)) for (int i = 0; i < 8; i++) bit_add(s->bit, 12.0f + 12.0f * frnd(), 24.0f + 14.0f * frnd(), -0.3f + 0.6f * frnd(), 0.1f, 40, 9);
    if (once(s, 4, T_HIT)) {
        for (int i = 0; i < 6; i++) bit_add(s->bit, 22.0f + 30.0f * frnd(), 42.0f + 6.0f * frnd(), 0.2f + 0.9f * frnd(), -0.6f - 0.6f * frnd(), 400, i % 5);
        bit_add(s->bit, 56.0f, 44.0f, 0.35f, -0.9f, 400, 8);
        for (int i = 0; i < 10; i++) bit_add(s->bit, 20.0f + 36.0f * frnd(), 52.0f + 4.0f * frnd(), -0.3f + 0.6f * frnd(), -0.3f * frnd(), 26, 7);
    }
    for (int i = 0; i < NBIT; i++) {
        static const uint8_t col[5][3] = { { 226, 36, 44 }, { 246, 200, 60 }, { 60, 120, 240 }, { 220, 224, 236 }, { 220, 60, 180 } };
        bit_t *b = &s->bit[i];
        if (b->life <= 0) continue;
        b->x += b->vx * fx_dt; b->y += b->vy * fx_dt; b->life -= fx_dt;
        if (b->kind == 7) { soft_disc(rgb, b->x, b->y, 2.0f + (26.0f - b->life) * 0.08f, 220, 210, 190, (int)(b->life * 4.0f), 0); continue; }       /* dust */
        if (b->kind == 9) { b->vy += 0.02f * fx_dt; dab(rgb, b->x, b->y, 40, 130, 60, b->life > 8 ? 256 : (int)(b->life * 32.0f)); if (b->y > 57.0f) b->life = 0; continue; }
        float rest = b->kind == 8 ? 58.5f : 57.0f + (float)(i & 3);
        b->vy += 0.07f * fx_dt;
        if (b->y > rest) { b->y = rest; b->vy = -b->vy * 0.45f; b->vx *= 0.9f; if (b->vy > -0.12f) b->vy = 0; }
        if (b->x > 61.5f) { b->x = 61.5f; b->vx = -b->vx * 0.5f; }
        b->vx *= 1.0f - 0.008f * fx_dt;
        if (b->kind == 8) {
            if (t >= T_POP2 + 0.5f) { b->life = 0; continue; }
            soft_disc(rgb, b->x, b->y, 2.3f, 255, 226, 80, 640, 0); dab(rgb, b->x, b->y - 3.0f, 255, 236, 120, 256); dab(rgb, b->x - 3.0f, b->y, 255, 236, 120, 256); dab(rgb, b->x + 3.0f, b->y, 255, 236, 120, 256); dab(rgb, b->x, b->y + 3.0f, 255, 236, 120, 256);
        } else { soft_disc(rgb, b->x, b->y, 1.6f, col[b->kind % 5][0], col[b->kind % 5][1], col[b->kind % 5][2], 640, 0); dab(rgb, b->x - 0.5f + 0.5f * fsin(b->x), b->y - 0.6f, 255, 255, 255, 170); }
    }
    /* and at last the two of them look out, the round one with the star on his head */
    for (int who = 0; who < 2; who++) {
        float up = ramp(t, who ? T_POP2 : T_POP1, (who ? T_POP2 : T_POP1) + 0.45f);
        if (up <= 0) continue;
        float hx = who ? 30.0f : 46.0f, hy = (who ? 40.0f : 42.0f) + 5.0f * (1.0f - up), tw = (int)(t * 1.1f + (float)who * 0.5f) % 4 == 0 ? fsin(t * 30.0f) * 0.6f : 0;
        cat_smiles(rgb, c->zb, who ? 60 : 20, hx, hy, (float)who, tw);
        for (int i = -5; i <= 5; i++) {                                         /* branches across its chin */
            uint32_t h = hash2(i + who * 20, 41);
            int g = 70 + (int)(h % 50);
            thick_line(rgb, hx + (float)i * 1.2f, hy + 6.5f, hx + (float)i * 1.2f + (float)(h >> 8 & 3) - 1.5f, hy + 3.6f + (float)(h >> 10 & 1), 1.4f, 0.5f, g / 5, g, g * 2 / 5, 256);
        }
        if (who && t >= T_POP2 + 0.5f) {
            float sx = hx + 0.6f, sy = hy - 6.4f + (t < T_POP2 + 0.8f ? (T_POP2 + 0.8f - t) * -30.0f * 0.3f : 0);
            soft_disc(rgb, sx, sy, 2.3f, 255, 226, 80, 640, 0);
            dab(rgb, sx, sy - 3.0f, 255, 236, 120, 256); dab(rgb, sx - 3.0f, sy + 0.4f, 255, 236, 120, 256); dab(rgb, sx + 3.0f, sy - 0.4f, 255, 236, 120, 256); dab(rgb, sx, sy + 2.6f, 255, 236, 120, 256);
        }
    }
    float dim = t < 0.6f ? 1.0f - t / 0.6f : ramp(t, CAT_LOOP - 1.2f, CAT_LOOP - 0.1f);
    if (dim > 0) { int k = (int)((1.0f - dim) * 256.0f); for (int i = 0; i < W * H * 3; i++) rgb[i] = (uint8_t)(rgb[i] * k >> 8); }
    s->time += fx_dt * 0.033f; s->t++;
}

/* ================================================================ */
void antics_init(unsigned id)
{
    story_init();
    if (id == FX_CATS) CT->sway = CT->swayv = 0;
}

void antics_frame(unsigned id, uint8_t *rgb)
{
    if (id == FX_FOOTBALL) ball_frame(rgb);
    else if (id == FX_CANCAN) cancan_frame(rgb);
    else if (id == FX_WEIGHTS) weights_frame(rgb);
    else if (id == FX_CATS) cats_frame(rgb);
    else for (int i = 0; i < W * H * 3; i++) rgb[i] = 0;
}
