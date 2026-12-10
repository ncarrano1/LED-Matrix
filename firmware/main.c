/* led_matrix_driver firmware: shows photos stored in the on-board flash on a 64x64 HUB75 panel.
 * Photos are uploaded over USB with tools/ledmatrix.py (the board appears as a serial port).
 *
 * USER button: next photo.   STAT LED: slow blink = running, fast blink = talking to the computer.
 */
#include "hw.h"
#include "display.h"
#include "flash.h"
#include "usb.h"
#include "effects.h"

#define FW_VERSION   0x0109u

/* ---- flash layout ----
 * 0x000000  settings (one sector)
 * 0x004000  250 slots of 16 KiB: one per photo or clip. A clip's slot holds its first frame and says
 *           where the rest are.
 * 0x400000  clip frames, 12 KiB each (three sectors), to the end of the chip: 1024 frames on a W25Q128 */
#define CFG_MAGIC    0x31474643u            /* "CFG1" */
#define IMG_MAGIC    0x31474D49u            /* "IMG1" */
#define SLOT_BASE    0x4000u
#define SLOT_SIZE    0x4000u
#define SLOT_DATA    0x100u
#define MAX_SLOTS    250u
#define CLIP_MAGIC   0x31504C43u            /* "CLP1" */
#define CLIP_BASE    0x400000u
#define FRAME_SIZE   0x3000u
#define FX_MAGIC     0x31535846u            /* "FXS1": a built-in animation; start = which one */
enum { EMPTY = 0, PHOTO = 1, CLIP = 2, EFFECT = 3 };
struct slot_head { uint32_t magic; uint16_t start, count, frame_ms, spare; };

struct settings { uint32_t magic; uint16_t interval_s; uint8_t brightness; uint8_t flip; uint8_t balance[3]; uint8_t spare; };
/* 10 s per photo, 50 % brightness, no mirroring, all three colours at full strength */
static struct settings cfg = { CFG_MAGIC, 10, 50, 0, { 100, 100, 100 }, 0 };

static uint32_t nslots, flash_id;
static uint8_t used[MAX_SLOTS];             /* EMPTY, PHOTO or CLIP */
static uint16_t clip_start[MAX_SLOTS], clip_count[MAX_SLOTS], clip_ms[MAX_SLOTS];
static uint32_t clip_frames;                /* size of the clip area, in frames */
/* clip being played */
static uint8_t playing;
static uint32_t play_frame, play_next, play_loops, frame_cost_ms, fx_due, fx_worst_ms, fx_late, fx_cadence, fx_calm;
/* clip being received from the computer */
static uint8_t receiving;
static uint32_t rx_start, rx_count, rx_ms, rx_last;
static uint8_t cur[IMG_BYTES], nxt[IMG_BYTES], mix[IMG_BYTES], rx[IMG_BYTES];
static int current = -1;                    /* slot on screen, -1 = test pattern */
static uint32_t next_change, hold_until, usb_seen;

volatile uint32_t ticks;
void SysTick_Handler(void) { ticks++; }
void delay_ms(uint32_t ms) { uint32_t t0 = ticks; while (ticks - t0 < ms) { } }

static int clock_init(void)
{
    /* 8 MHz crystal -> PLL -> 96 MHz system clock, 48 MHz for USB. Falls back to the internal oscillator. */
    int hse = 0;
    RCC_CR |= 1u << 16;
    for (uint32_t i = 0; i < 400000u; i++) if (RCC_CR & (1u << 17)) { hse = 1; break; }
    FLASH_ACR = 3u | (7u << 8);             /* 3 wait states, prefetch and caches */
    RCC_PLLCFGR = (hse ? 4u | (1u << 22) : 8u) | (96u << 6) | (0u << 16) | (4u << 24);
    RCC_CR |= 1u << 24;
    while (!(RCC_CR & (1u << 25))) { }
    RCC_CFGR = (RCC_CFGR & ~((7u << 10) | 3u)) | (4u << 10) | 2u;       /* APB1 = 48 MHz, switch to the PLL */
    while ((RCC_CFGR & (3u << 2)) != (2u << 2)) { }
    return hse;
}

