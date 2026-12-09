/* Minimal USB device stack for the STM32F411's OTG_FS core: one configuration, CDC-ACM.
 * EP0 control, EP1 OUT/IN bulk data, EP2 IN interrupt (never used, but the class needs it).
 * VBUS sensing is disabled: PA9 is only a divider input on this board. */
#include "usb.h"

#define USB(o)        REG(0x50000000u + (o))
#define GAHBCFG       USB(0x008)
#define GUSBCFG       USB(0x00C)
#define GRSTCTL       USB(0x010)
#define GINTSTS       USB(0x014)
#define GINTMSK       USB(0x018)
#define GRXSTSP       USB(0x020)
#define GRXFSIZ       USB(0x024)
#define DIEPTXF0      USB(0x028)
#define GCCFG         USB(0x038)
#define DIEPTXF(n)    USB(0x104 + 4 * ((n) - 1))
#define DCFG          USB(0x800)
#define DCTL          USB(0x804)
#define DIEPMSK       USB(0x810)
#define DOEPMSK       USB(0x814)
#define DAINT         USB(0x818)
#define DAINTMSK      USB(0x81C)
#define DIEPCTL(n)    USB(0x900 + 0x20 * (n))
#define DIEPINT(n)    USB(0x908 + 0x20 * (n))
#define DIEPTSIZ(n)   USB(0x910 + 0x20 * (n))
#define DOEPCTL(n)    USB(0xB00 + 0x20 * (n))
#define DOEPINT(n)    USB(0xB08 + 0x20 * (n))
#define DOEPTSIZ(n)   USB(0xB10 + 0x20 * (n))
#define PCGCCTL       USB(0xE00)
#define FIFO(n)       USB(0x1000 + 0x1000 * (n))

#define EPENA  (1u << 31)
#define SD0PID (1u << 28)
#define SNAK   (1u << 27)
#define CNAK   (1u << 26)
#define STALL  (1u << 21)
#define USBAEP (1u << 15)

#define RX_RING 4096u
static uint8_t ring[RX_RING];
static volatile uint32_t ring_head, ring_tail;          /* head: written by the interrupt; tail: read by main */
static volatile uint8_t out_armed, configured, tx_busy;

static uint8_t setup[8];
static const uint8_t *ep0_ptr;
static uint16_t ep0_left;
static uint8_t ep0_zlp, ep0_out_expected;
static uint8_t ep0_buf[16];
static uint8_t line_coding[7] = { 0x00, 0xC2, 0x01, 0x00, 0, 0, 8 };     /* 115200 8N1; ignored */

static const uint8_t dev_desc[18] = {
    18, 1, 0x00, 0x02, 0x02, 0x00, 0x00, 64,
    0x09, 0x12, 0x01, 0x00,                 /* 1209:0001, the pid.codes test id for private use */
    0x00, 0x01, 1, 2, 3, 1 };
static const uint8_t cfg_desc[67] = {
    9, 2, 67, 0, 2, 1, 0, 0xC0, 50,
    9, 4, 0, 0, 1, 0x02, 0x02, 0x01, 0,
    5, 0x24, 0x00, 0x10, 0x01,
    5, 0x24, 0x01, 0x00, 0x01,
    4, 0x24, 0x02, 0x02,
    5, 0x24, 0x06, 0x00, 0x01,
    7, 5, 0x82, 0x03, 8, 0, 16,
    9, 4, 1, 0, 2, 0x0A, 0x00, 0x00, 0,
    7, 5, 0x01, 0x02, 64, 0, 0,
    7, 5, 0x81, 0x02, 64, 0, 0 };
static const char *const strings[] = { 0, "led_matrix_driver", "LED matrix driver", 0 };
static uint8_t str_buf[64];

static uint32_t ring_free(void) { return RX_RING - 1u - ((ring_head - ring_tail) & (RX_RING - 1u)); }

static void fifo_write(unsigned ep, const uint8_t *p, unsigned len)
{
    for (unsigned i = 0; i < len; i += 4) {
        uint32_t w = 0;
        for (unsigned k = 0; k < 4 && i + k < len; k++) w |= (uint32_t)p[i + k] << (8 * k);
        FIFO(ep) = w;
    }
}

