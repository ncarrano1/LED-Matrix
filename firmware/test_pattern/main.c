/* led_matrix_driver test pattern firmware.
 *
 * Drives one 64x64 HUB75 panel (1/32 scan) by plain GPIO writes. Runs on the
 * internal 16 MHz oscillator, so it does not depend on the crystal, USB or flash.
 *
 * USER button: next pattern.   STAT LED: blinks about once a second while scanning.
 *
 * Pins (docs/pinmap.md):
 *   PA0 B2  PA1 G2  PA2 R2  PA3 B1  PA4 G1  PA5 R1   PA7 CLK
 *   PB0 LAT PB1 OE (low = LEDs on)   PB7 A  PB6 B  PB5 C  PB4 D  PB8 E
 *   PB3 status LED (high = on)       PA15 USER button (to ground)
 */
#include <stdint.h>

#define REG(a)        (*(volatile uint32_t *)(a))
#define RCC_AHB1ENR   REG(0x40023830u)
#define GPIOA         0x40020000u
#define GPIOB         0x40020400u
#define MODER(p)      REG((p) + 0x00u)
#define OSPEEDR(p)    REG((p) + 0x08u)
#define PUPDR(p)      REG((p) + 0x0Cu)
#define IDR(p)        REG((p) + 0x10u)
#define BSRR(p)       REG((p) + 0x18u)
#define SYST_CSR      REG(0xE000E010u)
#define SYST_RVR      REG(0xE000E014u)

#define SET(n)        (1u << (n))
#define CLR(n)        (1u << ((n) + 16))

#define W 64
#define H 64
#define ON_TIME 60          /* how long each row pair is lit, in delay-loop turns. Larger = brighter, more current. */

enum { BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, YELLOW, WHITE };     /* bit 2 = red, bit 1 = green, bit 0 = blue */

static volatile uint32_t ticks;                 /* milliseconds */
void SysTick_Handler(void) { ticks++; }

static void delay(volatile uint32_t n) { while (n--) { } }

/* ---- patterns: colour of pixel (x, y); x = 0 at the left, y = 0 at the top, seen from the front ---- */
static const uint8_t bars[8] = { WHITE, YELLOW, CYAN, GREEN, MAGENTA, RED, BLUE, BLACK };

static uint8_t pixel(unsigned pattern, unsigned x, unsigned y)
{
    switch (pattern) {
    case 0:  return bars[x / 8];                                    /* eight colour bars */
    case 1:  return RED;
    case 2:  return GREEN;
    case 3:  return BLUE;
    case 4:  return WHITE;
    case 5:  return ((x / 8) ^ (y / 8)) & 1 ? WHITE : BLACK;        /* 8-pixel checkerboard */
    case 6:                                                         /* orientation: border, red block top-left, green top-right, blue bottom-left */
        if (x < 8 && y < 8) return RED;
        if (x >= W - 8 && y < 8) return GREEN;
        if (x < 8 && y >= H - 8) return BLUE;
        if (x == 0 || y == 0 || x == W - 1 || y == H - 1) return WHITE;
        return BLACK;
    default: return (y == x || y == ((x + 32) & 63)) ? YELLOW : BLACK; /* two diagonals: every row and column address is used once */
    }
}
#define PATTERNS 8

/* one byte per column for each row pair: bits 5..0 = R1 G1 B1 R2 G2 B2, ready to write to port A */
static uint8_t frame[H / 2][W];

static void render(unsigned pattern)
{
    for (unsigned r = 0; r < H / 2; r++)
        for (unsigned x = 0; x < W; x++) {
            uint8_t top = pixel(pattern, x, r), bot = pixel(pattern, x, r + H / 2);
            frame[r][x] = (uint8_t)((top << 3) | bot);              /* RGB order matches PA5..PA3 and PA2..PA0 */
        }
}

static inline void clock_pulse(void) { BSRR(GPIOA) = SET(7); BSRR(GPIOA) = SET(7); BSRR(GPIOA) = CLR(7); }

/* Some 64x64 panels use FM6126A-type driver chips, which stay dark until two control registers are
 * written. The sequence is ordinary shifted data with LAT held high for the last 12 (then 13) clocks;
 * panels with plain shift-register drivers ignore it. */
