#include "flash.h"

static uint32_t size_bytes;

/* The chip needs CS high for at least 50 ns between commands; at 96 MHz two register writes are closer than that. */
static inline void cs(int low)
{
    if (low) { BSRR(GPIOB) = CLR(12); __asm volatile("nop\nnop\nnop\nnop"); }
    else { BSRR(GPIOB) = SET(12); for (volatile int i = 0; i < 8; i++) { } }
}

static uint8_t xfer(uint8_t v)
{
    while (!(SPI2_SR & 2u)) { }
    SPI2_DR8 = v;
    while (!(SPI2_SR & 1u)) { }
    return SPI2_DR8;
}

static void cmd_addr(uint8_t c, uint32_t a)
{
    xfer(c); xfer((uint8_t)(a >> 16)); xfer((uint8_t)(a >> 8)); xfer((uint8_t)a);
}

static void write_enable(void) { cs(1); xfer(0x06); cs(0); }

static void wait_ready(void)
{
    cs(1); xfer(0x05);
    while (xfer(0) & 1u) { }
    cs(0);
}

uint32_t flash_init(void)
{
    RCC_AHB1ENR |= 2u;
    RCC_APB1ENR |= 1u << 14;                /* SPI2 */
    (void)RCC_APB1ENR;
    BSRR(GPIOB) = SET(12);
    /* PB12 CS output; PB13 SCK, PB14 MISO, PB15 MOSI alternate function 5 */
    MODER(GPIOB)   = (MODER(GPIOB) & ~(0xFFu << 24)) | (0x01u << 24) | (0x2Au << 26);
    OSPEEDR(GPIOB) = (OSPEEDR(GPIOB) & ~(0xFFu << 24)) | (0xAAu << 24);
    AFRH(GPIOB)    = (AFRH(GPIOB) & ~(0xFFFu << 20)) | (0x555u << 20);
    SPI2_CR1 = (1u << 9) | (1u << 8) | (1u << 6) | (1u << 3) | (1u << 2);     /* software CS, enable, 48 MHz / 4, master, mode 0 */

    cs(1); xfer(0xAB); cs(0);               /* release from power-down, in case */
    for (volatile int i = 0; i < 10000; i++) { }
    cs(1); xfer(0x9F);
    uint32_t id = (uint32_t)xfer(0) << 16; id |= (uint32_t)xfer(0) << 8; id |= xfer(0);
    cs(0);
    uint32_t cap = id & 0xFFu;
    size_bytes = (id != 0 && id != 0xFFFFFFu && cap >= 16 && cap <= 28) ? (1u << cap) : 0;
    return id;
}

uint8_t flash_status(uint8_t which)
{
    static const uint8_t op[3] = { 0x05, 0x35, 0x15 };
    cs(1); xfer(op[(which - 1u) % 3u]); uint8_t v = xfer(0); cs(0);
    return v;
}

uint32_t flash_size(void) { return size_bytes; }

void flash_read(uint32_t addr, uint8_t *dst, uint32_t len)
{
    cs(1); cmd_addr(0x03, addr);
    while (len--) *dst++ = xfer(0);
    cs(0);
}

void flash_erase_sector(uint32_t addr)
{
    write_enable();
    cs(1); cmd_addr(0x20, addr); cs(0);
    wait_ready();
}

void flash_write(uint32_t addr, const uint8_t *src, uint32_t len)
{
    while (len) {
        uint32_t n = 256u - (addr & 255u);
        if (n > len) n = len;
        write_enable();
        cs(1); cmd_addr(0x02, addr);
        for (uint32_t i = 0; i < n; i++) xfer(src[i]);
        cs(0);
        wait_ready();
        addr += n; src += n; len -= n;
    }
}