static void in_packet(unsigned ep, const uint8_t *p, unsigned len)
{
    DIEPTSIZ(ep) = (1u << 19) | len;
    DIEPCTL(ep) |= EPENA | CNAK;
    fifo_write(ep, p, len);
}

static void ep0_out_arm(void)
{
    DOEPTSIZ(0) = (3u << 29) | (1u << 19) | 64u;
    DOEPCTL(0) |= EPENA | CNAK;
}

static void ep0_send_next(void)
{
    unsigned n = ep0_left > 64 ? 64 : ep0_left;
    in_packet(0, ep0_ptr, n);
    ep0_ptr += n; ep0_left -= (uint16_t)n;
}

static void ep0_send(const uint8_t *p, unsigned len)
{
    unsigned want = setup[6] | (setup[7] << 8);
    if (len > want) len = want;
    ep0_ptr = p; ep0_left = (uint16_t)len;
    ep0_zlp = (len < want) && len && (len % 64 == 0);
    ep0_send_next();
}

static void ep0_status(void) { ep0_left = 0; ep0_zlp = 0; in_packet(0, 0, 0); }

static void ep0_stall(void) { DIEPCTL(0) |= STALL; DOEPCTL(0) |= STALL; }

static void out1_arm(void)
{
    DOEPTSIZ(1) = (1u << 19) | 64u;
    DOEPCTL(1) |= EPENA | CNAK;
    out_armed = 1;
}

static void set_configuration(void)
{
    DIEPCTL(1) = USBAEP | (2u << 18) | (1u << 22) | SD0PID | SNAK | 64u;
    DIEPCTL(2) = USBAEP | (3u << 18) | (2u << 22) | SD0PID | SNAK | 8u;
    DOEPCTL(1) = USBAEP | (2u << 18) | SD0PID | 64u;
    DAINTMSK |= (1u << 1) | (1u << 17);
    tx_busy = 0;
    configured = 1;
    if (ring_free() >= 64) out1_arm();
}

static void handle_setup(void)
{
    unsigned type = setup[0] & 0x60u, req = setup[1];
    unsigned value = setup[2] | (setup[3] << 8), length = setup[6] | (setup[7] << 8);
    ep0_out_expected = 0;
    if (type == 0x00) {                                 /* standard */
        switch (req) {
        case 0:  ep0_buf[0] = (setup[0] & 0x1Fu) == 0 ? 1 : 0; ep0_buf[1] = 0; ep0_send(ep0_buf, 2); break;
        case 5:  DCFG = (DCFG & ~(0x7Fu << 4)) | ((value & 0x7Fu) << 4); ep0_status(); break;
        case 6:
            if ((value >> 8) == 1) ep0_send(dev_desc, sizeof dev_desc);
            else if ((value >> 8) == 2) ep0_send(cfg_desc, sizeof cfg_desc);
            else if ((value >> 8) == 3 && (value & 0xFFu) <= 3) {
                unsigned idx = value & 0xFFu, n = 2;
                if (idx == 0) { str_buf[2] = 0x09; str_buf[3] = 0x04; n = 4; }
                else if (idx == 3) {                    /* serial number from the chip's unique id */
                    uint32_t id = REG(0x1FFF7A10u) ^ REG(0x1FFF7A14u) ^ REG(0x1FFF7A18u);
                    for (int k = 7; k >= 0; k--) { str_buf[n++] = "0123456789ABCDEF"[(id >> (4 * k)) & 15u]; str_buf[n++] = 0; }
                } else {
                    for (const char *s = strings[idx]; *s && n < sizeof str_buf - 1; s++) { str_buf[n++] = (uint8_t)*s; str_buf[n++] = 0; }
                }
                str_buf[0] = (uint8_t)n; str_buf[1] = 3;
                ep0_send(str_buf, n);
            } else ep0_stall();
            break;
        case 8:  ep0_buf[0] = configured; ep0_send(ep0_buf, 1); break;
        case 9:  if (value) set_configuration(); else configured = 0; ep0_status(); break;
        case 10: ep0_buf[0] = 0; ep0_send(ep0_buf, 1); break;
        case 1: case 3: case 11: ep0_status(); break;
        default: ep0_stall();
        }
    } else if (type == 0x20) {                          /* CDC class */
        if (req == 0x21) ep0_send(line_coding, 7);
        else if (req == 0x20 && length) ep0_out_expected = 1;       /* 7 bytes of line coding follow */
        else if (length == 0) ep0_status();
        else ep0_stall();
    } else ep0_stall();
    ep0_out_arm();
}