static void led(int on) { BSRR(GPIOB) = on ? SET(3) : CLR(3); }
static int button(void) { return !(IDR(GPIOA) & (1u << 15)); }

/* ---- photo store ---- */
static uint32_t slot_addr(unsigned s) { return SLOT_BASE + s * SLOT_SIZE; }

static void store_scan(void)
{
    uint32_t size = flash_size();
    nslots = size > SLOT_BASE ? (size - SLOT_BASE) / SLOT_SIZE : 0;
    if (nslots > MAX_SLOTS) nslots = MAX_SLOTS;
    clip_frames = size > CLIP_BASE ? (size - CLIP_BASE) / FRAME_SIZE : 0;
    for (unsigned s = 0; s < nslots; s++) {
        struct slot_head h;
        flash_read(slot_addr(s), (uint8_t *)&h, sizeof h);
        used[s] = h.magic == IMG_MAGIC ? PHOTO : EMPTY;
        if (h.magic == CLIP_MAGIC && h.count && (uint32_t)h.start + h.count <= clip_frames && h.frame_ms) {
            used[s] = CLIP; clip_start[s] = h.start; clip_count[s] = h.count; clip_ms[s] = h.frame_ms;
        }
        if (h.magic == FX_MAGIC && h.start < FX_COUNT) { used[s] = EFFECT; clip_start[s] = h.start; clip_count[s] = 0; }
    }
    struct settings c;
    if (nslots) {
        flash_read(0, (uint8_t *)&c, sizeof c);
        if (c.magic == CFG_MAGIC && c.brightness <= 100 && c.interval_s) {
            /* settings saved by firmware 1.0 have no colour balance: the bytes read back as erased flash */
            for (unsigned k = 0; k < 3; k++) if (c.balance[k] > 100 || c.balance[k] == 0) c.balance[k] = 100;
            cfg = c;
        }
    }
}

static void settings_save(void)
{
    if (!nslots) return;
    flash_erase_sector(0);
    flash_write(0, (const uint8_t *)&cfg, sizeof cfg);
}

static void settings_apply(void)
{
    display_set_brightness(cfg.brightness);
    display_set_balance(cfg.balance[0], cfg.balance[1], cfg.balance[2]);
    display_set_flip(cfg.flip);
}

static unsigned store_count(void) { unsigned n = 0; for (unsigned s = 0; s < nslots; s++) n += used[s] != EMPTY; return n; }

static uint32_t frame_addr(uint32_t f) { return CLIP_BASE + f * FRAME_SIZE; }

static unsigned clip_frames_used(void)
{
    unsigned n = 0;
    for (unsigned s = 0; s < nslots; s++) if (used[s] == CLIP) n += clip_count[s];
    return n;
}

/* First run of `count` free frames, or -1. Clips never move, so deleting one can leave a gap. */
static int clip_alloc(uint32_t count)
{
    uint32_t at = 0;
    for (;;) {
        if (at + count > clip_frames) return -1;
        unsigned s;
        for (s = 0; s < nslots; s++)
            if (used[s] == CLIP && at < (uint32_t)clip_start[s] + clip_count[s] && clip_start[s] < at + count) break;
        if (s == nslots) return (int)at;
        at = (uint32_t)clip_start[s] + clip_count[s];
    }
}

static int frame_write(uint32_t f, const uint8_t *img)
{
    uint32_t a = frame_addr(f);
    for (uint32_t o = 0; o < FRAME_SIZE; o += 4096u) flash_erase_sector(a + o);
    flash_write(a, img, IMG_BYTES);
    flash_read(a, mix, IMG_BYTES);              /* read it back: a clip with a bad frame is worse than a failed upload */
    for (unsigned i = 0; i < IMG_BYTES; i++) if (mix[i] != img[i]) return -1;
    return 0;
}

