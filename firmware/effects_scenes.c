/* Three quieter scenes: the elves' workshop at the North Pole, a sax player in a recording studio, and the
 * Nativity. The workshop and the studio simply run on; the Nativity is a story that builds up and repeats.
 *
 * Like the other animation files this touches no hardware and also builds on a computer. */
#include "effects.h"
#include "effects_draw.h"
#include "effects_figures.h"

#define NNOTE 10
typedef struct { float time; uint32_t t; } shop_t;
typedef struct { float time; uint32_t t; struct { float x, y, vx, vy, life, len; uint8_t kind; } note[NNOTE]; float next; } sax_t;
typedef struct { float time; uint32_t t; } crib_t;
typedef union { shop_t shop; sax_t sax; crib_t crib; } sstate;
typedef char sstate_fits[sizeof(sstate) <= FX_STATE_BYTES ? 1 : -1];
#define SS ((sstate *)fx_state())

static void fill(uint8_t *rgb, int x0, int y0, int x1, int y1, int r, int g, int b)       /* x1 and y1 are included */
{
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) put(rgb, x, y, r, g, b);
}

/* ================================================================ the workshop */
#define BENCH 40                /* the row of the bench top */
#define PERIOD 8.0f             /* a toy spends this long at each of the three places along the bench */
#define WORK 6.5f               /* ... of which this much is work, and the rest is moving on */
enum { TRAIN, TEDDY, DRUM };

/* A toy standing on (cx, by). `build` 0..1 is how much of it has been put together; unpainted it is bare wood. */
static void toy(uint8_t *rgb, int type, float cx, float by, float build, int painted)
{
    int x = (int)(cx + 0.5f), y = (int)(by + 0.5f);
    static const uint8_t wood[3] = { 206, 162, 108 }, dwood[3] = { 160, 118, 74 };
#define C(r, g, b, w) (painted ? (r) : (w)[0]), (painted ? (g) : (w)[1]), (painted ? (b) : (w)[2])
    if (type == TRAIN) {
        if (build > 0.3f) fill(rgb, x - 4, y - 3, x + 3, y - 3, C(40, 40, 52, dwood));
        if (build > 0.5f) { fill(rgb, x - 1, y - 6, x + 3, y - 4, C(216, 40, 46, wood)); if (painted) fill(rgb, x - 1, y - 6, x + 3, y - 6, 240, 90, 90); }
        if (build > 0.7f) { fill(rgb, x - 4, y - 8, x - 2, y - 4, C(40, 150, 72, wood)); put(rgb, x - 3, y - 7, C(190, 230, 250, dwood)); }
        if (build > 0.9f) fill(rgb, x + 2, y - 8, x + 2, y - 7, C(40, 40, 52, dwood));
        if (build > 0.15f) for (int i = -1; i <= 1; i++) soft_disc(rgb, cx + (float)i * 2.7f - 0.2f, by - 1.1f, 1.35f, C(250, 200, 60, dwood), 640, 0);
    } else if (type == TEDDY) {
        if (build > 0.4f) { soft_disc(rgb, cx - 2.0f, by - 0.9f, 1.25f, C(160, 102, 52, dwood), 640, 0); soft_disc(rgb, cx + 2.0f, by - 0.9f, 1.25f, C(160, 102, 52, dwood), 640, 0); }
        if (build > 0.15f) soft_disc(rgb, cx, by - 3.0f, 2.7f, C(178, 118, 62, wood), 700, 0);
        if (build > 0.15f && painted) soft_disc(rgb, cx, by - 2.8f, 1.5f, 218, 174, 116, 500, 0);
        if (build > 0.6f) { soft_disc(rgb, cx - 2.9f, by - 3.9f, 1.15f, C(160, 102, 52, dwood), 640, 0); soft_disc(rgb, cx + 2.9f, by - 3.9f, 1.15f, C(160, 102, 52, dwood), 640, 0); }
        if (build > 0.9f) { soft_disc(rgb, cx - 1.8f, by - 8.3f, 1.0f, C(160, 102, 52, dwood), 640, 0); soft_disc(rgb, cx + 1.8f, by - 8.3f, 1.0f, C(160, 102, 52, dwood), 640, 0); }
        if (build > 0.75f) {
            soft_disc(rgb, cx, by - 6.5f, 2.25f, C(182, 122, 64, wood), 700, 0);
            if (painted) { dab(rgb, cx - 0.9f, by - 7.0f, 30, 20, 20, 256); dab(rgb, cx + 0.9f, by - 7.0f, 30, 20, 20, 256); dab(rgb, cx, by - 5.9f, 60, 30, 26, 256); dab(rgb, cx, by - 4.5f, 220, 40, 46, 256); }
        }
    } else {
        if (build > 0.2f) {
            fill(rgb, x - 3, y - 5, x + 3, y - 1, C(50, 110, 214, wood));
            if (painted) for (int i = -3; i <= 3; i++) put(rgb, x + i, y - 3 + ((i & 1) ? 1 : -1), 250, 250, 244);
        }
        if (build > 0.5f) { fill(rgb, x - 3, y - 1, x + 3, y - 1, C(240, 200, 70, dwood)); fill(rgb, x - 3, y - 5, x + 3, y - 5, C(240, 200, 70, dwood)); }
        if (build > 0.7f) oval(rgb, cx, by - 5.6f, 3.6f, 1.2f, C(246, 238, 216, wood), 256);
        if (build > 0.9f) { thick_line(rgb, cx - 3.2f, by - 8.4f, cx + 0.6f, by - 5.8f, 0.8f, 0.8f, 150, 106, 66, 256); thick_line(rgb, cx + 3.2f, by - 8.4f, cx - 0.6f, by - 5.8f, 0.8f, 0.8f, 150, 106, 66, 256); }
    }
#undef C
}

/* the toy being painted: bare below... no, painted from the bottom up as far as `paint` of its height */
static void toy_painting(uint8_t *rgb, int type, float cx, float by, float paint)
{
    uint8_t keep[10][11][3];
    int x0 = (int)cx - 5, y0 = (int)by - 9, line = (int)(by - paint * 9.5f);
    toy(rgb, type, cx, by, 1, 0);
    for (int y = 0; y < 10; y++) for (int x = 0; x < 11; x++) {
        int px = x0 + x, py = y0 + y;
        const uint8_t *p = rgb + (((unsigned)py < H ? py : 0) * W + ((unsigned)px < W ? px : 0)) * 3;
        keep[y][x][0] = p[0]; keep[y][x][1] = p[1]; keep[y][x][2] = p[2];
    }
    toy(rgb, type, cx, by, 1, 1);
    for (int y = 0; y < 10; y++) for (int x = 0; x < 11; x++) if (y0 + y < line) put(rgb, x0 + x, y0 + y, keep[y][x][0], keep[y][x][1], keep[y][x][2]);
}

/* a wrapped parcel on (cx, by); below 1, the paper has only come part of the way up */
static void parcel(uint8_t *rgb, int look, float cx, float by, float wrap)
{
    static const uint8_t paper[3][3] = { { 206, 36, 44 }, { 36, 150, 74 }, { 50, 100, 200 } }, ribbon[3][3] = { { 250, 214, 80 }, { 240, 60, 60 }, { 250, 250, 244 } };
    int x = (int)(cx + 0.5f), y = (int)(by + 0.5f), top = y - (int)(clamp01(wrap / 0.8f) * 9.0f);
    const uint8_t *p = paper[look % 3], *r = ribbon[look % 3];
    if (top >= y) return;
    fill(rgb, x - 4, top, x + 4, y - 1, p[0], p[1], p[2]);
    fill(rgb, x - 4, top, x - 4, y - 1, p[0] * 3 >> 2, p[1] * 3 >> 2, p[2] * 3 >> 2);
    fill(rgb, x - 4, top, x + 4, top, sat8(p[0] + 40), sat8(p[1] + 40), sat8(p[2] + 40));
    if (wrap > 0.82f) { fill(rgb, x, top, x, y - 1, r[0], r[1], r[2]); fill(rgb, x - 4, y - 5, x + 4, y - 5, r[0], r[1], r[2]); }
    if (wrap > 0.92f) { soft_disc(rgb, cx - 1.4f, (float)top - 0.6f, 1.25f, r[0], r[1], r[2], 640, 0); soft_disc(rgb, cx + 1.4f, (float)top - 0.6f, 1.25f, r[0], r[1], r[2], 640, 0); }
}

