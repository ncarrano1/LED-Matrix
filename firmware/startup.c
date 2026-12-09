/* Reset code and vector table for the STM32F411. No vendor files are used. */
#include <stdint.h>
extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);
void SysTick_Handler(void);
void TIM2_IRQHandler(void);
void OTG_FS_IRQHandler(void);

void Reset_Handler(void)
{
    uint32_t *src = &_sidata, *dst = &_sdata;
    while (dst < &_edata) *dst++ = *src++;
    for (dst = &_sbss; dst < &_ebss; ) *dst++ = 0;
    main();
    for (;;) { }
}

/* Any fault or unexpected interrupt: take OE (PB1) back from the timer, drive it high (panel dark), stop. */
void Default_Handler(void)
{
    *(volatile uint32_t *)0x40020418u = 1u << 1;
    volatile uint32_t *moder = (volatile uint32_t *)0x40020400u;
    *moder = (*moder & ~(3u << 2)) | (1u << 2);
    for (;;) { }
}

__attribute__((section(".isr_vector"), used))
static void (*const vectors[16 + 86])(void) = {
    (void (*)(void))&_estack,
    Reset_Handler,
    [2 ... 14] = Default_Handler,
    [15] = SysTick_Handler,
    [16 ... 43] = Default_Handler,
    [16 + 28] = TIM2_IRQHandler,
    [45 ... 82] = Default_Handler,
    [16 + 67] = OTG_FS_IRQHandler,
    [84 ... 101] = Default_Handler,
};