/* Give a finished clip a slot: its first frame goes in as the still picture, then the header. */
static int clip_commit(unsigned s, uint32_t start, uint32_t count, uint32_t ms)
{
    struct slot_head h = { CLIP_MAGIC, (uint16_t)start, (uint16_t)count, (uint16_t)ms, 0 }, check;
    uint32_t a = slot_addr(s);
    used[s] = EMPTY;
    flash_read(frame_addr(start), mix, IMG_BYTES);
    for (uint32_t o = 0; o < SLOT_SIZE; o += 4096u) flash_erase_sector(a + o);
    flash_write(a + SLOT_DATA, mix, IMG_BYTES);
    flash_write(a, (const uint8_t *)&h, sizeof h);
    flash_read(a, (uint8_t *)&check, sizeof check);
    if (check.magic != CLIP_MAGIC || check.start != h.start || check.count != h.count) return -1;
    used[s] = CLIP; clip_start[s] = h.start; clip_count[s] = h.count; clip_ms[s] = h.frame_ms;
    return 0;
}

/* A photo, or with fx >= 0 a built-in animation, for which img is the still picture the app shows. */
static int store_write(unsigned s, const uint8_t *img, int fx)
{
    if (s >= nslots) return -1;
    struct slot_head m = { fx < 0 ? IMG_MAGIC : FX_MAGIC, (uint16_t)(fx < 0 ? 0 : fx), 0, 0, 0 };
    uint32_t a = slot_addr(s), check;
    used[s] = 0;
    for (uint32_t o = 0; o < SLOT_SIZE; o += 4096u) flash_erase_sector(a + o);
    flash_write(a + SLOT_DATA, img, IMG_BYTES);
    flash_write(a, (const uint8_t *)&m, sizeof m);     /* the marker goes in last: a half-written photo is never shown */
    flash_read(a, (uint8_t *)&check, 4);
    if (check != m.magic) return -1;
    used[s] = fx < 0 ? PHOTO : EFFECT;
    if (fx >= 0) { clip_start[s] = (uint16_t)fx; clip_count[s] = 0; }
    return 0;
}

static void store_delete(unsigned s)
{
    if (s < nslots && used[s]) { flash_erase_sector(slot_addr(s)); used[s] = EMPTY; }      /* a clip's frames become free space */
}

/* ---- pictures ---- */
static void test_pattern(uint8_t *img)
{
    static const uint8_t bars[8][3] = { {255,255,255}, {255,255,0}, {0,255,255}, {0,255,0}, {255,0,255}, {255,0,0}, {0,0,255}, {0,0,0} };
    for (unsigned y = 0; y < H; y++)
        for (unsigned x = 0; x < W; x++) {
            uint8_t *p = img + (y * W + x) * 3;
            if (y < 48) { p[0] = bars[x / 8][0]; p[1] = bars[x / 8][1]; p[2] = bars[x / 8][2]; }
            else if (y < 52) { p[0] = p[1] = p[2] = (uint8_t)(x * 4 + 3); }                    /* grey ramp, full range */
            else if (y < 56) { p[0] = p[1] = p[2] = (uint8_t)x; }                              /* the darkest quarter, stretched */
            else { p[0] = x < 21 ? (uint8_t)(x * 12) : 0; p[1] = (x >= 21 && x < 42) ? (uint8_t)((x - 21) * 12) : 0; p[2] = x >= 42 ? (uint8_t)((x - 42) * 11) : 0; }
        }
    /* a red block in the top-left corner shows which way up the picture is */
    for (unsigned y = 0; y < 4; y++) for (unsigned x = 0; x < 4; x++) { uint8_t *p = img + (y * W + x) * 3; p[0] = 255; p[1] = 0; p[2] = 0; }
}

static void transition(int fade)
{
    if (fade) {
        for (unsigned k = 1; k < 12; k++) {
            for (unsigned i = 0; i < IMG_BYTES; i++) mix[i] = (uint8_t)((cur[i] * (12u - k) + nxt[i] * k) / 12u);
            display_show(mix);
            delay_ms(15);
        }
    }
    display_show(nxt);
    for (unsigned i = 0; i < IMG_BYTES; i++) cur[i] = nxt[i];
}