static void fm6126_init(void)
{
    static const uint16_t reg[2] = { 0x7FFF, 0x0040 };
    static const uint8_t latch_clocks[2] = { 12, 13 };
    for (unsigned k = 0; k < 2; k++) {
        BSRR(GPIOB) = CLR(0);
        for (unsigned i = 0; i < W; i++) {
            unsigned bit = (reg[k] >> (15 - (i % 16))) & 1;
            BSRR(GPIOA) = bit ? 0x3Fu : (0x3Fu << 16);
            if (i > (unsigned)(W - latch_clocks[k])) BSRR(GPIOB) = SET(0);
            clock_pulse();
        }
        BSRR(GPIOB) = CLR(0);
    }
}

static void scan(void)
{
    for (unsigned r = 0; r < H / 2; r++) {
        const uint8_t *p = frame[r];
        for (unsigned x = 0; x < W; x++) {
            uint32_t v = p[x];
            BSRR(GPIOA) = v | ((~v & 0x3Fu) << 16);                /* six data lines in one write */
            clock_pulse();
        }
        BSRR(GPIOB) = SET(1);                                       /* LEDs off while the row changes */
        /* row address: A = PB7, B = PB6, C = PB5, D = PB4, E = PB8 */
        uint32_t a = ((r & 1) << 7) | ((r & 2) << 5) | ((r & 4) << 3) | ((r & 8) << 1) | ((r & 16) << 4);
        BSRR(GPIOB) = a | ((~a & 0x1F0u) << 16);
        BSRR(GPIOB) = SET(0); BSRR(GPIOB) = SET(0); BSRR(GPIOB) = CLR(0);   /* latch */
        BSRR(GPIOB) = CLR(1);                                       /* LEDs on */
        delay(ON_TIME);
        BSRR(GPIOB) = SET(1);
    }
}

int main(void)
{
    RCC_AHB1ENR |= 3u;                                              /* clocks for ports A and B */
    (void)RCC_AHB1ENR;

    BSRR(GPIOB) = SET(1) | CLR(0) | CLR(3) | (0x1F0u << 16);        /* OE high (dark) before the pin becomes an output */
    BSRR(GPIOA) = 0xBFu << 16;

    /* Port A: PA0-5 and PA7 outputs, PA15 input with pull-up. PA13/PA14 (SWD) are left alone. */
    MODER(GPIOA)   = (MODER(GPIOA) & ~(0x0FFFu | (3u << 14) | (3u << 30))) | 0x0555u | (1u << 14);
    OSPEEDR(GPIOA) = (OSPEEDR(GPIOA) & ~(0x0FFFu | (3u << 14))) | 0x0555u | (1u << 14);     /* medium edge speed */
    PUPDR(GPIOA)   = (PUPDR(GPIOA) & ~(3u << 30)) | (1u << 30);
    /* Port B: PB0, PB1, PB3..PB8 outputs. PB3 and PB4 are JTAG pins after reset; making them outputs releases them. */
    MODER(GPIOB)   = (MODER(GPIOB) & ~(0x0Fu | (0x0FFFu << 6))) | 0x05u | (0x0555u << 6);
    OSPEEDR(GPIOB) = (OSPEEDR(GPIOB) & ~(0x0Fu | (0x0FFFu << 6))) | 0x05u | (0x0155u << 8);
    PUPDR(GPIOB)  &= ~(0x0Fu | (0x0FFFu << 6));

    SYST_RVR = 16000u - 1;                                          /* 1 ms at 16 MHz */
    SYST_CSR = 7u;

    unsigned pattern = 0;
    render(pattern);
    fm6126_init();

    uint32_t pressed_at = 0;
    int was_down = 0;
    for (;;) {
        scan();
        if (ticks & 512u) BSRR(GPIOB) = SET(3); else BSRR(GPIOB) = CLR(3);
        int down = !(IDR(GPIOA) & (1u << 15));
        if (down && !was_down && ticks - pressed_at > 200u) {      /* new press, 200 ms debounce */
            pressed_at = ticks;
            pattern = (pattern + 1) % PATTERNS;
            render(pattern);
        }
        was_down = down;
    }
}