HOT static void shop_room(uint8_t *rgb, uint32_t t)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            float lamp = bump(((float)x - 29.0f) / 42.0f) * bump(((float)y - 20.0f) / 46.0f);        /* the lamp's pool of light */
            if (y < 59) {
                int plank = x / 7, v = (int)(hash2(plank, 5) % 14) - 7 - (x % 7 == 0 ? 20 : 0) + (int)(vnoise((float)y * 0.4f + (float)plank * 9.0f) * 8.0f);
                float k = 0.55f + 0.6f * lamp;
                p[0] = sat8((int)((float)(128 + v) * k)); p[1] = sat8((int)((float)(82 + v) * k)); p[2] = sat8((int)((float)(46 + v / 2) * k));
            } else {
                int v = ((x + (y & 1) * 5) % 11 == 0 ? -14 : 0) + (y - 59) * 5;
                p[0] = sat8(78 + v); p[1] = sat8(52 + v); p[2] = sat8(34 + v);
            }
        }
    /* the window: night, snow coming down, and the striped pole outside */
    fill(rgb, 2, 5, 20, 22, 64, 40, 26);
    for (int y = 6; y <= 21; y++)
        for (int x = 3; x <= 19; x++) {
            int r = 14, g = 22 + (y - 6), b = 56 + (y - 6) * 3;
            if (y >= 18) { r = 186 + (y - 18) * 10; g = 198 + (y - 18) * 8; b = 232; }
            put(rgb, x, y, r, g, b);
        }
    for (int y = 9; y <= 18; y++) for (int x = 13; x <= 14; x++) { int red = ((x + y) >> 1) & 1; put(rgb, x, y, red ? 220 : 246, red ? 36 : 244, red ? 44 : 240); }
    soft_disc(rgb, 14.0f, 8.0f, 1.5f, 246, 206, 80, 640, 0);
    for (int i = 0; i < 9; i++) {
        uint32_t h = hash2(i, 401);
        float fy = 6.0f + (float)((t * (3 + (h & 3)) + (h >> 4 & 0x3FF)) & 0x3FF) * (15.0f / 1024.0f);
        dab(rgb, 4.0f + (float)(h >> 16 & 15) + fsin(fy * 0.5f + (float)i), fy, 240, 244, 255, 200);
    }
    fill(rgb, 11, 6, 11, 21, 64, 40, 26); fill(rgb, 3, 13, 19, 13, 64, 40, 26);
    fill(rgb, 1, 22, 21, 23, 92, 58, 34); fill(rgb, 3, 21, 19, 21, 232, 238, 250);
    /* a shelf of finished toys, and a clock */
    fill(rgb, 36, 14, 63, 15, 86, 52, 30); fill(rgb, 36, 16, 63, 16, 54, 32, 20);
    toy(rgb, TRAIN, 41.0f, 14.0f, 1, 1); toy(rgb, TEDDY, 50.5f, 14.0f, 1, 1); toy(rgb, DRUM, 59.0f, 14.0f, 1, 1);
    soft_disc(rgb, 57.0f, 24.5f, 3.6f, 70, 44, 28, 700, 0); soft_disc(rgb, 57.0f, 24.5f, 2.8f, 244, 236, 214, 700, 0);
    float a = (float)(t / 29) * 0.1047f;
    thin_line(rgb, 57.0f, 24.5f, 57.0f + 2.2f * fsin(a), 24.5f - 2.2f * fcos(a), 200, 40, 40, 256);
    thin_line(rgb, 57.0f, 24.5f, 58.3f, 23.6f, 40, 30, 30, 256);
    /* the lamp */
    fill(rgb, 29, 0, 29, 3, 30, 24, 20);
    for (int y = 4; y <= 7; y++) fill(rgb, 29 - (y - 2), y, 29 + (y - 2), y, 30, 96, 70);
    soft_disc(rgb, 29.5f, 8.6f, 1.6f, 255, 240, 180, 700, 0);
}

static void shop_bench(uint8_t *rgb)
{
    for (int x = 0; x < W; x++) {
        int seam = x % 16 == 5;
        for (int y = BENCH; y <= 51; y++) {
            if (y <= BENCH + 1) put(rgb, x, y, 214 - (y - BENCH) * 30, 164 - (y - BENCH) * 26, 100 - (y - BENCH) * 18);
            else put(rgb, x, y, (seam ? 96 : 124) - (y - 42) * 3, (seam ? 60 : 80) - (y - 42) * 2, (seam ? 34 : 46) - (y - 42));
        }
    }
}

/* the belt along the front, running to the left, and Santa's sack waiting at the end of it */
static void shop_belt(uint8_t *rgb, uint32_t t, float run)
{
    for (int x = 6; x < 62; x++) {
        int mark = ((x + (int)run) & 7) == 0;
        put(rgb, x, 53, mark ? 96 : 66, mark ? 96 : 66, mark ? 110 : 78);
        put(rgb, x, 54, 44, 44, 54);
        for (int y = 55; y <= 56; y++) put(rgb, x, y, 30, 30, 38);
    }
    for (int i = 0; i < 5; i++) {
        float x = 12.0f + 12.0f * (float)i, a = run * 0.5f + (float)i;
        soft_disc(rgb, x, 56.5f, 1.9f, 120, 124, 136, 700, 0);
        dab(rgb, x + 1.1f * fcos(a), 56.5f + 1.1f * fsin(a), 40, 40, 50, 256);
        fill(rgb, (int)x, 58, (int)x, 61, 70, 72, 84);
    }
    (void)t;
}

static void shop_sack(uint8_t *rgb)
{
    oval(rgb, 4.5f, 55.5f, 9.0f, 9.5f, 150, 20, 30, 256);
    oval(rgb, 3.5f, 54.5f, 7.8f, 8.4f, 204, 34, 44, 256);
    thick_line(rgb, -1.0f, 46.5f, 10.5f, 46.0f, 2.4f, 2.4f, 244, 244, 238, 256);
    thick_line(rgb, 2.0f, 50.0f, 0.5f, 60.0f, 1.0f, 1.0f, 168, 24, 34, 130);
    dab(rgb, 6.0f, 53.0f, 250, 214, 80, 256); dab(rgb, 7.0f, 54.0f, 250, 214, 80, 256); dab(rgb, 5.0f, 54.0f, 250, 214, 80, 256); dab(rgb, 6.0f, 55.0f, 250, 214, 80, 256);
}