static void show_slot(int s, int fade)
{
    if (s >= 0 && (unsigned)s < nslots && used[s] == EFFECT) {
        /* start the animation afresh and fade into its first frame */
        for (unsigned i = 0; i < IMG_BYTES; i++) nxt[i] = 0;
        effect_init(clip_start[s], ticks ^ REG(0x1FFF7A10u));
        for (unsigned k = 0; k < (clip_start[s] == FX_FIRE ? 60u : 1u); k++) effect_frame(clip_start[s], nxt);
    }
    else if (s >= 0 && (unsigned)s < nslots && used[s]) flash_read(slot_addr((unsigned)s) + SLOT_DATA, nxt, IMG_BYTES);
    else { test_pattern(nxt); s = -1; }
    current = s;
    playing = 0;
    transition(fade);
    next_change = ticks + (uint32_t)cfg.interval_s * 1000u;
    if (s >= 0 && used[s] == CLIP && clip_count[s] > 1) {      /* the slot's picture is frame 0; carry on from frame 1 */
        playing = 1; play_frame = 1; play_loops = 0;
        play_next = ticks + clip_ms[s];
    }
    if (s >= 0 && used[s] == EFFECT) {
        playing = 2; play_next = ticks; fx_cadence = effect_cadence(clip_start[s]); fx_calm = 0;
        fx_due = display_refresh_count() + fx_cadence; fx_worst_ms = 0; fx_late = 0;
        uint32_t least = effect_min_ms(clip_start[s]);          /* some animations tell a story: let it finish */
        if (least > (uint32_t)cfg.interval_s * 1000u) next_change = ticks + least;
    }
}

/* Called all the time from the main loop: shows the next frame of a clip when it is due. */
static void play_task(void)
{
    if (!playing || receiving || current < 0 || (int32_t)(ticks - play_next) < 0) return;
    uint32_t t0 = ticks;
    if (playing == 2) {                                                 /* a built-in animation draws its next frame */
        /* Each frame goes up at a set refresh of the panel, a fixed number after the one before, so every
         * frame is shown for exactly the same time. The picture is drawn and prepared first; whatever time
         * is left over is spent waiting for its turn. */
        unsigned cadence = fx_cadence;
        effect_frame(clip_start[current], cur);
        display_prepare(cur);
        frame_cost_ms = ticks - t0;
        if (frame_cost_ms > fx_worst_ms) fx_worst_ms = frame_cost_ms;
        uint32_t now = display_refresh_count();
        unsigned shown = cadence;
        if ((int32_t)(now + 1u - fx_due) > 0) {                          /* too slow for its turn: show it at the next refresh, and tell the animation how long it really was */
            shown += now + 1u - fx_due; fx_due = now + 1u; fx_late++;
            /* a stretch that is too heavy for this pace: give every frame one refresh longer from now on.
             * A steady slower pace looks smoother than a faster one that stumbles. */
            if (fx_cadence < 9u) fx_cadence++;
            fx_calm = 0;
        } else if (fx_cadence > effect_cadence(clip_start[current])
                   && (float)frame_cost_ms < (float)(fx_cadence - 1u) * REFRESH_MS - 4.0f) {
            if (++fx_calm > 45u) { fx_cadence--; fx_calm = 0; }      /* it has been light for a second and a half: speed back up */
        } else fx_calm = 0;
        display_present(fx_due);
        fx_dt = (float)shown * (REFRESH_MS / (float)FX_FRAME_MS);
        fx_due += cadence;
        return;
    }
    flash_read(frame_addr(clip_start[current] + play_frame), cur, IMG_BYTES);
    display_show(cur);
    frame_cost_ms = ticks - t0;
    if (++play_frame >= clip_count[current]) { play_frame = 0; play_loops++; }
    play_next += clip_ms[current];
    if ((int32_t)(ticks - play_next) > 0) play_next = ticks;            /* cannot keep up: do not try to catch up */
}

static int next_slot(int from)
{
    for (unsigned k = 1; k <= nslots; k++) {
        unsigned s = (unsigned)(from + (int)k) % nslots;
        if (used[s]) return (int)s;
    }
    return -1;
}

