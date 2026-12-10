/* HUB75 scan with 10 bits per colour.
 *
 * A picture is stored as 10 bit planes of linear light. For each row pair the firmware goes through nine
 * slots; in each it clocks 64 bytes into the panel, latches them, and lights the row for a set time.
 *
 *   slots 1..8  bits 2..9, lit for 0.5, 1, 2 ... 64 us (doubling)
 *   slot 0      the two lowest bits, also 0.5 us, but shared over four frames: bit 1 is shown in two of
 *               them and bit 0 in one, so on average they count for a half and a quarter of bit 2
 *
 *   TIM2  interrupt at the start of every slot
 *   TIM3  channel 4 (PB1 = OE) makes one low pulse of the exact width for that slot
 *
 * The data for the next slot is clocked in while the LEDs of the current slot are lit; the panel only
 * takes it over at the latch pulse, which happens after OE has gone high again.
 *
 * Brightness and colour balance scale the pixel values, not the pulse widths. The pulses always have
 * their full width, because very short OE pulses are not reproduced accurately by the panel's drivers.
 */
#include "display.h"
#include "gamma_table.h"

#define BITS        10
#define SLOTS       9
#define UNIT_TICKS  48u                 /* shortest OE pulse, in 1/96 us */
#define MIN_SLOT_US 16u                 /* shortest slot: long enough to clock in 64 pixels */

static uint8_t buf[2][BITS][H / 2][W];      /* bits 5..0 of each byte = R1 G1 B1 R2 G2 B2 = PA5..PA0 */
static volatile uint8_t front;              /* buffer the interrupt is showing */
static volatile uint8_t swap_request;
static uint16_t oe_ticks[SLOTS], slot_us[SLOTS];
static uint8_t flip, bright = 50, balance[3] = { 100, 100, 100 };
static uint16_t lut[3][256];                /* sRGB byte -> 10-bit linear, with brightness and balance applied */

static unsigned row, slot;                  /* the slot whose data is in the panel's shift registers */
static volatile uint32_t frame;             /* refreshes since power-up */

/* How the 64 bytes of a row are clocked into the panel.
 *
 * By hand (clock_in below): the interrupt writes each byte and toggles the clock itself. Simple, but it
 * keeps the processor busy for about 40 % of all time.
 *
 * By hardware (shift_start): TIM1 makes exactly 64 clock pulses on PA7 and, just after the start of each
 * one, asks DMA2 to copy the next byte to the six data pins. The interrupt only starts it off. This is
 * used if a self-test at start-up shows it working; otherwise the firmware carries on by hand. */
static uint8_t use_dma, selftest[4];       /* self-test: clock edges seen, wrong bytes, bytes left unsent, timer running / clock left high */
#define SHIFT_PERIOD 16u        /* timer ticks of 1/96 us per pixel: 6 MHz */
#define SHIFT_RISE   10u        /* the clock goes high this many ticks in; the data changes at about tick 5 */

static inline void shift_start(const uint8_t *p)
{
    DMA2_LIFCR = 0x3Du << 16;                   /* clear stream 2's flags */
    DMA2_S2M0AR = (uint32_t)p;
    DMA2_S2NDTR = W;
    DMA2_S2CR |= 1u;                            /* it switches itself off after the 64th byte */
    TIM_CR1(TIM1) = (1u << 3) | 1u;             /* one burst, start */
}

static inline void clock_in(const uint8_t *p)
{
    for (unsigned i = 0; i < W; i++) {
        uint8_t v = p[i];
        ODR8(GPIOA) = v;                    /* data, clock low */
        __asm volatile("nop\nnop\nnop");
        ODR8(GPIOA) = v | 0x80u;            /* clock high: the panel samples here */
        __asm volatile("nop\nnop\nnop");
    }
    ODR8(GPIOA) = 0;
}