static void shop_frame(uint8_t *rgb)
{
    shop_t *s = &SS->shop;
    if (s->time >= 3.0f * PERIOD) s->time -= 3.0f * PERIOD;
    float T = s->time;
    int n = (int)(T / PERIOD);
    float q = T - (float)n * PERIOD, w = clamp01(q / WORK), move = ramp(q, WORK + 0.1f, PERIOD - 0.25f);
    static const float place[3] = { 16.5f, 34.5f, 52.5f }, stand[3] = { 9.0f, 27.0f, 45.0f };
    int kind[3];
    for (int j = 0; j < 3; j++) kind[j] = ((n - j) % 3 + 3) % 3;             /* the toy at each place: the newest is at the left */

    shop_room(rgb, s->t);

    /* the elves stand behind the bench, each facing the work at his right hand */
    elf_t e[3];
    float hit = 0.5f + 0.5f * fcos(q * 14.5f), strike = q < WORK ? 1.0f : 0.0f;
    for (int j = 0; j < 3; j++) {
        elf_stand(&e[j], stand[j], 47.0f, 1.15f, 1, j);
        e[j].lean = 0.7f; e[j].nod = 0.25f;
    }
    /* 1: hammering. The near hand swings the hammer, the far one steadies the toy */
    e[0].hand[1][0] = strike > 0 ? lerp(4.4f, 2.4f, hit) : 3.0f; e[0].hand[1][1] = strike > 0 ? lerp(1.8f, -2.8f, hit) : 2.6f; e[0].elbow[1] = strike > 0 && hit > 0.5f ? 1 : -1;
    e[0].hand[0][0] = 4.6f; e[0].hand[0][1] = 2.9f;
    e[0].eyes = strike > 0 && hit < 0.15f ? 1 : 0;
    e[0].swing = strike * (0.5f - hit) * 0.5f;
    /* 2: painting. The brush hand follows the paint up the toy */
    e[1].hand[1][0] = 3.3f + 0.9f * fsin(q * 6.0f); e[1].hand[1][1] = q < WORK ? lerp(3.3f, -2.2f, w) + 0.4f * fcos(q * 6.0f) : 2.4f;
    e[1].hand[0][0] = 3.6f; e[1].hand[0][1] = 3.6f;
    e[1].mouth = ELF_SHUT; e[1].nod = 0.45f;
    /* 3: wrapping. Both hands work round the parcel, then come together to tie the bow */
    float tie = ramp(w, 0.84f, 0.92f);
    e[2].hand[1][0] = lerp(4.2f + 1.3f * fsin(q * 5.0f), 5.6f, tie); e[2].hand[1][1] = lerp(1.2f + 2.0f * fcos(q * 5.0f), -3.0f + 0.5f * fsin(q * 16.0f), tie) + 5.0f * move * (1.0f - move) * 2.0f;
    e[2].hand[0][0] = lerp(5.2f - 1.3f * fsin(q * 5.0f), 6.0f, tie); e[2].hand[0][1] = lerp(1.0f - 2.0f * fcos(q * 5.0f), -3.0f - 0.5f * fsin(q * 16.0f), tie);
    e[2].eyes = tie > 0.5f && move < 0.5f ? 1 : 0;
    for (int j = 0; j < 3; j++) elf_parts(rgb, &e[j], 1 | 2 | 4);

    shop_bench(rgb);
    fill(rgb, 41, BENCH - 3, 43, BENCH - 1, 150, 154, 166); fill(rgb, 41, BENCH - 3, 43, BENCH - 3, kind[1] == TRAIN ? 216 : kind[1] == TEDDY ? 178 : 50, kind[1] == TRAIN ? 40 : kind[1] == TEDDY ? 118 : 110, kind[1] == TRAIN ? 46 : kind[1] == TEDDY ? 62 : 214);       /* the paint pot */

    /* the three toys on the bench, each sliding on to the next place when its turn is done */
    float steps = (float)((int)(w * 6.0f + 0.5f)) / 6.0f;
    toy(rgb, kind[0], lerp(place[0], place[1], move), (float)BENCH, steps, 0);
    if (move > 0) toy(rgb, kind[1], lerp(place[1], place[2], move), (float)BENCH, 1, 1); else toy_painting(rgb, kind[1], place[1], (float)BENCH, w);
    if (move <= 0) { toy(rgb, kind[2], place[2], (float)BENCH, 1, 1); parcel(rgb, kind[2], place[2], (float)BENCH, w); }
    if (strike > 0 && hit < 0.12f) { splat(rgb, place[0] - 1.0f, 30.5f, 255, 240, 150, 300); splat(rgb, place[0] + 2.0f, 29.0f, 255, 240, 150, 180); }

    for (int j = 0; j < 3; j++) elf_parts(rgb, &e[j], 8);
    {   /* the hammer and the brush go in the near hands */
        float sx, sy;
        elf_shoulder(&e[0], &sx, &sy);
        float hx = sx - 0.5f * 1.15f + e[0].hand[1][0] * 1.15f, hy = sy + 1.2f * 1.15f + e[0].hand[1][1] * 1.15f, a = lerp(0.55f, -1.5f, strike > 0 ? hit : 0.4f);
        float tx = hx + 4.2f * fcos(a), ty = hy + 4.2f * fsin(a);
        thick_line(rgb, hx, hy, tx, ty, 0.9f, 0.9f, 150, 104, 60, 256);
        thick_line(rgb, tx + 1.3f * fsin(a), ty - 1.3f * fcos(a), tx - 1.3f * fsin(a), ty + 1.3f * fcos(a), 2.0f, 2.0f, 120, 124, 136, 256);
        elf_shoulder(&e[1], &sx, &sy);
        hx = sx - 0.5f * 1.15f + e[1].hand[1][0] * 1.15f; hy = sy + 1.2f * 1.15f + e[1].hand[1][1] * 1.15f;
        float bx = place[1] + 2.6f * fsin(q * 6.0f), by2 = hy + 1.2f;
        if (q >= WORK) { bx = hx + 3.5f; by2 = hy - 1.5f; }
        thick_line(rgb, hx, hy, bx, by2, 0.8f, 0.8f, 170, 126, 80, 256);
        dab(rgb, bx, by2, kind[1] == TRAIN ? 230 : kind[1] == TEDDY ? 178 : 60, kind[1] == TRAIN ? 40 : kind[1] == TEDDY ? 118 : 120, kind[1] == TRAIN ? 46 : kind[1] == TEDDY ? 62 : 230, 256);
    }

    /* the belt: the parcel just finished comes down on to it, and the one before rides away to the sack */
    float run = T * 9.0f;
    shop_belt(rgb, s->t, run);
    if (move > 0) parcel(rgb, kind[2], place[2], lerp((float)BENCH, 53.0f, smooth(move) * smooth(move)) - 4.0f * move * (1.0f - move), 1);
    float ride = place[2] - 9.0f * q;
    if (ride > -6.0f) parcel(rgb, ((n - 3) % 3 + 3) % 3, ride, 53.0f, 1);
    shop_sack(rgb);
    for (int y = 9; y < 40; y++)                                              /* the lamp's light in the air */
        for (int x = 14; x < 46; x++) {
            float dx = ((float)x + 0.5f - 29.5f) / (2.0f + (float)(y - 8) * 0.45f);
            if (dx > -1 && dx < 1) glow(rgb, x, y, 255, 220, 150, (int)((1 - dx * dx) * (float)(40 - y) * 0.5f));
        }
    s->time += fx_dt * 0.033f; s->t++;
}

/* ================================================================ the sax in the studio */
/* A player with long curly hair and a soprano sax at the microphone, eyes shut, swaying; behind him the
 * control-room window with its meters and tape reels. He plays a few short notes, then leans back into
 * a long one, and the notes drifting out of the bell do the same. */
#define SAX_LOOP 24.0f