/* ---- commands from the computer ----
 * request:  'L' 'M' cmd arg(2) len(2) sum(2) payload[len]     sum = 16-bit sum of the payload bytes
 * reply:    'l' 'm' status len(2) payload[len]                status 0 = ok                           */
enum { CMD_INFO = 1, CMD_WRITE, CMD_DELETE, CMD_CLEAR, CMD_SET, CMD_SHOW, CMD_LIVE, CMD_READ, CMD_LIST, CMD_DIAG, CMD_DFU,
       CMD_CLIP_BEGIN, CMD_CLIP_FRAME, CMD_CLIP_END, CMD_CLIP_INFO, CMD_EFFECT_ADD };

static void reply(uint8_t status, const uint8_t *payload, unsigned len)
{
    uint8_t h[5] = { 'l', 'm', status, (uint8_t)len, (uint8_t)(len >> 8) };
    if (usb_write(h, 5) == 0 && len) usb_write(payload, len);
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static void execute(unsigned cmd, unsigned arg, unsigned len)
{
    uint8_t out[24];
    switch (cmd) {
    case CMD_INFO:
        put16(out, FW_VERSION); put16(out + 2, nslots); put16(out + 4, store_count()); put16(out + 6, cfg.interval_s);
        out[8] = cfg.brightness; out[9] = cfg.flip;
        out[10] = (uint8_t)(flash_id >> 16); out[11] = (uint8_t)(flash_id >> 8); out[12] = (uint8_t)flash_id;
        put16(out + 13, (unsigned)(current < 0 ? 0xFFFF : current));
        out[15] = cfg.balance[0]; out[16] = cfg.balance[1]; out[17] = cfg.balance[2];
        put16(out + 18, clip_frames); put16(out + 20, clip_frames_used());
        reply(0, out, 22);
        break;
    case CMD_WRITE: {
        if (len != IMG_BYTES) { reply(2, 0, 0); break; }
        unsigned s = arg;
        if (s == 0xFFFFu) { for (s = 0; s < nslots && used[s]; s++) { } }
        if (s >= nslots) { reply(3, 0, 0); break; }
        if (store_write(s, rx, -1)) { reply(5, 0, 0); break; }
        put16(out, s); reply(0, out, 2);
        show_slot((int)s, 1);
        break; }
    case CMD_DELETE:
        store_delete(arg); reply(0, 0, 0);
        if (current == (int)arg) show_slot(next_slot(current), 1);
        break;
    case CMD_CLEAR:
        for (unsigned s = 0; s < nslots; s++) store_delete(s);
        reply(0, 0, 0);
        show_slot(-1, 1);
        break;
    case CMD_SET: {
        unsigned v = len >= 2 ? (unsigned)(rx[0] | (rx[1] << 8)) : 0;
        if (arg == 1 && v >= 1 && v <= 3600) cfg.interval_s = (uint16_t)v;
        else if (arg == 2 && v <= 100) cfg.brightness = (uint8_t)v;
        else if (arg == 3 && v <= 3) cfg.flip = (uint8_t)v;
        else if (arg == 4 && len >= 3 && rx[0] && rx[0] <= 100 && rx[1] && rx[1] <= 100 && rx[2] && rx[2] <= 100) {
            cfg.balance[0] = rx[0]; cfg.balance[1] = rx[1]; cfg.balance[2] = rx[2];
        }
        else { reply(2, 0, 0); break; }
        settings_apply();
        settings_save();
        reply(0, 0, 0);
        for (unsigned i = 0; i < IMG_BYTES; i++) nxt[i] = cur[i];
        transition(0);                      /* redraw with the new setting */
        next_change = ticks + (uint32_t)cfg.interval_s * 1000u;
        break; }
    case CMD_SHOW:
        reply(0, 0, 0);
        show_slot(arg == 0xFFFFu ? -1 : (int)arg, 1);
        break;
    case CMD_LIVE:
        if (len != IMG_BYTES) { reply(2, 0, 0); break; }
        reply(0, 0, 0);
        for (unsigned i = 0; i < IMG_BYTES; i++) nxt[i] = rx[i];
        playing = 0;
        transition(0);
        hold_until = ticks + 60000u;        /* stay on this picture for a minute, or until the button */
        break;
    case CMD_READ:
        if (arg >= nslots || !used[arg]) { reply(3, 0, 0); break; }
        flash_read(slot_addr(arg) + SLOT_DATA, rx, IMG_BYTES);
        reply(0, rx, IMG_BYTES);
        break;
    case CMD_LIST:
        reply(0, used, nslots);             /* one byte per slot: 1 = holds a photo */
        break;
    case CMD_CLIP_BEGIN: {                                  /* arg = number of frames, payload = milliseconds per frame */
        unsigned ms = len >= 2 ? (unsigned)(rx[0] | (rx[1] << 8)) : 0;
        int at = (arg && ms >= 20 && ms <= 2000) ? clip_alloc(arg) : -1;
        if (!arg || ms < 20 || ms > 2000) { reply(2, 0, 0); break; }
        if (at < 0) { reply(3, 0, 0); break; }
        receiving = 1; rx_start = (uint32_t)at; rx_count = arg; rx_ms = ms; rx_last = ticks;
        playing = 0;
        put16(out, (unsigned)at); reply(0, out, 2);
        break; }
    case CMD_CLIP_FRAME:                                    /* arg = frame number, payload = the frame */
        if (!receiving || arg >= rx_count || len != IMG_BYTES) { reply(2, 0, 0); break; }
        rx_last = ticks;
        if (frame_write(rx_start + arg, rx)) { receiving = 0; reply(5, 0, 0); break; }
        reply(0, 0, 0);
        for (unsigned i = 0; i < IMG_BYTES; i++) cur[i] = rx[i];
        display_show(cur);                                  /* the panel shows the frames as they arrive */
        break;
    case CMD_CLIP_END: {
        if (!receiving) { reply(2, 0, 0); break; }
        receiving = 0;
        unsigned s;
        for (s = 0; s < nslots && used[s]; s++) { }
        if (s >= nslots) { reply(3, 0, 0); break; }
        if (clip_commit(s, rx_start, rx_count, rx_ms)) { reply(5, 0, 0); break; }
        put16(out, s); reply(0, out, 2);
        show_slot((int)s, 0);
        break; }
    case CMD_EFFECT_ADD: {                                  /* arg = which animation */
        if (arg >= FX_COUNT) { reply(2, 0, 0); break; }
        unsigned s;
        for (s = 0; s < nslots && used[s]; s++) { }
        if (s >= nslots) { reply(3, 0, 0); break; }
        /* run it for a few seconds off-screen to get a still picture for the app to show */
        playing = 0;
        for (unsigned i = 0; i < IMG_BYTES; i++) rx[i] = 0;
        effect_init(arg, 0xC0FFEEu);
        for (unsigned k = 0; k < 150; k++) effect_frame(arg, rx);
        if (store_write(s, rx, (int)arg)) { reply(5, 0, 0); break; }
        put16(out, s); reply(0, out, 2);
        show_slot((int)s, 1);
        break; }
    case CMD_CLIP_INFO:                                     /* arg = slot; for an animation, start = which one and count = 0 */
        if (arg >= nslots || (used[arg] != CLIP && used[arg] != EFFECT)) { reply(3, 0, 0); break; }
        put16(out, clip_start[arg]); put16(out + 2, clip_count[arg]); put16(out + 4, clip_ms[arg]);
        reply(0, out, 6);
        break;
    case CMD_DIAG:
        out[0] = flash_status(1); out[1] = flash_status(2); out[2] = flash_status(3);
        out[3] = (uint8_t)((RCC_CR >> 17) & 1u);            /* 1 = running from the crystal */
        out[4] = (uint8_t)(frame_cost_ms > 255u ? 255u : frame_cost_ms);    /* time to draw the last clip or animation frame */
        out[5] = (uint8_t)(fx_worst_ms > 255u ? 255u : fx_worst_ms);        /* the slowest frame since this animation started */
        put16(out + 6, fx_late > 65535u ? 65535u : fx_late);                /* frames that missed their turn */
        out[8] = (uint8_t)fx_cadence;                                       /* refreshes each frame is being shown for */
        out[9] = (uint8_t)display_uses_dma();
        for (unsigned k = 0; k < 4; k++) out[10 + k] = display_selftest()[k];
        reply(0, out, 14);
        break;
    case CMD_DFU:                                           /* restart into the STM32's built-in USB loader */
        reply(0, 0, 0);
        delay_ms(100);
        REG(0x50000804u) |= 2u;                             /* drop off the bus so the computer sees a new device */
        delay_ms(300);
        REG(0x2001FFF0u) = 0xB007B007u;                     /* startup.c looks for this after the reset */
        REG(0xE000ED0Cu) = 0x05FA0004u;                     /* system reset */
        for (;;) { }
    default:
        reply(1, 0, 0);
    }
}

static void usb_task(void)
{
    static uint8_t hdr[9];
    static unsigned have, got;
    static uint32_t last;
    uint8_t b;

    if (have && ticks - last > 2000u) have = got = 0;       /* half a message and then silence: start over */
    while (have < 9 && usb_read(&b, 1)) {
        last = ticks; usb_seen = ticks;
        if ((have == 0 && b != 'L') || (have == 1 && b != 'M')) { have = 0; continue; }
        hdr[have++] = b;
        got = 0;
    }
    if (have < 9) return;
    unsigned cmd = hdr[2], arg = hdr[3] | (hdr[4] << 8), len = hdr[5] | (hdr[6] << 8), sum = hdr[7] | (hdr[8] << 8);
    if (len > IMG_BYTES) { have = 0; reply(2, 0, 0); return; }
    if (got < len) {
        uint32_t n = usb_read(rx + got, len - got);
        if (n) { got += n; last = ticks; usb_seen = ticks; }
        if (got < len) return;
    }
    unsigned s = 0;
    for (unsigned i = 0; i < len; i++) s += rx[i];
    have = got = 0;
    if ((s & 0xFFFFu) != sum) { reply(4, 0, 0); return; }
    execute(cmd, arg, len);
}

int main(void)
{
    int hse = clock_init();
    SYST_RVR = 96000u - 1u;
    SHPR_SYSTICK = 0x20;
    SYST_CSR = 7u;

    RCC_AHB1ENR |= 3u;
    (void)RCC_AHB1ENR;
    /* PB3 status LED output (a JTAG pin after reset), PA15 USER button input with pull-up */
    MODER(GPIOB) = (MODER(GPIOB) & ~(3u << 6)) | (1u << 6);
    OSPEEDR(GPIOB) &= ~(3u << 6);
    PUPDR(GPIOB) &= ~(3u << 6);
    MODER(GPIOA) &= ~(3u << 30);
    PUPDR(GPIOA) = (PUPDR(GPIOA) & ~(3u << 30)) | (1u << 30);

    display_init();
    flash_id = flash_init();
    store_scan();
    settings_apply();
    usb_init();
    (void)hse;

    show_slot(next_slot(-1 + (int)nslots), 0);

    int was_down = 0;
    uint32_t pressed_at = 0;
    for (;;) {
        usb_task();
        play_task();
        if (receiving && ticks - rx_last > 10000u) {         /* the computer gave up half-way: back to the slideshow */
            receiving = 0;
            show_slot(current, 0);
        }

        int down = button();
        if (down && !was_down && ticks - pressed_at > 200u) {
            pressed_at = ticks;
            hold_until = 0;
            show_slot(next_slot(current < 0 ? (int)nslots - 1 : current), 1);
        }
        was_down = down;

        /* a clip is never cut short: it gives way only at the end of a run-through */
        int clip_busy = playing == 1 && (play_loops == 0 || play_frame != 0);
        if (!receiving && !clip_busy && (int32_t)(ticks - next_change) >= 0 && (int32_t)(ticks - hold_until) >= 0) {
            int n = next_slot(current < 0 ? (int)nslots - 1 : current);
            if (n != current) show_slot(n, 1);
            else next_change = ticks + (uint32_t)cfg.interval_s * 1000u;
        }

        led(ticks - usb_seen < 300u ? (ticks >> 6) & 1u : (ticks >> 9) & 1u);
    }
}
