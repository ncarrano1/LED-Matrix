#ifndef FLASH_H
#define FLASH_H
#include "hw.h"
/* W25Q-series SPI flash on SPI2 */
uint32_t flash_init(void);                              /* returns the JEDEC id (0xEF4018 for W25Q128), 0 or 0xFFFFFF if absent */
uint32_t flash_size(void);                              /* bytes */
uint8_t flash_status(uint8_t which);                    /* status register 1, 2 or 3 */
void flash_read(uint32_t addr, uint8_t *dst, uint32_t len);
void flash_erase_sector(uint32_t addr);                 /* 4 KiB */
void flash_write(uint32_t addr, const uint8_t *src, uint32_t len);   /* into erased space, any length */
#endif
