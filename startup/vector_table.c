/**
 * vector_table.c - ARM Cortex-M3 Interrupt Vector Table
 *
 * The vector table is the fundamental data structure that defines how the
 * Cortex-M3 responds to exceptions and interrupts. It resides at the base
 * of FLASH (0x08000000) and contains:
 *
 *   Offset 0x000: Initial Main Stack Pointer (MSP) value
 *   Offset 0x004: Reset vector (entry point)
 *   Offset 0x008: NMI vector
 *   Offset 0x00C: HardFault vector
 *   ...
 *   Offset 0x040+: Peripheral interrupt vectors (IRQ0, IRQ1, ...)
 *
 * Hardware Behavior:
 * On reset, the Cortex-M3 core:
 *   1. Reads the word at 0x00000000 -> loads into MSP
 *   2. Reads the word at 0x00000004 -> loads into PC (with bit[0]=1 for Thumb)
 *   3. Begins execution at the Reset_Handler
 *
 * On an exception/interrupt:
 *   1. Hardware pushes {xPSR, PC, LR, R12, R3, R2, R1, R0} onto active stack
 *   2. Hardware reads the vector from the table
 *   3. Switches to Handler mode, MSP
 *   4. Begins executing the handler
 *
 * Section Placement:
 * The .isr_vector section attribute places this table at the beginning of
 * FLASH as specified in the linker script.
 */

#include <stdint.h>

/* External symbols defined in linker script and boot.s */
extern uint32_t _estack;          /* Initial stack pointer (top of SRAM) */
extern void Reset_Handler(void);  /* Entry point after reset */

/**
 * Default_Handler - Infinite loop for unhandled interrupts.
 * Defined here (in C) so that weak aliases in this translation unit resolve.
 * The assembly version in boot.s provides the same behavior for handlers
 * not referenced through this file.
 */
__attribute__((weak))
void Default_Handler(void)
{
    for (;;) { }
}

/* System exception handlers - strong definitions elsewhere override these */
void NMI_Handler(void)          __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void);   /* Strong definition in interrupt.c */
void MemManage_Handler(void)    __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void);         /* Strong definition in port layer */
void DebugMon_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void);      /* Strong definition in port layer */
void SysTick_Handler(void);     /* Strong definition in systick driver */

/* STM32F103 peripheral interrupt handlers */
void WWDG_IRQHandler(void)              __attribute__((weak, alias("Default_Handler")));
void PVD_IRQHandler(void)               __attribute__((weak, alias("Default_Handler")));
void TAMPER_IRQHandler(void)            __attribute__((weak, alias("Default_Handler")));
void RTC_IRQHandler(void)               __attribute__((weak, alias("Default_Handler")));
void FLASH_IRQHandler(void)             __attribute__((weak, alias("Default_Handler")));
void RCC_IRQHandler(void)               __attribute__((weak, alias("Default_Handler")));
void EXTI0_IRQHandler(void)             __attribute__((weak, alias("Default_Handler")));
void EXTI1_IRQHandler(void)             __attribute__((weak, alias("Default_Handler")));
void EXTI2_IRQHandler(void)             __attribute__((weak, alias("Default_Handler")));
void EXTI3_IRQHandler(void)             __attribute__((weak, alias("Default_Handler")));
void EXTI4_IRQHandler(void)             __attribute__((weak, alias("Default_Handler")));
void DMA1_Channel1_IRQHandler(void)     __attribute__((weak, alias("Default_Handler")));
void DMA1_Channel2_IRQHandler(void)     __attribute__((weak, alias("Default_Handler")));
void DMA1_Channel3_IRQHandler(void)     __attribute__((weak, alias("Default_Handler")));
void DMA1_Channel4_IRQHandler(void)     __attribute__((weak, alias("Default_Handler")));
void DMA1_Channel5_IRQHandler(void)     __attribute__((weak, alias("Default_Handler")));
void DMA1_Channel6_IRQHandler(void)     __attribute__((weak, alias("Default_Handler")));
void DMA1_Channel7_IRQHandler(void)     __attribute__((weak, alias("Default_Handler")));
void ADC1_2_IRQHandler(void)            __attribute__((weak, alias("Default_Handler")));
void USB_HP_CAN1_TX_IRQHandler(void)    __attribute__((weak, alias("Default_Handler")));
void USB_LP_CAN1_RX0_IRQHandler(void)   __attribute__((weak, alias("Default_Handler")));
void CAN1_RX1_IRQHandler(void)          __attribute__((weak, alias("Default_Handler")));
void CAN1_SCE_IRQHandler(void)          __attribute__((weak, alias("Default_Handler")));
void EXTI9_5_IRQHandler(void)           __attribute__((weak, alias("Default_Handler")));
void TIM1_BRK_IRQHandler(void)          __attribute__((weak, alias("Default_Handler")));
void TIM1_UP_IRQHandler(void)           __attribute__((weak, alias("Default_Handler")));
void TIM1_TRG_COM_IRQHandler(void)      __attribute__((weak, alias("Default_Handler")));
void TIM1_CC_IRQHandler(void)           __attribute__((weak, alias("Default_Handler")));
void TIM2_IRQHandler(void)              __attribute__((weak, alias("Default_Handler")));
void TIM3_IRQHandler(void)              __attribute__((weak, alias("Default_Handler")));
void TIM4_IRQHandler(void)              __attribute__((weak, alias("Default_Handler")));
void I2C1_EV_IRQHandler(void)           __attribute__((weak, alias("Default_Handler")));
void I2C1_ER_IRQHandler(void)           __attribute__((weak, alias("Default_Handler")));
void I2C2_EV_IRQHandler(void)           __attribute__((weak, alias("Default_Handler")));
void I2C2_ER_IRQHandler(void)           __attribute__((weak, alias("Default_Handler")));
void SPI1_IRQHandler(void)              __attribute__((weak, alias("Default_Handler")));
void SPI2_IRQHandler(void)              __attribute__((weak, alias("Default_Handler")));
void USART1_IRQHandler(void)            __attribute__((weak, alias("Default_Handler")));
void USART2_IRQHandler(void)            __attribute__((weak, alias("Default_Handler")));
void USART3_IRQHandler(void)            __attribute__((weak, alias("Default_Handler")));
void EXTI15_10_IRQHandler(void)         __attribute__((weak, alias("Default_Handler")));
void RTC_Alarm_IRQHandler(void)         __attribute__((weak, alias("Default_Handler")));
void USBWakeUp_IRQHandler(void)         __attribute__((weak, alias("Default_Handler")));