void TIM2_IRQHandler(void)
{
    TIM_SR(TIM2) = 0;
    TIM_ARR(TIM2) = slot_us[slot] - 1u;

    /* OE is high here: the previous slot's pulse is always shorter than its slot */
    if (slot == 0) {                        /* row address: A = PB7, B = PB6, C = PB5, D = PB4, E = PB8 */
        uint32_t r = row;
        uint32_t a = ((r & 1u) << 7) | ((r & 2u) << 5) | ((r & 4u) << 3) | ((r & 8u) << 1) | ((r & 16u) << 4);
        BSRR(GPIOB) = a | ((~a & 0x1F0u) << 16);
    }
    BSRR(GPIOB) = SET(0); BSRR(GPIOB) = SET(0); BSRR(GPIOB) = CLR(0);       /* latch */
    if (slot != 0 || (frame & 3u) != 3u) {  /* in every fourth frame slot 0 stays dark */
        TIM_ARR(TIM3) = oe_ticks[slot];
        TIM_CR1(TIM3) = (1u << 3) | 1u;     /* one pulse, start */
    }

    if (++slot == SLOTS) {
        slot = 0;
        if (++row == H / 2) {
            row = 0;
            frame++;
            if (swap_request) { front ^= 1u; swap_request = 0; }
        }
    }
    /* slot 0 carries bit 1 in frames 0 and 2, bit 0 in frame 1 */
    unsigned bit = slot ? slot + 1u : ((frame & 1u) ? 0u : 1u);
    if (use_dma) shift_start(buf[front][bit][row]); else clock_in(buf[front][bit][row]);
}

static void build_lut(void)
{
    for (unsigned c = 0; c < 3; c++)
        for (unsigned v = 0; v < 256; v++) {
            uint32_t x = (uint32_t)srgb_to_linear[v] * bright / 100u;       /* 16 bits */
            x = x * balance[c] / 100u;
            x = (x + 32u) >> 6;                                             /* 10 bits */
            lut[c][v] = (uint16_t)(x > 1023u ? 1023u : x);
        }
}

void display_set_brightness(uint8_t percent) { bright = percent > 100 ? 100 : percent; build_lut(); }

void display_set_balance(uint8_t r, uint8_t g, uint8_t b)
{
    balance[0] = r > 100 ? 100 : r; balance[1] = g > 100 ? 100 : g; balance[2] = b > 100 ? 100 : b;
    build_lut();
}

void display_set_flip(uint8_t f) { flip = f; }

void display_prepare(const uint8_t *rgb)
{
    while (swap_request) { }                /* a previous picture is still waiting for the frame boundary */
    uint8_t (*dst)[H / 2][W] = buf[front ^ 1u];
    /* One byte in each bit plane holds a pixel from the upper half of the panel (R1 G1 B1) and the pixel 32
     * rows below it (R2 G2 B2), so the two are handled together and each byte is written once.
     * With the panel as it sits in the stand, the byte clocked in first lands at the left edge, so no flip
     * is needed; the flip setting is there for a panel mounted the other way up. */
    for (unsigned r = 0; r < H / 2; r++) {
        unsigned yt = (flip & 2u) ? (H - 1 - r) : r, yb = (flip & 2u) ? (H / 2 - 1 - r) : r + H / 2;
        const uint8_t *top = rgb + yt * W * 3, *bot = rgb + yb * W * 3;
        for (unsigned col = 0; col < W; col++) {
            unsigned x = (flip & 1u) ? (W - 1 - col) : col;
            const uint8_t *t = top + x * 3, *b = bot + x * 3;
            /* the three 10-bit colour values side by side in one word: blue, green, red from the bottom */
            uint32_t wt = (uint32_t)lut[2][t[2]] | ((uint32_t)lut[1][t[1]] << 10) | ((uint32_t)lut[0][t[0]] << 20);
            uint32_t wb = (uint32_t)lut[2][b[2]] | ((uint32_t)lut[1][b[1]] << 10) | ((uint32_t)lut[0][b[0]] << 20);
            for (unsigned p = 0; p < BITS; p++) {
                uint32_t a = (wt >> p) & 0x00100401u, c = (wb >> p) & 0x00100401u;     /* bit p of each colour */
                a = (a | (a >> 9) | (a >> 18)) & 7u;                                    /* gathered into R G B */
                c = (c | (c >> 9) | (c >> 18)) & 7u;
                dst[p][r][col] = (uint8_t)((a << 3) | c);
            }
        }
    }
}

uint32_t display_refresh_count(void) { return frame; }

/* The prepared picture goes up at the start of refresh number `refresh`. This returns as soon as that is
 * arranged, one refresh early, so the caller can get on with drawing the next picture meanwhile. */
void display_present(uint32_t refresh)
{
    while ((int32_t)(frame + 1u - refresh) < 0) { }
    swap_request = 1;
}