HOT static void studio(uint8_t *rgb, uint32_t t, float level)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            if (y >= 54) {                                                  /* floorboards */
                int v = ((x + (y & 1) * 7) % 13 == 0 ? -12 : 0) + (y - 54) * 4;
                p[0] = sat8(70 + v); p[1] = sat8(48 + v); p[2] = sat8(38 + v);
            } else if (x < 34) {                                            /* foam: little pyramids, lit from the upper left */
                int u = x % 6, w = y % 6, d = (u < w ? u : w), e = (5 - u < 5 - w ? 5 - u : 5 - w), m = d < e ? d : e;
                int v = m * 9 + (u + w < 5 ? 10 : -6);
                p[0] = sat8(34 + v); p[1] = sat8(28 + v * 3 / 4); p[2] = sat8(50 + v);
            } else { p[0] = 38; p[1] = 32; p[2] = 54; }
        }
    /* the control-room window */
    fill(rgb, 35, 5, 62, 25, 96, 86, 108);
    fill(rgb, 36, 6, 61, 24, 12, 18, 34);
    for (int i = 0; i < 2; i++) {                                           /* tape reels going round */
        float cx = 40.0f + 6.5f * (float)i, a = (float)t * 0.09f + (float)i;
        soft_disc(rgb, cx, 10.5f, 2.8f, 150, 150, 164, 700, 0);
        soft_disc(rgb, cx, 10.5f, 1.9f, 60, 44, 36, 700, 0);
        for (int k = 0; k < 3; k++) dab(rgb, cx + 1.5f * fcos(a + (float)k * 2.094f), 10.5f + 1.5f * fsin(a + (float)k * 2.094f), 200, 200, 214, 256);
        dab(rgb, cx, 10.5f, 220, 220, 230, 256);
    }
    float nod = fabs_(fsin((float)t * 0.17f)) * 0.8f;                        /* the engineer, nodding along */
    oval(rgb, 51.5f, 21.5f, 4.6f, 4.0f, 30, 34, 54, 256);
    soft_disc(rgb, 51.5f, 14.8f + nod, 2.9f, 52, 50, 70, 700, 0);
    thick_line(rgb, 49.0f, 13.5f + nod, 54.0f, 13.5f + nod, 0.9f, 0.9f, 110, 110, 126, 256);
    dab(rgb, 48.6f, 15.1f + nod, 130, 130, 146, 256); dab(rgb, 54.4f, 15.1f + nod, 130, 130, 146, 256);
    fill(rgb, 36, 20, 61, 24, 26, 28, 44);                                  /* the desk, with its lights */
    for (int x = 37; x <= 55; x += 2) { uint32_t h = hash2(x, (int)(t / 9)); put(rgb, x, 21 + (int)(h & 1), h & 8 ? 90 : 40, h & 16 ? 220 : 120, 80); put(rgb, x, 23, 180, 180, 190); }
    for (int i = 0; i < 2; i++) {                                           /* two level meters */
        float lv = clamp01(level * (0.85f + 0.15f * fsin((float)t * 0.9f + (float)i * 2.0f)));
        int top = (int)(lv * 11.0f);
        for (int k = 0; k < 11; k++) {
            int on = k < top, y = 19 - k;
            int r = k > 8 ? 255 : k > 6 ? 250 : 60, g = k > 8 ? 50 : 220, b = 60;
            fill(rgb, 57 + i * 3, y, 58 + i * 3, y, on ? r : r / 7, on ? g : g / 7, on ? b : b / 7);
        }
    }
    for (int k = 0; k < 44; k++) {                                          /* fairy lights round the frame */
        static const uint8_t c[4][3] = { { 255, 70, 60 }, { 255, 210, 80 }, { 90, 200, 255 }, { 120, 255, 130 } };
        int along = k * 2, x, y;
        if (along < 28) { x = 35 + along; y = 4; } else if (along < 50) { x = 63; y = 4 + along - 28; } else if (along < 78) { x = 63 - (along - 50); y = 26; } else { x = 34; y = 26 - (along - 78); if (y < 4) continue; }
        int tw = 150 + (int)(100 * fsin((float)t * 0.13f + (float)k * 1.7f));
        splat(rgb, (float)x + 0.5f, (float)y + 0.5f, c[k & 3][0], c[k & 3][1], c[k & 3][2], tw);
    }
    int pulse = 190 + (int)(60 * fsin((float)t * 0.12f));                    /* the red lamp: recording */
    fill(rgb, 44, 0, 53, 1, pulse, 24, 24);
    soft_disc(rgb, 49.0f, 1.0f, 6.0f, 255, 30, 30, pulse / 5, 1);
    /* an amplifier with a little tree on it */
    fill(rgb, 1, 41, 12, 53, 24, 24, 30);
    for (int y = 44; y <= 52; y++) for (int x = 2; x <= 11; x++) if ((x + y) & 1) put(rgb, x, y, 50, 48, 58);
    fill(rgb, 1, 41, 12, 42, 70, 70, 82); put(rgb, 3, 42, 230, 230, 240); put(rgb, 6, 42, 230, 230, 240); put(rgb, 10, 42, 255, 60, 50);
    for (int k = 0; k < 9; k++) fill(rgb, 6 - (k + 1) / 2, 31 + k, 7 + (k + 1) / 2, 31 + k, 22, 96 + (k & 1) * 16, 50);
    fill(rgb, 6, 40, 7, 40, 80, 50, 30);
    splat(rgb, 7.0f, 30.4f, 255, 230, 110, 300);
    for (int k = 0; k < 6; k++) {
        uint32_t h = hash2(k, 77);
        int tw = 140 + (int)(110 * fsin((float)t * 0.2f + (float)k * 2.3f));
        splat(rgb, 5.0f + (float)(h % 5) + (float)(k > 2) * -1.0f, 33.5f + (float)k * 1.1f, k & 1 ? 255 : 90, k & 2 ? 220 : 90, k & 1 ? 80 : 255, tw);
    }
    /* a rug */
    oval(rgb, 26.0f, 59.0f, 21.0f, 4.6f, 122, 26, 36, 256);
    oval(rgb, 26.0f, 59.0f, 17.0f, 3.2f, 150, 40, 44, 256);
    for (int k = 0; k < 10; k++) dab(rgb, 26.0f + 19.0f * fcos((float)k * 0.628f), 59.0f + 3.9f * fsin((float)k * 0.628f), 230, 190, 90, 220);
}

/* a quaver */
static void quaver(uint8_t *rgb, float x, float y, int r, int g, int b, int k)
{
    soft_disc(rgb, x, y, 1.25f, r, g, b, k * 5 / 2, 0);
    thin_line(rgb, x + 1.0f, y - 0.4f, x + 1.0f, y - 4.6f, r, g, b, k);
    thin_line(rgb, x + 1.0f, y - 4.6f, x + 2.8f, y - 3.2f, r, g, b, k);
}