static void bus_reset(void)
{
    for (unsigned i = 0; i < 4; i++) DOEPCTL(i) |= SNAK;
    DAINTMSK = (1u << 0) | (1u << 16);
    DOEPMSK = (1u << 3) | (1u << 0);
    DIEPMSK = (1u << 3) | (1u << 0);
    DCFG &= ~(0x7Fu << 4);
    configured = 0; out_armed = 0; tx_busy = 0;
    ep0_out_arm();
}

void OTG_FS_IRQHandler(void)
{
    uint32_t st = GINTSTS & GINTMSK;

    if (st & (1u << 12)) { GINTSTS = 1u << 12; bus_reset(); }
    if (st & (1u << 13)) {                              /* enumeration done: EP0 max packet 64 */
        GINTSTS = 1u << 13;
        DIEPCTL(0) &= ~3u;
        DCTL |= 1u << 8;
    }
    while (GINTSTS & (1u << 4)) {                       /* receive FIFO not empty */
        uint32_t s = GRXSTSP;
        unsigned ep = s & 15u, cnt = (s >> 4) & 0x7FFu, pk = (s >> 17) & 15u;
        if (pk == 6) {                                  /* SETUP packet */
            uint32_t a = FIFO(0), b = FIFO(0);
            for (int k = 0; k < 4; k++) { setup[k] = (uint8_t)(a >> (8 * k)); setup[4 + k] = (uint8_t)(b >> (8 * k)); }
        } else if (pk == 2 && cnt) {                    /* OUT data */
            for (unsigned i = 0; i < cnt; i += 4) {
                uint32_t w = FIFO(0);
                for (unsigned k = 0; k < 4 && i + k < cnt; k++) {
                    uint8_t v = (uint8_t)(w >> (8 * k));
                    if (ep == 1) { ring[ring_head] = v; ring_head = (ring_head + 1u) & (RX_RING - 1u); }
                    else if (ep == 0 && i + k < sizeof ep0_buf) ep0_buf[i + k] = v;
                }
            }
        }
    }
    if (st & (1u << 19)) {                              /* OUT endpoint interrupt */
        uint32_t d = DAINT >> 16;
        if (d & 1u) {
            uint32_t e = DOEPINT(0) & (DOEPMSK | (1u << 5) | (1u << 15)); DOEPINT(0) = e;
            if (e & (1u << 3)) handle_setup();
            else if (e & 1u) {
                if (ep0_out_expected) {
                    for (int k = 0; k < 7; k++) line_coding[k] = ep0_buf[k];
                    ep0_out_expected = 0;
                    ep0_status();
                }
                ep0_out_arm();
            }
        }
        if (d & 2u) {
            uint32_t e = DOEPINT(1); DOEPINT(1) = e;
            if (e & 1u) { out_armed = 0; if (ring_free() >= 64) out1_arm(); }
        }
    }
    if (st & (1u << 18)) {                              /* IN endpoint interrupt */
        uint32_t d = DAINT & 0xFFFFu;
        if (d & 1u) {
            uint32_t e = DIEPINT(0); DIEPINT(0) = e;
            if (e & 1u) {
                if (ep0_left) ep0_send_next();
                else if (ep0_zlp) { ep0_zlp = 0; in_packet(0, 0, 0); }
            }
        }
        if (d & 2u) {
            uint32_t e = DIEPINT(1); DIEPINT(1) = e;
            if (e & 1u) tx_busy = 0;
        }
        if (d & 4u) { DIEPINT(2) = DIEPINT(2); }
    }
}