void display_show(const uint8_t *rgb)
{
    display_prepare(rgb);
    swap_request = 1;
    while (swap_request) { }
}

/* Set TIM1 and DMA2 up for shift_start, then prove it works before trusting the picture to it: run one
 * burst slowly enough to watch, and check that PA7 rises exactly 64 times with the right byte on the data
 * pins each time. OE is high throughout and nothing is latched, so the panel stays dark. */
static int shift_selftest(void)
{
    static uint8_t pattern[W];
    for (unsigned i = 0; i < W; i++) pattern[i] = (uint8_t)((i * 37u + 11u) & 0x3Fu);

    RCC_APB2ENR |= 1u;                          /* TIM1 */
    RCC_AHB1ENR |= 1u << 22;                    /* DMA2 */
    (void)RCC_AHB1ENR;
    DMA2_S2CR = 0;
    while (DMA2_S2CR & 1u) { }
    DMA2_S2PAR = GPIOA + 0x14u;                 /* the low byte of port A's output register */
    DMA2_S2CR = (6u << 25) | (3u << 16) | (1u << 10) | (1u << 6);      /* TIM1_CH2 request, high priority, step through memory, memory to pin */

    /* PA7 = TIM1_CH1N (AF1): low for the first SHIFT_RISE ticks of each period, then high */
    TIM_CR1(TIM1)   = 0;
    TIM_ARR(TIM1)   = SHIFT_PERIOD - 1u;
    TIM_RCR(TIM1)   = W - 1u;                   /* the burst is 64 periods long */
    TIM_CCR1(TIM1)  = SHIFT_RISE;
    TIM_CCR2(TIM1)  = 1;                        /* the data request comes one tick into each period */
    TIM_CCMR1(TIM1) = 7u << 4;                  /* channel 1: PWM mode 2, low until the compare value and high after it */
    TIM_CCER(TIM1)  = 1u << 2;                  /* the CH1N pin on. With the main CH1 output off it follows the PWM directly, not inverted */
    TIM_BDTR(TIM1)  = 1u << 15;                 /* outputs enabled */
    TIM_DIER(TIM1)  = 1u << 10;                 /* channel 2 compare makes the DMA request */
    TIM_PSC(TIM1)   = 9599;                     /* for the test: 100 us a tick, so a period is 1.6 ms */
    TIM_EGR(TIM1)   = 1;
    TIM_SR(TIM1)    = 0;
    AFRL(GPIOA)     = (AFRL(GPIOA) & ~(0xFu << 28)) | (1u << 28);
    MODER(GPIOA)    = (MODER(GPIOA) & ~(3u << 14)) | (2u << 14);

    shift_start(pattern);
    unsigned edges = 0, wrong = 0, last = 0;
    uint32_t t0 = ticks;
    while (ticks - t0 < 250u) {
        unsigned now = (IDR(GPIOA) >> 7) & 1u;
        if (now && !last) {                     /* the clock just rose: the data pins must already hold this byte */
            if (edges >= W || (ODR(GPIOA) & 0x3Fu) != pattern[edges]) wrong++;
            edges++;
        }
        last = now;
        if (!(TIM_CR1(TIM1) & 1u) && edges) break;      /* the timer has stopped itself */
    }
    int ok = edges == W && !wrong && DMA2_S2NDTR == 0 && !(TIM_CR1(TIM1) & 1u) && !((IDR(GPIOA) >> 7) & 1u);
    selftest[0] = (uint8_t)edges; selftest[1] = (uint8_t)wrong; selftest[2] = (uint8_t)DMA2_S2NDTR;
    selftest[3] = (uint8_t)(((TIM_CR1(TIM1) & 1u) << 1) | ((IDR(GPIOA) >> 7) & 1u));
    TIM_CR1(TIM1) = 0;
    DMA2_S2CR &= ~1u;
    TIM_PSC(TIM1) = 0;                          /* full speed from now on */
    TIM_EGR(TIM1) = 1;
    TIM_SR(TIM1)  = 0;
    ODR8(GPIOA) = 0;
    if (!ok) {                                  /* hand PA7 back to the plain output it was */
        MODER(GPIOA) = (MODER(GPIOA) & ~(3u << 14)) | (1u << 14);
        TIM_BDTR(TIM1) = 0;
    }
    return ok;
}

int display_uses_dma(void) { return use_dma; }
const uint8_t *display_selftest(void) { return selftest; }