static void sax_frame(uint8_t *rgb)
{
    sax_t *s = &SS->sax;
    if (s->time >= SAX_LOOP) { s->time -= SAX_LOOP; s->next = 0; }
    float t = s->time;
    /* the tune: short notes, a long one, a run, a breath, a longer one with a wobble in it, and a flourish */
    float longk = ramp(t, 4.0f, 4.5f) * (1.0f - ramp(t, 8.7f, 9.1f)) + ramp(t, 15.5f, 16.0f) * (1.0f - ramp(t, 20.6f, 21.0f));
    float rest = ramp(t, 14.0f, 14.3f) * (1.0f - ramp(t, 15.1f, 15.5f));
    int holding = (t > 4.2f && t < 8.9f) || (t > 15.7f && t < 20.8f);
    float gap = t >= 9.0f && t < 14.0f ? 0.24f : 0.34f;
    float beat = fsin(t * 5.2f), sway = 0.24f * fsin(t * 2.6f) * (1.0f - longk);
    float lean = sway - 0.72f * longk + 0.12f * rest, dip = (0.5f + 0.5f * beat) * (1.0f - longk) * (1.0f - rest) * 1.1f + 0.5f * longk;
    float level = holding ? 0.92f : rest > 0.5f ? 0.04f : 0.45f + 0.4f * clamp01(1.0f - (t - s->next + gap) * 4.0f);

    studio(rgb, s->t, level);

    /* the microphone on its stand, a Santa hat hung on the top of it */
    thick_line(rgb, 50.5f, 32.0f, 50.5f, 57.0f, 1.0f, 1.0f, 120, 122, 136, 256);
    thick_line(rgb, 50.5f, 57.0f, 46.0f, 59.5f, 1.0f, 1.0f, 100, 102, 116, 256); thick_line(rgb, 50.5f, 57.0f, 55.0f, 59.5f, 1.0f, 1.0f, 100, 102, 116, 256);
    thick_line(rgb, 50.5f, 33.0f, 43.5f, 39.0f, 1.0f, 1.0f, 130, 132, 146, 256);
    thick_line(rgb, 43.8f, 38.6f, 42.2f, 41.4f, 2.6f, 2.6f, 64, 66, 78, 256);
    dab(rgb, 42.6f, 40.8f, 170, 172, 186, 220);
    santa_hat(rgb, 50.5f, 32.6f, 5.6f, 1, 0);

    /* ---- the player */
    float hipx = 24.0f + 0.6f * lean, hipy = 44.0f + dip, shx = 24.6f + 3.4f * lean, shy = 31.0f + dip, hx = 26.2f + 5.0f * lean, hy = 25.2f + dip + fabs_(lean) * 0.7f;
    for (int i = 0; i < 2; i++) {                                           /* legs and shoes */
        float fx = i ? 28.0f : 21.5f, jx, jy;
        joint2(hipx + (i ? 1.4f : -1.2f), hipy, fx, 57.0f, 7.0f, 7.0f, -1, &jx, &jy);
        thick_line(rgb, hipx + (i ? 1.4f : -1.2f), hipy, jx, jy, 3.4f, 2.8f, i ? 44 : 32, i ? 44 : 32, i ? 66 : 50, 256);
        thick_line(rgb, jx, jy, fx, 57.0f, 2.8f, 2.4f, i ? 44 : 32, i ? 44 : 32, i ? 66 : 50, 256);
        thick_line(rgb, fx - 0.6f, 58.0f, fx + 3.0f, 58.0f, 1.8f, 1.6f, 228, 228, 234, 256);
    }
    float mx = hx + 3.3f, my = hy + 2.3f;                                   /* the mouth, and the sax hanging from it */
    float ang = lerp(1.06f, 0.74f, longk) + 0.05f * beat * (1.0f - longk) + 0.22f * rest;
    mx += 1.6f * rest; my += 2.6f * rest;
    float dx = fcos(ang), dy = fsin(ang), L = 15.5f, bx = mx + L * dx, by = my + L * dy;
    /* far arm, behind the body */
    {
        float ax = shx + 1.6f, ay = shy + 1.2f, qx = mx + 0.66f * L * dx + 0.4f * dy, qy = my + 0.66f * L * dy - 0.4f * dx, jx, jy;
        joint2(ax, ay, qx, qy, 6.2f, 6.2f, 1, &jx, &jy);
        thick_line(rgb, ax, ay, jx, jy, 3.0f, 2.6f, 36, 36, 56, 256); thick_line(rgb, jx, jy, qx, qy, 2.6f, 2.0f, 36, 36, 56, 256);
        soft_disc(rgb, qx, qy, 1.5f, 196, 150, 116, 640, 0);
    }
    thick_line(rgb, hipx, hipy, shx, shy + 1.0f, 7.6f, 8.0f, 54, 54, 82, 256);                     /* jacket, with a white shirt showing */
    thick_line(rgb, hipx + 2.4f, hipy - 2.0f, shx + 2.2f, shy + 2.0f, 2.2f, 2.6f, 238, 238, 242, 256);
    thick_line(rgb, hipx + 1.0f, hipy - 1.0f, shx + 1.1f, shy + 1.6f, 1.0f, 1.0f, 34, 34, 54, 256);
    /* hair behind the head, then the head, then the curls that fall in front */
    static const float curl[9][3] = { { -3.2f, -1.4f, 3.5f }, { -4.2f, 2.0f, 3.3f }, { -4.0f, 5.4f, 3.0f }, { -2.4f, 7.6f, 2.5f }, { -0.8f, -3.6f, 3.3f },
                                      { 1.9f, -3.5f, 2.3f }, { -1.4f, 4.6f, 2.2f }, { 0.6f, 6.8f, 1.9f }, { -3.0f, 9.4f, 1.9f } };
    for (int pass = 0; pass < 2; pass++) {
        for (int i = pass ? 4 : 0; i < (pass ? 9 : 4); i++) {
            float bob = 0.35f * fsin(t * 5.2f + (float)i * 1.3f) - lean * (curl[i][1] > 3 ? 1.6f : 0.0f);
            float cx = hx + curl[i][0] + bob * 0.5f, cy = hy + curl[i][1] + 0.4f * fabs_(bob), r = curl[i][2];
            soft_disc(rgb, cx, cy, r, 62, 38, 26, 640, 0);
            soft_disc(rgb, cx - r * 0.25f, cy - r * 0.3f, r * 0.55f, 112, 72, 44, 240, 0);
            dab(rgb, cx + r * 0.3f, cy + r * 0.25f, 36, 22, 16, 200);
        }
        if (pass) break;
        soft_disc(rgb, hx, hy, 3.5f, 228, 180, 142, 700, 0);
        soft_disc(rgb, hx + 3.5f, hy + 0.7f, 1.05f, 220, 164, 130, 500, 0);
        dab(rgb, hx + 1.4f, hy - 0.5f, 60, 36, 30, 230); dab(rgb, hx + 2.3f, hy - 0.4f, 60, 36, 30, 230);       /* eyes shut */
        dab(rgb, hx + 1.9f, hy - 1.8f, 80, 50, 36, 200);
        if (rest > 0.5f) { dab(rgb, hx + 2.2f, hy + 2.2f, 150, 60, 56, 230); dab(rgb, hx + 3.0f, hy + 1.9f, 150, 60, 56, 200); }
    }
    thick_line(rgb, hx - 2.4f, hy - 4.6f, hx + 0.6f, hy - 5.6f, 1.0f, 1.0f, 150, 152, 168, 256);     /* headphones */
    thick_line(rgb, hx - 2.4f, hy - 4.6f, hx - 1.0f, hy - 0.2f, 1.0f, 1.0f, 150, 152, 168, 256);
    soft_disc(rgb, hx - 0.8f, hy + 0.5f, 2.1f, 70, 72, 86, 700, 0);
    dab(rgb, hx - 1.0f, hy + 0.2f, 150, 152, 168, 256);
    /* the sax: a straight golden tube widening to the bell, with a row of keys */
    thick_line(rgb, mx, my, mx + 2.0f * dx, my + 2.0f * dy, 0.9f, 0.9f, 40, 36, 40, 256);
    thick_line(rgb, mx + 2.0f * dx, my + 2.0f * dy, bx, by, 1.1f, 2.4f, 232, 184, 60, 256);
    thick_line(rgb, mx + 2.0f * dx + 0.4f * dy, my + 2.0f * dy - 0.4f * dx, bx + 0.6f * dy, by - 0.6f * dx, 0.4f, 0.5f, 255, 240, 170, 150);
    soft_disc(rgb, bx, by, 2.0f, 246, 208, 84, 640, 0);
    soft_disc(rgb, bx + 0.9f * dx, by + 0.9f * dy, 1.2f, 110, 74, 26, 420, 0);
    for (int k = 0; k < 5; k++) { float u = 0.30f + 0.11f * (float)k; dab(rgb, mx + u * L * dx - 0.9f * dy, my + u * L * dy + 0.9f * dx, 255, 246, 200, 256); }
    {   /* near arm, in front */
        float ax = shx - 0.6f, ay = shy + 1.4f, qx = mx + 0.40f * L * dx - 0.3f * dy, qy = my + 0.40f * L * dy + 0.3f * dx, jx, jy;
        joint2(ax, ay, qx, qy, 6.2f, 6.2f, 1, &jx, &jy);
        thick_line(rgb, ax, ay, jx, jy, 3.2f, 2.8f, 62, 62, 92, 256); thick_line(rgb, jx, jy, qx, qy, 2.8f, 2.2f, 62, 62, 92, 256);
        soft_disc(rgb, qx, qy, 1.6f, 228, 180, 142, 640, 0);
    }

    /* ---- the notes: quavers hopping out of the bell, or one long note drawn out as far as it is held */
    if (!holding && rest < 0.5f && t >= s->next) {
        s->next = t + gap;
        for (int i = 0; i < NNOTE; i++) if (s->note[i].life <= 0) {
            s->note[i].x = bx + 1.5f; s->note[i].y = by; s->note[i].vx = 0.22f + 0.16f * frnd(); s->note[i].vy = -0.30f - 0.2f * frnd();
            s->note[i].life = 58; s->note[i].kind = (uint8_t)(fx_rnd() % 3); s->note[i].len = 0; break;
        }
    }
    for (int i = 0; i < NNOTE; i++) {
        if (s->note[i].life <= 0) continue;
        static const uint8_t c[3][3] = { { 255, 226, 130 }, { 190, 226, 255 }, { 255, 170, 190 } };
        const uint8_t *q = c[s->note[i].kind];
        float nx = s->note[i].x + 1.4f * fsin((float)s->t * 0.14f + (float)i * 2.0f), ny = s->note[i].y;
        quaver(rgb, nx, ny, q[0], q[1], q[2], s->note[i].life > 16 ? 256 : (int)(s->note[i].life * 16.0f));
        s->note[i].x += s->note[i].vx * fx_dt; s->note[i].y += s->note[i].vy * fx_dt; s->note[i].life -= fx_dt;
    }
    float held = t < 12.0f ? t - 4.2f : t - 15.7f, fade = t < 12.0f ? 1.0f - ramp(t, 8.9f, 9.6f) : 1.0f - ramp(t, 20.8f, 21.5f);
    if (held > 0 && fade > 0) {
        float reach = clamp01(held / 4.6f) * 30.0f + 3.0f, wob = t > 12.0f ? 1.0f + 1.2f * ramp(held, 1.5f, 4.0f) : 0.7f;
        float px = bx + 1.0f, py = by - 0.5f;
        for (float u = 0; u < reach; u += 0.5f) {
            float k = u / 30.0f, x = bx + 1.5f + u * 0.62f, y = by - 0.5f - u * 0.86f + wob * fsin(u * 0.75f - t * 7.0f) * (0.3f + k);
            thick_line(rgb, px, py, x, y, 1.1f, 1.1f, 255, 226, 130, (int)(220.0f * fade * (1.0f - 0.5f * k)));
            px = x; py = y;
        }
        quaver(rgb, px, py, 255, 240, 180, (int)(256.0f * fade));
    }
    s->time += fx_dt * 0.033f; s->t++;
}

/* ================================================================ the Nativity */
/* The stable under the star: first Mary, Joseph and the child in the manger; then the wise men, seen far
 * off on the ridge with their camels before they walk in and kneel; then the animals, an ox and a donkey
 * at the back of the stable and a few sheep from the fields. */
