/* led_matrix_driver firmware: shows photos stored in the on-board flash on a 64x64 HUB75 panel.
 * Photos are uploaded over USB with tools/ledmatrix.py (the board appears as a serial port).
 *
 * USER button: next photo.   STAT LED: slow blink = running, fast blink = talking to the computer.
 */
#include "hw.h"
#include "display.h"
#include "flash.h"
#include "usb.h"

#define FW_VERSION   0x0101u

/* ---- flash layout: sector 0 settings, then one 16 KiB slot per photo ---- */
#define CFG_MAGIC    0x31474643u            /* "CFG1" */
#define IMG_MAGIC    0x31474D49u            /* "IMG1" */
#define SLOT_BASE    0x4000u
#define SLOT_SIZE    0x4000u
#define SLOT_DATA    0x100u
#define MAX_SLOTS    250u

struct settings { uint32_t magic; uint16_t interval_s; uint8_t brightness; uint8_t flip; uint8_t balance[3]; uint8_t spare; };
/* 10 s per photo, 50 % brightness, no mirroring, all three colours at full strength */
static struct settings cfg = { CFG_MAGIC, 10, 50, 0, { 100, 100, 100 }, 0 };

static uint32_t nslots, flash_id;
static uint8_t used[MAX_SLOTS];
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
    for (unsigned s = 0; s < nslots; s++) {
        uint32_t m;
        flash_read(slot_addr(s), (uint8_t *)&m, 4);
        used[s] = (m == IMG_MAGIC);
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

static unsigned store_count(void) { unsigned n = 0; for (unsigned s = 0; s < nslots; s++) n += used[s]; return n; }

static int store_write(unsigned s, const uint8_t *img)
{
    if (s >= nslots) return -1;
    uint32_t a = slot_addr(s), m = IMG_MAGIC, check;
    used[s] = 0;
    for (uint32_t o = 0; o < SLOT_SIZE; o += 4096u) flash_erase_sector(a + o);
    flash_write(a + SLOT_DATA, img, IMG_BYTES);
    flash_write(a, (const uint8_t *)&m, 4);     /* the marker goes in last: a half-written photo is never shown */
    flash_read(a, (uint8_t *)&check, 4);
    if (check != IMG_MAGIC) return -1;
    used[s] = 1;
    return 0;
}

static void store_delete(unsigned s)
{
    if (s < nslots && used[s]) { flash_erase_sector(slot_addr(s)); used[s] = 0; }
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
    if (s >= 0 && (unsigned)s < nslots && used[s]) flash_read(slot_addr((unsigned)s) + SLOT_DATA, nxt, IMG_BYTES);
    else { test_pattern(nxt); s = -1; }
    current = s;
    transition(fade);
    next_change = ticks + (uint32_t)cfg.interval_s * 1000u;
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
enum { CMD_INFO = 1, CMD_WRITE, CMD_DELETE, CMD_CLEAR, CMD_SET, CMD_SHOW, CMD_LIVE, CMD_READ, CMD_LIST, CMD_DIAG, CMD_DFU };

static void reply(uint8_t status, const uint8_t *payload, unsigned len)
{
    uint8_t h[5] = { 'l', 'm', status, (uint8_t)len, (uint8_t)(len >> 8) };
    if (usb_write(h, 5) == 0 && len) usb_write(payload, len);
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static void execute(unsigned cmd, unsigned arg, unsigned len)
{
    uint8_t out[20];
    switch (cmd) {
    case CMD_INFO:
        put16(out, FW_VERSION); put16(out + 2, nslots); put16(out + 4, store_count()); put16(out + 6, cfg.interval_s);
        out[8] = cfg.brightness; out[9] = cfg.flip;
        out[10] = (uint8_t)(flash_id >> 16); out[11] = (uint8_t)(flash_id >> 8); out[12] = (uint8_t)flash_id;
        put16(out + 13, (unsigned)(current < 0 ? 0xFFFF : current));
        out[15] = cfg.balance[0]; out[16] = cfg.balance[1]; out[17] = cfg.balance[2];
        reply(0, out, 18);
        break;
    case CMD_WRITE: {
        if (len != IMG_BYTES) { reply(2, 0, 0); break; }
        unsigned s = arg;
        if (s == 0xFFFFu) { for (s = 0; s < nslots && used[s]; s++) { } }
        if (s >= nslots) { reply(3, 0, 0); break; }
        if (store_write(s, rx)) { reply(5, 0, 0); break; }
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
    case CMD_DIAG:
        out[0] = flash_status(1); out[1] = flash_status(2); out[2] = flash_status(3);
        out[3] = (uint8_t)((RCC_CR >> 17) & 1u);            /* 1 = running from the crystal */
        reply(0, out, 4);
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

        int down = button();
        if (down && !was_down && ticks - pressed_at > 200u) {
            pressed_at = ticks;
            hold_until = 0;
            show_slot(next_slot(current < 0 ? (int)nslots - 1 : current), 1);
        }
        was_down = down;

        if ((int32_t)(ticks - next_change) >= 0 && (int32_t)(ticks - hold_until) >= 0) {
            int n = next_slot(current < 0 ? (int)nslots - 1 : current);
            if (n != current) show_slot(n, 1);
            else next_change = ticks + (uint32_t)cfg.interval_s * 1000u;
        }

        led(ticks - usb_seen < 300u ? (ticks >> 6) & 1u : (ticks >> 9) & 1u);
    }
}
