/* HUB75 scan with 8 bits per colour (binary-coded modulation).
 *
 * A picture is stored as 8 bit planes. For each row pair and each plane, 64 bytes are clocked into the
 * panel, latched, and the LEDs are lit for a time that doubles with each plane.
 *
 *   TIM2  interrupt at the start of every slot (one row pair, one plane)
 *   TIM3  channel 4 (PB1 = OE) makes one low pulse of the exact width for that plane
 *
 * The data for the next slot is clocked in while the LEDs of the current slot are lit; the panel only
 * takes it over at the latch pulse, which happens after OE has gone high again.
 */
#include "display.h"

#define PLANES      8
#define UNIT_TICKS  48u                 /* OE width of the lowest plane at full brightness, in 1/96 us */
#define MIN_SLOT_US 16u                 /* shortest slot: long enough to clock in 64 pixels */

static uint8_t buf[2][PLANES][H / 2][W];    /* bits 5..0 of each byte = R1 G1 B1 R2 G2 B2 = PA5..PA0 */
static volatile uint8_t front;              /* buffer the interrupt is showing */
static volatile uint8_t swap_request;
static volatile uint16_t oe_ticks[PLANES];
static uint16_t slot_us[PLANES];
static uint8_t flip = 0;
static uint8_t gamma_lut[256];

static unsigned row, plane;                 /* the slot whose data is in the panel's shift registers */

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
    TIM_ARR(TIM2) = slot_us[plane] - 1u;

    /* OE is high here: the previous slot's pulse is always shorter than its slot */
    if (plane == 0) {                       /* row address: A = PB7, B = PB6, C = PB5, D = PB4, E = PB8 */
        uint32_t r = row;
        uint32_t a = ((r & 1u) << 7) | ((r & 2u) << 5) | ((r & 4u) << 3) | ((r & 8u) << 1) | ((r & 16u) << 4);
        BSRR(GPIOB) = a | ((~a & 0x1F0u) << 16);
    }
    BSRR(GPIOB) = SET(0); BSRR(GPIOB) = SET(0); BSRR(GPIOB) = CLR(0);       /* latch */
    uint32_t w = oe_ticks[plane];
    if (w) {
        TIM_ARR(TIM3) = w;
        TIM_CR1(TIM3) = (1u << 3) | 1u;     /* one pulse, start */
    }

    if (++plane == PLANES) {
        plane = 0;
        if (++row == H / 2) {
            row = 0;
            if (swap_request) { front ^= 1u; swap_request = 0; }
        }
    }
    clock_in(buf[front][plane][row]);
}

void display_set_brightness(uint8_t b)
{
    for (unsigned p = 0; p < PLANES; p++) {
        uint32_t w = ((UNIT_TICKS << p) * b) / 255u;
        oe_ticks[p] = (uint16_t)((b && w < 4u) ? 4u : w);
    }
}

void display_set_flip(uint8_t f) { flip = f; }

void display_show(const uint8_t *rgb)
{
    while (swap_request) { }                /* a previous picture is still waiting for the frame boundary */
    uint8_t (*dst)[H / 2][W] = buf[front ^ 1u];
    for (unsigned p = 0; p < PLANES; p++)
        for (unsigned r = 0; r < H / 2; r++)
            for (unsigned x = 0; x < W; x++) dst[p][r][x] = 0;
    for (unsigned y = 0; y < H; y++) {
        unsigned py = (flip & 2u) ? (H - 1 - y) : y;        /* physical row, 0 = top of the panel */
        unsigned r = py & 31u;                              /* row address */
        unsigned shift = py < H / 2 ? 3u : 0u;              /* upper half uses R1 G1 B1, lower half R2 G2 B2 */
        for (unsigned x = 0; x < W; x++) {
            /* with the panel as it sits in the stand, the byte clocked in first lands at the left edge,
             * so no flip is needed; the flip setting is there for a panel mounted the other way up */
            unsigned col = (flip & 1u) ? (W - 1 - x) : x;
            const uint8_t *px = rgb + (y * W + x) * 3;
            unsigned cr = gamma_lut[px[0]], cg = gamma_lut[px[1]], cb = gamma_lut[px[2]];
            for (unsigned p = 0; p < PLANES; p++) {
                unsigned bits = (((cr >> p) & 1u) << 2) | (((cg >> p) & 1u) << 1) | ((cb >> p) & 1u);
                dst[p][r][col] |= (uint8_t)(bits << shift);
            }
        }
    }
    swap_request = 1;
    while (swap_request) { }
}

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
    /* gamma 2.2 without floating point: out = in^2.2 / 255^1.2, by a short integer power series */
    for (unsigned i = 0; i < 256; i++) {
        /* x^2.2 ~= x^2 * x^0.2; x^0.2 from a 17-point table, interpolated */
        static const uint16_t fifth_root[17] = {     /* 1024 * (k/16)^0.2 */
            0, 588, 676, 733, 776, 811, 842, 868, 891, 913, 932, 950, 967, 982, 997, 1011, 1024 };
        unsigned k = i >> 4, f = i & 15u;
        unsigned root = (fifth_root[k] * (16u - f) + fifth_root[k + 1] * f) >> 4;      /* 1024 * (i/256)^0.2 */
        unsigned v = (i * i * root + (255u * 1024u) / 2u) / (255u * 1024u);
        if (i && !v) v = 1;
        gamma_lut[i] = (uint8_t)(v > 255u ? 255u : v);
    }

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

    for (unsigned p = 0; p < PLANES; p++) {
        uint32_t us = (UNIT_TICKS << p) / 96u + 3u;
        slot_us[p] = (uint16_t)(us < MIN_SLOT_US ? MIN_SLOT_US : us);
    }
    display_set_brightness(128);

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