#define CRIB_LOOP 40.0f
#define CRIB_GROUND 51.0f

static float crib_ridge(float x) { return 39.5f - 3.2f * vnoise(x * 0.07f + 1.0f) - 1.0f * vnoise(x * 0.3f + 5.0f); }

HOT static void crib_night(uint8_t *rgb, uint32_t t, float glory)
{
    for (int x = 0; x < W; x++) {
        float ridge = crib_ridge((float)x);
        for (int y = 0; y < H; y++) {
            uint8_t *p = rgb + (y * W + x) * 3;
            float fy = (float)y;
            if (fy < ridge) {
                float k = fy / 40.0f;
                int r = (int)(5 + 30 * k * k), g = (int)(8 + 34 * k * k), b = (int)(30 + 62 * k);
                uint32_t h = hash2(x, y);
                if (h % 41 == 0) { int tw = (int)((60 + 70 * fsin((float)t * 0.07f + (float)(h >> 8 & 63))) * (0.6f + 0.4f * (float)(h >> 16 & 3) / 3.0f)); r += tw; g += tw; b += tw; }
                p[0] = sat8(r); p[1] = sat8(g); p[2] = sat8(b);
            } else if (y < 47) {
                float k = (fy - ridge) / (47.0f - ridge);
                p[0] = sat8((int)(20 + 26 * k)); p[1] = sat8((int)(24 + 22 * k)); p[2] = sat8((int)(54 + 6 * k));
            } else {
                float warm = bump(((float)x - 33.0f) / 30.0f) * bump((fy - 50.0f) / 16.0f) * (0.7f + 0.3f * glory);
                int v = (int)(vnoise((float)x * 0.5f + fy * 2.3f) * 12.0f);
                p[0] = sat8((int)(52 + 100 * warm) + v); p[1] = sat8((int)(46 + 70 * warm) + v); p[2] = sat8((int)(56 + 14 * warm) + v / 2);
            }
        }
    }
    /* a little town on the hill at the left, and a palm at the right */
    static const int8_t house[][3] = { { 7, 3, 4 }, { 11, 2, 5 } , { 0, 2, 3 } };
    for (unsigned i = 0; i < 3; i++) {
        int hx = house[i][0], base = (int)crib_ridge((float)hx + 2.0f) + 1;
        fill(rgb, hx, base - house[i][2], hx + house[i][1], base, 34, 34, 62);
        put(rgb, hx + 1, base - house[i][2] + 1, 250, 200, 100);
        if (i == 1) put(rgb, hx + 3, base - 2, 250, 190, 90);
    }
    thick_line(rgb, 3.0f, 47.0f, 4.5f, 27.0f, 1.3f, 1.0f, 18, 20, 40, 256);
    for (int k = 0; k < 5; k++) { float a = -2.8f + 0.62f * (float)k; thick_line(rgb, 4.5f, 27.0f, 4.5f + 5.5f * fcos(a), 27.0f + 3.4f * fsin(a) + 1.6f, 1.1f, 0.5f, 16, 30, 40, 256); }
}

/* the star and the light coming down from it */
static void crib_star(uint8_t *rgb, uint32_t t, float glory)
{
    float sx = 33.5f, sy = 7.0f, tw = glory * (0.9f + 0.1f * fsin((float)t * 0.21f));
    for (int y = 8; y < 21; y++)
        for (int x = 26; x < 42; x++) {
            float dx = ((float)x + 0.5f - sx) / (0.8f + (float)(y - 7) * 0.2f);
            if (dx > -1 && dx < 1) glow(rgb, x, y, 255, 236, 180, (int)((1 - dx * dx) * 70.0f * tw));
        }
    soft_disc(rgb, sx, sy, 5.0f, 255, 240, 190, (int)(90 * tw), 1);
    for (int k = 1; k <= 9; k++) {
        int a = (int)((float)(280 - k * 26) * tw);
        if (a <= 0) continue;
        splat(rgb, sx, sy + (float)k * 1.25f, 255, 244, 210, a); splat(rgb, sx, sy - (float)k * 0.7f, 255, 244, 210, a);
        splat(rgb, sx + (float)k * 0.8f, sy, 255, 244, 210, a); splat(rgb, sx - (float)k * 0.8f, sy, 255, 244, 210, a);
        if (k < 4) { splat(rgb, sx + (float)k * 0.7f, sy + (float)k * 0.7f, 255, 244, 210, a / 2); splat(rgb, sx - (float)k * 0.7f, sy + (float)k * 0.7f, 255, 244, 210, a / 2); splat(rgb, sx + (float)k * 0.7f, sy - (float)k * 0.7f, 255, 244, 210, a / 2); splat(rgb, sx - (float)k * 0.7f, sy - (float)k * 0.7f, 255, 244, 210, a / 2); }
    }
    soft_disc(rgb, sx, sy, 1.7f, 255, 255, 250, 800, 0);
}

HOT static void crib_stable(uint8_t *rgb, uint32_t t)
{
    float flick = 0.9f + 0.1f * fsin((float)t * 0.37f) * fsin((float)t * 0.11f);
    for (int y = 26; y <= 47; y++)
        for (int x = 15; x <= 51; x++) {
            float warm = bump(((float)x - 36.0f) / 24.0f) * bump(((float)y - 38.0f) / 20.0f) * flick;
            int v = (x % 5 == 0 ? -10 : 0);
            put(rgb, x, y, (int)(40 + 96 * warm) + v, (int)(26 + 58 * warm) + v, (int)(20 + 22 * warm) + v / 2);
        }
    fill(rgb, 14, 25, 15, 51, 92, 60, 36); fill(rgb, 51, 25, 52, 51, 80, 52, 32);
    fill(rgb, 14, 26, 52, 27, 96, 62, 38);
    for (int x = 9; x <= 57; x++) {                                         /* the thatch */
        float top = 16.5f + fabs_((float)x - 33.0f) * 0.5f;
        int deep = 3 + (int)(hash2(x, 3) % 2);
        for (int k = 0; k < deep; k++) {
            int v = (int)(hash2(x, k) % 30);
            put(rgb, x, (int)top + k, 136 + v - k * 12, 104 + v - k * 10, 52 + v / 2 - k * 6);
        }
    }
    thick_line(rgb, 40.5f, 27.0f, 40.5f, 29.0f, 0.8f, 0.8f, 40, 30, 24, 256);                  /* the lantern */
    fill(rgb, 40, 30, 41, 32, 255, 214, 110);
    soft_disc(rgb, 40.5f, 31.0f, 6.0f, 255, 190, 90, (int)(70 * flick), 1);
    for (int i = 0; i < 46; i++) { uint32_t h = hash2(i, 55); dab(rgb, 13.0f + (float)(h % 41), 47.5f + (float)(h >> 8 & 3) + 0.4f * (float)(h >> 12 & 3), 196, 164, 84, 170); }
}

static void halo(uint8_t *rgb, float x, float y, float r, int k)
{
    for (int i = 0; i < 12; i++) { float a = (float)i * 0.5236f; splat(rgb, x + r * fcos(a), y + r * fsin(a), 255, 220, 120, k); }
}

static void ox(uint8_t *rgb, float x, float y)                             /* looking to the right; (x, y) is its head */
{
    for (int i = 0; i < 4; i++) { float lx = x - 11.5f + 2.6f * (float)i + (i > 1 ? 1.5f : 0); thick_line(rgb, lx, y + 6.0f, lx, CRIB_GROUND - 2.6f, 1.6f, 1.3f, 84, 48, 34, 256); }
    oval(rgb, x - 7.0f, y + 3.4f, 6.5f, 4.4f, 104, 60, 40, 256);
    thick_line(rgb, x - 3.4f, y + 2.2f, x - 0.5f, y + 0.6f, 4.6f, 3.8f, 116, 68, 44, 256);
    thick_line(rgb, x - 1.4f, y - 2.0f, x - 2.8f, y - 4.4f, 1.0f, 0.5f, 236, 224, 196, 256);
    thick_line(rgb, x + 0.9f, y - 2.2f, x + 2.2f, y - 4.6f, 1.0f, 0.5f, 236, 224, 196, 256);
    thick_line(rgb, x - 2.4f, y - 0.9f, x - 4.4f, y - 0.3f, 1.4f, 0.6f, 96, 56, 38, 256);
    oval(rgb, x, y, 2.9f, 2.5f, 128, 76, 48, 256);
    oval(rgb, x + 2.1f, y + 1.3f, 1.8f, 1.4f, 214, 190, 164, 256);
    dab(rgb, x + 2.8f, y + 1.4f, 70, 44, 40, 230); dab(rgb, x + 0.7f, y - 0.6f, 24, 18, 18, 256);
}

