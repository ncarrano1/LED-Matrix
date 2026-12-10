/* Register definitions for the parts of the STM32F411 this firmware uses. No vendor headers. */
#ifndef HW_H
#define HW_H
#include <stdint.h>
#include <stddef.h>

#define REG(a)      (*(volatile uint32_t *)(a))
#define REG8(a)     (*(volatile uint8_t *)(a))

/* RCC, FLASH */
#define RCC_CR        REG(0x40023800u)
#define RCC_PLLCFGR   REG(0x40023804u)
#define RCC_CFGR      REG(0x40023808u)
#define RCC_AHB1ENR   REG(0x40023830u)
#define RCC_AHB2ENR   REG(0x40023834u)
#define RCC_APB1ENR   REG(0x40023840u)
#define RCC_APB2ENR   REG(0x40023844u)
#define FLASH_ACR     REG(0x40023C00u)

/* GPIO */
#define GPIOA 0x40020000u
#define GPIOB 0x40020400u
#define MODER(p)    REG((p) + 0x00u)
#define OSPEEDR(p)  REG((p) + 0x08u)
#define PUPDR(p)    REG((p) + 0x0Cu)
#define IDR(p)      REG((p) + 0x10u)
#define ODR(p)      REG((p) + 0x14u)
#define ODR8(p)     REG8((p) + 0x14u)       /* low byte of the output register: pins 0..7 only */
#define BSRR(p)     REG((p) + 0x18u)
#define AFRL(p)     REG((p) + 0x20u)
#define AFRH(p)     REG((p) + 0x24u)
#define SET(n)      (1u << (n))
#define CLR(n)      (1u << ((n) + 16))

/* Timers */
#define TIM2 0x40000000u
#define TIM3 0x40000400u
#define TIM_CR1(t)   REG((t) + 0x00u)
#define TIM_DIER(t)  REG((t) + 0x0Cu)
#define TIM_SR(t)    REG((t) + 0x10u)
#define TIM_EGR(t)   REG((t) + 0x14u)
#define TIM_CCMR2(t) REG((t) + 0x1Cu)
#define TIM_CCER(t)  REG((t) + 0x20u)
#define TIM_CNT(t)   REG((t) + 0x24u)
#define TIM_PSC(t)   REG((t) + 0x28u)
#define TIM_ARR(t)   REG((t) + 0x2Cu)
#define TIM_CCR4(t)  REG((t) + 0x40u)

/* TIM1 (advanced timer) and DMA2 stream 2, which TIM1's channel 2 can trigger */
#define TIM1 0x40010000u
#define TIM_CCMR1(t) REG((t) + 0x18u)
#define TIM_RCR(t)   REG((t) + 0x30u)
#define TIM_CCR1(t)  REG((t) + 0x34u)
#define TIM_CCR2(t)  REG((t) + 0x38u)
#define TIM_BDTR(t)  REG((t) + 0x44u)
#define DMA2_LIFCR   REG(0x40026408u)
#define DMA2_S2CR    REG(0x40026440u)
#define DMA2_S2NDTR  REG(0x40026444u)
#define DMA2_S2PAR   REG(0x40026448u)
#define DMA2_S2M0AR  REG(0x4002644Cu)

/* SPI2 */
#define SPI2_CR1  REG(0x40003800u)
#define SPI2_SR   REG(0x40003808u)
#define SPI2_DR8  REG8(0x4000380Cu)

/* Core */
#define SYST_CSR    REG(0xE000E010u)
#define SYST_RVR    REG(0xE000E014u)
#define NVIC_ISER(n) REG(0xE000E100u + 4u * (n))
#define NVIC_ICER(n) REG(0xE000E180u + 4u * (n))
#define NVIC_IPR(irq) REG8(0xE000E400u + (irq))
#define SHPR_SYSTICK REG8(0xE000ED23u)
#define IRQ_TIM2    28u
#define IRQ_OTG_FS  67u

#define W 64
#define H 64
#define IMG_BYTES (W * H * 3)

extern volatile uint32_t ticks;             /* milliseconds since reset */
void delay_ms(uint32_t ms);
#endif