/**
 * Vector Table
 *
 * Placed in the .isr_vector section which the linker script locates at
 * the start of FLASH. The 'used' attribute prevents the compiler from
 * optimizing it away even though nothing in C code directly references it.
 *
 * Table layout follows ARM Cortex-M3 Technical Reference Manual (TRM):
 *   Entry 0:    Initial SP value (loaded into MSP on reset)
 *   Entry 1:    Reset vector
 *   Entry 2-15: System exceptions (NMI, faults, SVC, PendSV, SysTick)
 *   Entry 16+:  External interrupts (peripheral-specific)
 *
 * Reserved entries (marked 0) correspond to exception numbers that ARM
 * reserves for future use. They must not be used.
 */
__attribute__((section(".isr_vector"), used))
const uint32_t g_vector_table[] = {
    /* ---- Stack Pointer ---- */
    (uint32_t)&_estack,              /* 0x000: Initial MSP value */

    /* ---- System Exceptions ---- */
    (uint32_t)&Reset_Handler,        /* 0x004: Reset (-3) */
    (uint32_t)&NMI_Handler,          /* 0x008: Non-Maskable Interrupt (-2) */
    (uint32_t)&HardFault_Handler,    /* 0x00C: Hard Fault (-1) */
    (uint32_t)&MemManage_Handler,    /* 0x010: Memory Management Fault */
    (uint32_t)&BusFault_Handler,     /* 0x014: Bus Fault */
    (uint32_t)&UsageFault_Handler,   /* 0x018: Usage Fault */
    0,                               /* 0x01C: Reserved */
    0,                               /* 0x020: Reserved */
    0,                               /* 0x024: Reserved */
    0,                               /* 0x028: Reserved */
    (uint32_t)&SVC_Handler,          /* 0x02C: Supervisor Call (SVCall) */
    (uint32_t)&DebugMon_Handler,     /* 0x030: Debug Monitor */
    0,                               /* 0x034: Reserved */
    (uint32_t)&PendSV_Handler,       /* 0x038: Pendable Service Request */
    (uint32_t)&SysTick_Handler,      /* 0x03C: System Tick Timer */

    /* ---- STM32F103 External Interrupts (IRQ 0-42) ---- */
    (uint32_t)&WWDG_IRQHandler,              /* IRQ 0:  Window Watchdog */
    (uint32_t)&PVD_IRQHandler,               /* IRQ 1:  Power Voltage Detector */
    (uint32_t)&TAMPER_IRQHandler,            /* IRQ 2:  Tamper */
    (uint32_t)&RTC_IRQHandler,               /* IRQ 3:  Real Time Clock */
    (uint32_t)&FLASH_IRQHandler,             /* IRQ 4:  Flash */
    (uint32_t)&RCC_IRQHandler,               /* IRQ 5:  Reset and Clock Control */
    (uint32_t)&EXTI0_IRQHandler,             /* IRQ 6:  EXTI Line 0 */
    (uint32_t)&EXTI1_IRQHandler,             /* IRQ 7:  EXTI Line 1 */
    (uint32_t)&EXTI2_IRQHandler,             /* IRQ 8:  EXTI Line 2 */
    (uint32_t)&EXTI3_IRQHandler,             /* IRQ 9:  EXTI Line 3 */
    (uint32_t)&EXTI4_IRQHandler,             /* IRQ 10: EXTI Line 4 */
    (uint32_t)&DMA1_Channel1_IRQHandler,     /* IRQ 11: DMA1 Channel 1 */
    (uint32_t)&DMA1_Channel2_IRQHandler,     /* IRQ 12: DMA1 Channel 2 */
    (uint32_t)&DMA1_Channel3_IRQHandler,     /* IRQ 13: DMA1 Channel 3 */
    (uint32_t)&DMA1_Channel4_IRQHandler,     /* IRQ 14: DMA1 Channel 4 */
    (uint32_t)&DMA1_Channel5_IRQHandler,     /* IRQ 15: DMA1 Channel 5 */
    (uint32_t)&DMA1_Channel6_IRQHandler,     /* IRQ 16: DMA1 Channel 6 */
    (uint32_t)&DMA1_Channel7_IRQHandler,     /* IRQ 17: DMA1 Channel 7 */
    (uint32_t)&ADC1_2_IRQHandler,            /* IRQ 18: ADC1 and ADC2 */
    (uint32_t)&USB_HP_CAN1_TX_IRQHandler,    /* IRQ 19: USB High Priority / CAN TX */
    (uint32_t)&USB_LP_CAN1_RX0_IRQHandler,   /* IRQ 20: USB Low Priority / CAN RX0 */
    (uint32_t)&CAN1_RX1_IRQHandler,          /* IRQ 21: CAN RX1 */
    (uint32_t)&CAN1_SCE_IRQHandler,          /* IRQ 22: CAN SCE */
    (uint32_t)&EXTI9_5_IRQHandler,           /* IRQ 23: EXTI Lines 5-9 */
    (uint32_t)&TIM1_BRK_IRQHandler,          /* IRQ 24: TIM1 Break */
    (uint32_t)&TIM1_UP_IRQHandler,           /* IRQ 25: TIM1 Update */
    (uint32_t)&TIM1_TRG_COM_IRQHandler,      /* IRQ 26: TIM1 Trigger/Commutation */
    (uint32_t)&TIM1_CC_IRQHandler,           /* IRQ 27: TIM1 Capture Compare */
    (uint32_t)&TIM2_IRQHandler,              /* IRQ 28: TIM2 */
    (uint32_t)&TIM3_IRQHandler,              /* IRQ 29: TIM3 */
    (uint32_t)&TIM4_IRQHandler,              /* IRQ 30: TIM4 */
    (uint32_t)&I2C1_EV_IRQHandler,           /* IRQ 31: I2C1 Event */
    (uint32_t)&I2C1_ER_IRQHandler,           /* IRQ 32: I2C1 Error */
    (uint32_t)&I2C2_EV_IRQHandler,           /* IRQ 33: I2C2 Event */
    (uint32_t)&I2C2_ER_IRQHandler,           /* IRQ 34: I2C2 Error */
    (uint32_t)&SPI1_IRQHandler,              /* IRQ 35: SPI1 */
    (uint32_t)&SPI2_IRQHandler,              /* IRQ 36: SPI2 */
    (uint32_t)&USART1_IRQHandler,            /* IRQ 37: USART1 */
    (uint32_t)&USART2_IRQHandler,            /* IRQ 38: USART2 */
    (uint32_t)&USART3_IRQHandler,            /* IRQ 39: USART3 */
    (uint32_t)&EXTI15_10_IRQHandler,         /* IRQ 40: EXTI Lines 10-15 */
    (uint32_t)&RTC_Alarm_IRQHandler,         /* IRQ 41: RTC Alarm through EXTI */
    (uint32_t)&USBWakeUp_IRQHandler,         /* IRQ 42: USB Wakeup */
};