static void donkey(uint8_t *rgb, float x, float y)                         /* looking to the left */
{
    for (int i = 0; i < 4; i++) { float lx = x + 3.5f + 2.5f * (float)i + (i > 1 ? 1.5f : 0); thick_line(rgb, lx, y + 7.0f, lx, CRIB_GROUND - 2.6f, 1.4f, 1.1f, 84, 80, 88, 256); }
    oval(rgb, x + 7.5f, y + 4.8f, 6.0f, 4.0f, 104, 100, 106, 256);
    thick_line(rgb, x + 4.8f, y + 3.6f, x + 1.4f, y + 0.8f, 4.0f, 3.2f, 116, 112, 118, 256);
    thick_line(rgb, x + 1.2f, y - 1.6f, x + 0.3f, y - 5.6f, 1.5f, 0.6f, 100, 96, 102, 256);
    thick_line(rgb, x + 2.4f, y - 1.4f, x + 3.0f, y - 5.2f, 1.5f, 0.6f, 124, 120, 126, 256);
    thick_line(rgb, x + 1.4f, y - 0.4f, x - 2.4f, y + 1.9f, 3.5f, 2.5f, 130, 126, 132, 256);
    soft_disc(rgb, x - 2.7f, y + 2.1f, 1.4f, 228, 224, 218, 600, 0);
    dab(rgb, x + 0.2f, y - 0.1f, 24, 20, 22, 256);
    thick_line(rgb, x + 3.2f, y + 0.6f, x + 5.4f, y + 2.2f, 1.0f, 1.0f, 60, 56, 62, 256);
}

static void sheep(uint8_t *rgb, float x, float gy, float s, float walk, float down)
{
    float bob = walk > 0 ? fabs_(fsin(walk * 9.0f)) * 0.7f * s : 0, by = gy - (3.8f - 1.7f * down) * s - bob;
    if (down < 0.9f)
        for (int i = 0; i < 4; i++) {
            float lx = x + (-2.4f + 1.5f * (float)i) * s, sw = walk > 0 ? fsin(walk * 9.0f + (float)i * 1.6f) * 0.9f * s : 0;
            thick_line(rgb, lx, by + 1.0f * s, lx + sw, gy - 0.3f, 0.9f, 0.9f, 50, 44, 46, 256);
        }
    oval(rgb, x, by, 3.8f * s, 2.7f * s, 214, 210, 200, 256);
    soft_disc(rgb, x - 1.8f * s, by - 1.1f * s, 1.9f * s, 244, 242, 234, 520, 0);
    soft_disc(rgb, x + 0.7f * s, by - 1.5f * s, 2.0f * s, 248, 246, 238, 520, 0);
    soft_disc(rgb, x + 2.3f * s, by - 0.5f * s, 1.6f * s, 240, 238, 230, 520, 0);
    oval(rgb, x + 4.1f * s, by - 1.0f * s + down * 0.9f * s, 1.7f * s, 1.4f * s, 62, 54, 56, 256);
    dab(rgb, x + 3.2f * s, by - 2.2f * s + down * 0.9f * s, 62, 54, 56, 256);
    dab(rgb, x + 4.4f * s, by - 1.4f * s + down * 0.9f * s, 230, 226, 210, 200);
}

/* one of the wise men, walking in from the right; `give` sets his gift down in front of him */
static void magus(uint8_t *rgb, int k, float x, float kneel, float walk, float give)
{
    static const uint8_t robe[3][3] = { { 116, 54, 160 }, { 176, 38, 52 }, { 28, 124, 112 } }, trim[3][3] = { { 250, 210, 90 }, { 250, 210, 90 }, { 236, 236, 240 } }, skin[3][3] = { { 124, 82, 58 }, { 226, 178, 140 }, { 178, 126, 90 } };
    float gy = CRIB_GROUND + 1.0f, bob = walk > 0 ? fabs_(fsin(walk * 7.0f)) * 0.8f : 0, top = gy - 14.5f + 4.2f * kneel - bob, lean = -1.4f * kneel;
    float hx = x - 0.6f + lean * 1.5f, hy = top - 2.0f + kneel * 0.9f;
    const uint8_t *rb = robe[k], *tr = trim[k], *sk = skin[k];
    thick_line(rgb, x + 2.2f, gy - 1.5f, x + 1.8f + lean, top + 1.4f, 3.0f, 2.6f, rb[0] * 5 >> 3, rb[1] * 5 >> 3, rb[2] * 5 >> 3, 256);
    thick_line(rgb, x, gy - 2.0f, x + lean, top + 1.2f, 7.0f, 5.0f, rb[0], rb[1], rb[2], 256);
    thick_line(rgb, x - 1.7f, gy - 1.0f, x - 1.3f + lean, top + 1.6f, 1.0f, 1.0f, tr[0], tr[1], tr[2], 256);
    soft_disc(rgb, hx, hy, 2.3f, sk[0], sk[1], sk[2], 700, 0);
    if (k != 1) soft_disc(rgb, hx - 0.9f, hy + 1.6f, 1.6f, k ? 40 : 236, k ? 30 : 234, k ? 28 : 228, 640, 0);
    dab(rgb, hx - 1.1f, hy - 0.3f, 24, 18, 20, 256);
    if (k == 1) { soft_disc(rgb, hx + 0.3f, hy - 1.7f, 2.6f, 240, 236, 226, 700, 0); dab(rgb, hx - 1.3f, hy - 1.9f, 230, 40, 60, 256); }
    else {
        thick_line(rgb, hx - 1.8f, hy - 2.4f, hx + 1.8f, hy - 2.4f, 1.3f, 1.3f, 250, 206, 70, 256);
        dab(rgb, hx - 1.6f, hy - 3.7f, 250, 206, 70, 256); dab(rgb, hx, hy - 3.9f, 250, 206, 70, 256); dab(rgb, hx + 1.6f, hy - 3.7f, 250, 206, 70, 256);
        dab(rgb, hx, hy - 2.5f, k ? 60 : 230, k ? 200 : 40, k ? 230 : 60, 256);
    }
    float gx = lerp(x - 4.4f + lean, x - 6.0f, give), gyy = lerp(top + 5.0f, gy - 2.0f, give);
    thick_line(rgb, x - 0.6f + lean, top + 2.4f, lerp(gx + 1.0f, x - 3.4f + lean, give), lerp(gyy + 0.4f, top + 4.4f, give), 2.2f, 1.8f, sat8(rb[0] + 30), sat8(rb[1] + 30), sat8(rb[2] + 30), 256);
    int ix = (int)(gx + 0.5f), iy = (int)(gyy + 0.5f);
    if (k == 0) { fill(rgb, ix - 1, iy - 1, ix + 1, iy + 1, 250, 208, 76); put(rgb, ix - 1, iy - 1, 255, 244, 170); }
    else if (k == 1) { fill(rgb, ix - 1, iy - 1, ix, iy + 1, 130, 190, 236); fill(rgb, ix - 1, iy - 2, ix, iy - 2, 250, 208, 76); }
    else { fill(rgb, ix - 2, iy - 1, ix + 1, iy + 1, 150, 72, 42); fill(rgb, ix - 2, iy, ix + 1, iy, 250, 208, 76); }
}

static int k3(int k, int c) { static const uint8_t robe[3][3] = { { 150, 80, 200 }, { 220, 60, 70 }, { 50, 170, 150 } }; return robe[k][c]; }