/* Some 64x64 panels use FM6126A-type drivers, which stay dark until two registers are written.
 * Panels with plain shift-register drivers ignore this. */
static void fm6126_init(void)
{
    static const uint16_t reg[2] = { 0x7FFF, 0x0040 };
    static const uint8_t latch_clocks[2] = { 12, 13 };
    for (unsigned k = 0; k < 2; k++) {
        BSRR(GPIOB) = CLR(0);
        for (unsigned i = 0; i < W; i++) {
            unsigned bit = (reg[k] >> (15 - (i % 16))) & 1u;
            ODR8(GPIOA) = bit ? 0x3Fu : 0;
            if (i > (unsigned)(W - latch_clocks[k])) BSRR(GPIOB) = SET(0);
            for (volatile int d = 0; d < 4; d++) { }
            ODR8(GPIOA) = (bit ? 0x3Fu : 0) | 0x80u;
            for (volatile int d = 0; d < 4; d++) { }
        }
        ODR8(GPIOA) = 0;
        BSRR(GPIOB) = CLR(0);
    }
}

void display_init(void)
{
    build_lut();

    RCC_AHB1ENR |= 3u;
    RCC_APB1ENR |= 3u;                      /* TIM2, TIM3 */
    (void)RCC_APB1ENR;

    BSRR(GPIOB) = SET(1) | CLR(0) | (0x1F0u << 16);
    ODR8(GPIOA) = 0;
    /* PA0-5 data and PA7 clock: outputs, fast edges */
    MODER(GPIOA)   = (MODER(GPIOA) & ~(0x0FFFu | (3u << 14))) | 0x0555u | (1u << 14);
    OSPEEDR(GPIOA) = (OSPEEDR(GPIOA) & ~(0x0FFFu | (3u << 14))) | 0x0AAAu | (2u << 14);
    /* PB0 latch, PB4..PB8 address: outputs. PB1 = OE stays a plain output, high, until the timer takes it. */
    MODER(GPIOB)   = (MODER(GPIOB) & ~(0x0Fu | (0x03FFu << 8))) | 0x05u | (0x0155u << 8);
    OSPEEDR(GPIOB) = (OSPEEDR(GPIOB) & ~(0x0Fu | (0x03FFu << 8))) | 0x0Au | (0x0155u << 8);
    PUPDR(GPIOB)  &= ~(0x0Fu | (0x03FFu << 8));

    fm6126_init();
    use_dma = (uint8_t)shift_selftest();

    for (unsigned s = 0; s < SLOTS; s++) {
        uint32_t ticks_ = s ? (UNIT_TICKS << (s - 1u)) : UNIT_TICKS;
        uint32_t us = ticks_ / 96u + 3u;
        oe_ticks[s] = (uint16_t)ticks_;
        slot_us[s] = (uint16_t)(us < MIN_SLOT_US ? MIN_SLOT_US : us);
    }

    /* TIM3 channel 4 on PB1 (AF2): PWM mode 2, active low, one-pulse. Idle (counter stopped at 0) = OE high.
     * The pulse runs from CNT = 1 to CNT = ARR, so its width is ARR ticks of 1/96 us. */
    TIM_PSC(TIM3)   = 0;
    TIM_CCR4(TIM3)  = 1;
    TIM_ARR(TIM3)   = 100;
    TIM_CCMR2(TIM3) = 7u << 12;
    TIM_CCER(TIM3)  = (1u << 12) | (1u << 13);
    TIM_EGR(TIM3)   = 1;
    TIM_CR1(TIM3)   = 0;
    AFRL(GPIOB)     = (AFRL(GPIOB) & ~(0xFu << 4)) | (2u << 4);
    MODER(GPIOB)    = (MODER(GPIOB) & ~(3u << 2)) | (2u << 2);

    /* TIM2: 1 us ticks, interrupt at the start of every slot */
    TIM_PSC(TIM2)  = 95;
    TIM_ARR(TIM2)  = MIN_SLOT_US - 1u;
    TIM_EGR(TIM2)  = 1;
    TIM_SR(TIM2)   = 0;
    TIM_DIER(TIM2) = 1;
    NVIC_IPR(IRQ_TIM2) = 0x00;              /* highest priority: the picture must not jitter */
    NVIC_ISER(0) = 1u << IRQ_TIM2;
    TIM_CR1(TIM2)  = 1;
}
