/* Reset code and vector table for the STM32F411. No vendor files are used. */
#include <stdint.h>
extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);
void SysTick_Handler(void);

void Reset_Handler(void)
{
    uint32_t *src = &_sidata, *dst = &_sdata;
    while (dst < &_edata) *dst++ = *src++;
    for (dst = &_sbss; dst < &_ebss; ) *dst++ = 0;
    main();
    for (;;) { }
}

/* Any fault or unexpected interrupt: blank the panel (OE high) and stop. */
void Default_Handler(void)
{
    *(volatile uint32_t *)0x40020418u = 1u << 1;    /* GPIOB BSRR: set PB1 = OE high */
    for (;;) { }
}

__attribute__((section(".isr_vector"), used))
static void (*const vectors[16 + 86])(void) = {
    (void (*)(void))&_estack,
    Reset_Handler,
    [2 ... 14] = Default_Handler,
    [15] = SysTick_Handler,
    [16 ... 101] = Default_Handler,
};