/* three riders on camels, small and far off against the sky */
static void caravan(uint8_t *rgb, float lead, float t)
{
    for (int i = 0; i < 3; i++) {
        float x = lead + 7.5f * (float)i, sink = lead < 44.0f ? (44.0f - lead) * 0.6f : 0, y = crib_ridge(x) - 3.2f + sink;
        if (x < -4 || x > 68 || sink > 4.0f) continue;
        int ix = (int)x, iy = (int)y, r = 150, g = 150, b = 186;                /* pale in the starlight */
        fill(rgb, ix - 2, iy, ix + 1, iy + 1, r, g, b);                     /* body, hump, neck and head */
        put(rgb, ix - 1, iy - 1, r, g, b); put(rgb, ix - 3, iy - 1, r, g, b); put(rgb, ix - 3, iy - 2, r, g, b); put(rgb, ix - 4, iy - 2, r, g, b);
        put(rgb, ix, iy - 2, k3(i, 0), k3(i, 1), k3(i, 2)); put(rgb, ix, iy - 3, 226, 190, 150);     /* the rider, in his colour */
        int step = ((int)(t * 6.0f) + i) & 1;
        put(rgb, ix - 2 + step, iy + 2, r * 3 / 4, g * 3 / 4, b * 3 / 4); put(rgb, ix + 1 - step, iy + 2, r * 3 / 4, g * 3 / 4, b * 3 / 4);
        put(rgb, ix - 2, iy + 3, r * 3 / 4, g * 3 / 4, b * 3 / 4); put(rgb, ix + 1, iy + 3, r * 3 / 4, g * 3 / 4, b * 3 / 4);
    }
}

static void crib_frame(uint8_t *rgb)
{
    crib_t *s = &SS->crib;
    if (s->time >= CRIB_LOOP) s->time = 0;
    float t = s->time, glory = 0.5f + 0.28f * ramp(t, 3.5f, 8.0f) + 0.22f * ramp(t, 32.0f, 36.0f);

    crib_night(rgb, s->t, glory);
    if (t > 7.0f && t < 14.6f) caravan(rgb, lerp(70.0f, 37.0f, (t - 7.0f) / 7.6f), t);
    crib_stable(rgb, s->t);

    /* the animals at the back of the stable */
    float oxin = ramp(t, 24.0f, 27.5f), donk = ramp(t, 25.5f, 29.0f);
    if (oxin > 0) ox(rgb, lerp(-4.0f, 18.5f, oxin), 36.0f + (oxin < 1 ? fabs_(fsin(t * 6.0f)) * 0.6f : 0.4f * fsin(t * 0.9f)));
    if (donk > 0) donkey(rgb, lerp(68.0f, 46.8f, donk), 34.6f + (donk < 1 ? fabs_(fsin(t * 6.5f)) * 0.6f : 0));

    /* Joseph, standing with his staff, head bowed */
    float bow = 0.5f + 0.5f * fsin(t * 0.5f);
    thick_line(rgb, 43.4f, 50.5f, 42.6f, 37.5f, 3.2f, 2.8f, 84, 54, 34, 256);
    thick_line(rgb, 41.5f, 50.5f, 41.2f, 37.2f, 6.6f, 5.0f, 136, 90, 52, 256);
    thick_line(rgb, 40.0f, 50.0f, 40.2f, 38.0f, 1.0f, 1.0f, 170, 120, 70, 256);
    soft_disc(rgb, 41.2f, 33.0f + 0.4f * bow, 2.6f, 96, 74, 60, 700, 0);
    soft_disc(rgb, 40.3f, 33.6f + 0.5f * bow, 2.2f, 214, 166, 128, 700, 0);
    soft_disc(rgb, 39.8f, 35.2f + 0.5f * bow, 1.7f, 70, 46, 30, 640, 0);
    dab(rgb, 39.4f, 33.3f + 0.5f * bow, 30, 20, 20, 256);
    thick_line(rgb, 37.5f, 29.0f, 37.5f, 51.0f, 0.9f, 0.9f, 120, 82, 46, 256);
    thick_line(rgb, 40.4f, 38.6f, 37.8f, 40.0f, 2.2f, 1.8f, 150, 102, 60, 256);
    dab(rgb, 37.6f, 40.0f, 214, 166, 128, 256);

    /* the manger and the child */
    thick_line(rgb, 29.5f, 51.0f, 35.5f, 45.5f, 1.0f, 1.0f, 110, 70, 40, 256); thick_line(rgb, 35.5f, 51.0f, 29.5f, 45.5f, 1.0f, 1.0f, 110, 70, 40, 256);
    fill(rgb, 28, 44, 36, 46, 126, 82, 46); fill(rgb, 28, 44, 36, 44, 150, 100, 58);
    for (int x = 28; x <= 36; x++) if (hash2(x, 9) & 1) put(rgb, x, 43, 220, 190, 100);
    float breath = 0.5f + 0.5f * fsin(t * 1.6f);
    soft_disc(rgb, 32.5f, 42.0f, 7.0f, 255, 226, 150, (int)(60 + 50 * breath * glory), 1);
    oval(rgb, 33.0f, 42.4f, 2.9f, 1.5f, 250, 250, 246, 256);
    soft_disc(rgb, 30.6f, 41.9f, 1.25f, 236, 190, 156, 640, 0);
    halo(rgb, 30.6f, 41.7f, 2.4f, (int)(120 + 60 * breath));

    /* Mary, kneeling, in a blue robe and a white veil */
    float rock = 0.4f * fsin(t * 0.8f);
    thick_line(rgb, 22.6f, 44.0f, 20.6f, 50.5f, 3.4f, 4.0f, 30, 62, 140, 256);
    thick_line(rgb, 24.0f, 50.0f, 25.2f + rock, 41.0f, 8.6f, 4.6f, 44, 86, 178, 256);
    thick_line(rgb, 25.6f, 49.5f, 26.4f + rock, 42.0f, 2.0f, 1.4f, 70, 116, 206, 120);
    thick_line(rgb, 24.6f + rock, 37.8f, 22.8f, 44.6f, 3.4f, 2.6f, 222, 226, 242, 256);
    soft_disc(rgb, 25.6f + rock, 37.0f, 2.9f, 238, 240, 250, 700, 0);
    soft_disc(rgb, 26.7f + rock, 37.8f, 1.8f, 232, 186, 152, 700, 0);
    dab(rgb, 27.4f + rock, 37.6f, 40, 26, 24, 230);
    thick_line(rgb, 25.8f + rock, 41.4f, 28.6f, 42.2f - 0.3f * breath, 1.8f, 1.4f, 56, 100, 192, 256);
    dab(rgb, 28.9f, 42.2f - 0.3f * breath, 232, 186, 152, 256);
    halo(rgb, 25.9f + rock, 37.1f, 3.7f, 70);

    /* the wise men: the last to arrive is drawn first, so the one in front is the first */
    for (int k = 2; k >= 0; k--) {
        float begin = 14.5f + 3.0f * (float)k, in = ramp(t, begin, begin + 3.4f);
        if (t < begin) continue;
        float kneel = ramp(t, begin + 3.4f, begin + 4.3f) * (k == 0 ? 1.0f : 0.55f);
        magus(rgb, k, lerp(72.0f, 52.5f + 5.2f * (float)k, in), kneel, in < 1 ? t : 0, ramp(t, begin + 4.3f, begin + 5.2f));
    }

    /* sheep from the fields at the left; the lamb skips in last */
    for (int k = 0; k < 3; k++) {
        float begin = 27.0f + 1.6f * (float)k, in = ramp(t, begin, begin + 3.6f);
        if (t < begin) continue;
        float sc = k == 2 ? 0.66f : 1.0f, hop = k == 2 && in < 1 ? fabs_(fsin(t * 7.0f)) * 2.2f : 0;
        sheep(rgb, lerp(-7.0f, 4.5f + 6.5f * (float)k, in), 56.5f + (float)(k & 1) * 1.5f - hop, sc, in < 1 ? t : 0, ramp(t, begin + 4.0f, begin + 5.0f));
    }

    crib_star(rgb, s->t, glory);
    float dim = t < 1.2f ? 1.0f - t / 1.2f : ramp(t, CRIB_LOOP - 1.2f, CRIB_LOOP - 0.1f);
    if (dim > 0) { int k = (int)((1.0f - dim) * 256.0f); for (int i = 0; i < W * H * 3; i++) rgb[i] = (uint8_t)(rgb[i] * k >> 8); }
    s->time += fx_dt * 0.033f; s->t++;
}

/* ================================================================ */
void scenes_init(unsigned id)
{
    sstate *s = SS;
    (void)id;
    for (unsigned i = 0; i < sizeof *s / 4; i++) ((uint32_t *)s)[i] = 0;
}

void scenes_frame(unsigned id, uint8_t *rgb)
{
    if (id == FX_WORKSHOP) shop_frame(rgb);
    else if (id == FX_SAX) sax_frame(rgb);
    else if (id == FX_NATIVITY) crib_frame(rgb);
    else for (int i = 0; i < W * H * 3; i++) rgb[i] = 0;
}