static void irq_off(void) { NVIC_ICER(IRQ_OTG_FS / 32) = 1u << (IRQ_OTG_FS % 32); __asm volatile("dsb\nisb"); }
static void irq_on(void)  { NVIC_ISER(IRQ_OTG_FS / 32) = 1u << (IRQ_OTG_FS % 32); }

int usb_configured(void) { return configured; }

uint32_t usb_available(void) { return (ring_head - ring_tail) & (RX_RING - 1u); }

uint32_t usb_read(uint8_t *dst, uint32_t max)
{
    uint32_t n = 0;
    while (n < max && ring_tail != ring_head) {
        dst[n++] = ring[ring_tail];
        ring_tail = (ring_tail + 1u) & (RX_RING - 1u);
    }
    if (n && configured && !out_armed) {                /* there is room again: let the host send more */
        irq_off();
        if (!out_armed && ring_free() >= 64) out1_arm();
        irq_on();
    }
    return n;
}

int usb_write(const uint8_t *src, uint32_t len)
{
    int need_zlp = len && (len % 64 == 0);
    while (len || need_zlp) {
        uint32_t n = len > 64 ? 64 : len;
        uint32_t t0 = ticks;
        while (tx_busy) {
            if (!configured || ticks - t0 > 1000u) { tx_busy = 0; return -1; }
        }
        if (!configured) return -1;
        irq_off();
        tx_busy = 1;
        in_packet(1, src, n);
        irq_on();
        if (!n) need_zlp = 0;
        src += n; len -= n;
    }
    return 0;
}

void usb_init(void)
{
    RCC_AHB1ENR |= 1u;
    RCC_AHB2ENR |= 1u << 7;
    (void)RCC_AHB2ENR;
    /* PA11 D-, PA12 D+: alternate function 10 */
    MODER(GPIOA)   = (MODER(GPIOA) & ~(0xFu << 22)) | (0xAu << 22);
    OSPEEDR(GPIOA) |= 0xFu << 22;
    AFRH(GPIOA)    = (AFRH(GPIOA) & ~(0xFFu << 12)) | (0xAAu << 12);
    /* PA9 VBUS divider: plain input */
    MODER(GPIOA)  &= ~(3u << 18);

    while (!(GRSTCTL & (1u << 31))) { }
    GUSBCFG |= 1u << 6;                                 /* full-speed serial transceiver */
    GRSTCTL |= 1u;                                      /* core soft reset */
    while (GRSTCTL & 1u) { }
    while (!(GRSTCTL & (1u << 31))) { }
    GCCFG = (1u << 16) | (1u << 21);                    /* transceiver on, no VBUS sensing */
    GUSBCFG = (GUSBCFG & ~((0xFu << 10) | (1u << 29))) | (6u << 10) | (1u << 30) | (1u << 6);   /* device mode, turnaround 6 */
    delay_ms(30);
    PCGCCTL = 0;
    DCTL |= 1u << 1;                                    /* stay disconnected while setting up */
    DCFG = (DCFG & ~3u) | 3u;                           /* full speed */

    GRXFSIZ  = 128;
    DIEPTXF0 = (32u << 16) | 128u;
    DIEPTXF(1) = (64u << 16) | 160u;
    DIEPTXF(2) = (16u << 16) | 224u;
    GRSTCTL = (0x10u << 6) | (1u << 5);                 /* flush all transmit FIFOs */
    while (GRSTCTL & (1u << 5)) { }
    GRSTCTL = 1u << 4;                                  /* flush the receive FIFO */
    while (GRSTCTL & (1u << 4)) { }

    DIEPMSK = 0; DOEPMSK = 0; DAINTMSK = 0;
    for (unsigned i = 0; i < 4; i++) { DIEPINT(i) = 0xFFu; DOEPINT(i) = 0xFFu; }
    GINTSTS = 0xFFFFFFFFu;
    GINTMSK = (1u << 4) | (1u << 12) | (1u << 13) | (1u << 18) | (1u << 19);
    GAHBCFG = 1u;
    NVIC_IPR(IRQ_OTG_FS) = 0x40;
    irq_on();
    DCTL &= ~(1u << 1);                                 /* connect: pull D+ high */
}
