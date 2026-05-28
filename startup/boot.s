/**
 * boot.s - ARM Cortex-M3 Startup Assembly
 *
 * This file implements the minimal boot sequence for a Cortex-M3 processor.
 * It is the very first code that executes after a hardware reset.
 *
 * Boot Sequence:
 * 1. Hardware reads initial SP from vector table offset 0
 * 2. Hardware reads Reset vector from vector table offset 4
 * 3. CPU begins executing Reset_Handler (this code)
 * 4. Reset_Handler copies .data from FLASH to SRAM
 * 5. Reset_Handler zeros .bss section in SRAM
 * 6. Reset_Handler calls SystemInit() for clock/peripheral setup
 * 7. Reset_Handler calls main()
 *
 * ARM Cortex-M3 Boot Requirements:
 * - Processor starts in Thread mode, Privileged level
 * - MSP is loaded from vector table[0] automatically by hardware
 * - Thumb mode is always active (Cortex-M only supports Thumb/Thumb-2)
 * - All interrupts are disabled by default (PRIMASK = 0, but no NVIC enables)
 */

    .syntax unified          /* Use unified ARM/Thumb assembly syntax */
    .cpu cortex-m3           /* Target: ARM Cortex-M3 */
    .fpu softvfp             /* Software floating point (CM3 has no FPU) */
    .thumb                   /* Generate Thumb-2 instructions */

/*---------------------------------------------------------------------------
 * Reset Handler - Entry point after hardware reset
 *
 * This is the first code executed by the processor. It must:
 * 1. Initialize .data section (copy initialized variables from FLASH to SRAM)
 * 2. Zero .bss section (clear uninitialized variables)
 * 3. Call SystemInit for hardware initialization
 * 4. Branch to main()
 *
 * The linker provides symbols for section boundaries:
 *   _sidata: source address of .data initial values in FLASH
 *   _sdata:  start of .data section in SRAM (destination)
 *   _edata:  end of .data section in SRAM
 *   _sbss:   start of .bss section in SRAM
 *   _ebss:   end of .bss section in SRAM
 *---------------------------------------------------------------------------*/
    .section .text.Reset_Handler
    .global Reset_Handler
    .type Reset_Handler, %function
Reset_Handler:

    /* ---- Step 1: Copy .data section from FLASH to SRAM ----
     * Initialized global/static variables have their initial values stored
     * in FLASH (at load address). We must copy them to their runtime address
     * in SRAM before any C code can access them correctly.
     *
     * Algorithm: memcpy(_sdata, _sidata, _edata - _sdata)
     * Implemented as a word-by-word copy loop.
     */
    ldr r0, =_sdata         /* r0 = destination start (SRAM) */
    ldr r1, =_edata         /* r1 = destination end (SRAM) */
    ldr r2, =_sidata        /* r2 = source start (FLASH) */
    movs r3, #0             /* r3 = offset counter */
    b .L_data_check         /* Jump to loop condition check */

.L_data_copy:
    ldr r4, [r2, r3]        /* Load word from FLASH[source + offset] */
    str r4, [r0, r3]        /* Store word to SRAM[dest + offset] */
    adds r3, r3, #4         /* Advance offset by 4 bytes (1 word) */

.L_data_check:
    adds r4, r0, r3         /* r4 = current destination address */
    cmp r4, r1              /* Compare with end of .data */
    bcc .L_data_copy        /* If current < end, continue copying */

    /* ---- Step 2: Zero .bss section ----
     * The C standard requires that uninitialized globals start at zero.
     * The .bss section in SRAM must be cleared before any C code runs.
     *
     * Algorithm: memset(_sbss, 0, _ebss - _sbss)
     */
    ldr r0, =_sbss          /* r0 = start of .bss */
    ldr r1, =_ebss          /* r1 = end of .bss */
    movs r2, #0             /* r2 = zero value to store */
    b .L_bss_check          /* Jump to loop condition */

.L_bss_zero:
    str r2, [r0]            /* Store zero at current address */
    adds r0, r0, #4         /* Advance to next word */

.L_bss_check:
    cmp r0, r1              /* Compare current with end */
    bcc .L_bss_zero         /* If current < end, continue zeroing */

    /* ---- Step 3: Call SystemInit ----
     * Perform early hardware initialization:
     * - Configure system clock
     * - Set up flash wait states
     * - Enable peripheral clocks needed for boot
     * This is called before main() so the system is in a known state.
     */
    bl SystemInit

    /* ---- Step 4: Call main ----
     * Transfer control to the C application entry point.
     * main() should never return in an embedded system. If it does,
     * we fall through to an infinite loop below.
     */
    bl main

    /* ---- Trap: main() returned ----
     * In a properly designed embedded system, main() never returns.
     * If it does, we hang here. A watchdog timer would eventually reset
     * the system in a production environment.
     */
.L_hang:
    b .L_hang

    .size Reset_Handler, . - Reset_Handler


/*---------------------------------------------------------------------------
 * Default Exception/Interrupt Handler
 *
 * This provides a weak default handler for all exceptions and interrupts.
 * It enters an infinite loop, which is useful for debugging - if execution
 * reaches here, an unexpected interrupt fired.
 *
 * Individual handlers can override this by defining a function with the
 * same name (the .weak directive allows this).
 *---------------------------------------------------------------------------*/
    .section .text.Default_Handler, "ax", %progbits
    .global Default_Handler
    .type Default_Handler, %function
Default_Handler:
    b .                      /* Infinite loop - halts on unexpected interrupt */
    .size Default_Handler, . - Default_Handler


/*---------------------------------------------------------------------------
 * Weak aliases for all exception handlers
 *
 * These allow the vector table to reference handler names that may or may
 * not be defined elsewhere. If a handler is not defined, the linker resolves
 * it to Default_Handler. If defined (e.g., in port.c), the strong definition
 * takes precedence.
 *
 * The .weak directive tells the linker: "use this definition only if no
 * stronger definition exists in any other object file."
 *---------------------------------------------------------------------------*/

    /* System exceptions (negative IRQ numbers in NVIC terminology) */
    .weak NMI_Handler
    .thumb_set NMI_Handler, Default_Handler

    .weak HardFault_Handler
    .thumb_set HardFault_Handler, Default_Handler

    .weak MemManage_Handler
    .thumb_set MemManage_Handler, Default_Handler

    .weak BusFault_Handler
    .thumb_set BusFault_Handler, Default_Handler

    .weak UsageFault_Handler
    .thumb_set UsageFault_Handler, Default_Handler

    .weak SVC_Handler
    .thumb_set SVC_Handler, Default_Handler

    .weak DebugMon_Handler
    .thumb_set DebugMon_Handler, Default_Handler

    .weak PendSV_Handler
    .thumb_set PendSV_Handler, Default_Handler

    .weak SysTick_Handler
    .thumb_set SysTick_Handler, Default_Handler

    /* STM32F103 peripheral interrupt handlers (IRQ 0-59) */
    .weak WWDG_IRQHandler
    .thumb_set WWDG_IRQHandler, Default_Handler

    .weak PVD_IRQHandler
    .thumb_set PVD_IRQHandler, Default_Handler

    .weak TAMPER_IRQHandler
    .thumb_set TAMPER_IRQHandler, Default_Handler

    .weak RTC_IRQHandler
    .thumb_set RTC_IRQHandler, Default_Handler

    .weak FLASH_IRQHandler
    .thumb_set FLASH_IRQHandler, Default_Handler

    .weak RCC_IRQHandler
    .thumb_set RCC_IRQHandler, Default_Handler

    .weak EXTI0_IRQHandler
    .thumb_set EXTI0_IRQHandler, Default_Handler

    .weak EXTI1_IRQHandler
    .thumb_set EXTI1_IRQHandler, Default_Handler

    .weak EXTI2_IRQHandler
    .thumb_set EXTI2_IRQHandler, Default_Handler

    .weak EXTI3_IRQHandler
    .thumb_set EXTI3_IRQHandler, Default_Handler

    .weak EXTI4_IRQHandler
    .thumb_set EXTI4_IRQHandler, Default_Handler

    .weak DMA1_Channel1_IRQHandler
    .thumb_set DMA1_Channel1_IRQHandler, Default_Handler

    .weak DMA1_Channel2_IRQHandler
    .thumb_set DMA1_Channel2_IRQHandler, Default_Handler

    .weak DMA1_Channel3_IRQHandler
    .thumb_set DMA1_Channel3_IRQHandler, Default_Handler

    .weak DMA1_Channel4_IRQHandler
    .thumb_set DMA1_Channel4_IRQHandler, Default_Handler

    .weak DMA1_Channel5_IRQHandler
    .thumb_set DMA1_Channel5_IRQHandler, Default_Handler

    .weak DMA1_Channel6_IRQHandler
    .thumb_set DMA1_Channel6_IRQHandler, Default_Handler

    .weak DMA1_Channel7_IRQHandler
    .thumb_set DMA1_Channel7_IRQHandler, Default_Handler

    .weak ADC1_2_IRQHandler
    .thumb_set ADC1_2_IRQHandler, Default_Handler

    .weak USB_HP_CAN1_TX_IRQHandler
    .thumb_set USB_HP_CAN1_TX_IRQHandler, Default_Handler

    .weak USB_LP_CAN1_RX0_IRQHandler
    .thumb_set USB_LP_CAN1_RX0_IRQHandler, Default_Handler

    .weak CAN1_RX1_IRQHandler
    .thumb_set CAN1_RX1_IRQHandler, Default_Handler

    .weak CAN1_SCE_IRQHandler
    .thumb_set CAN1_SCE_IRQHandler, Default_Handler

    .weak EXTI9_5_IRQHandler
    .thumb_set EXTI9_5_IRQHandler, Default_Handler

    .weak TIM1_BRK_IRQHandler
    .thumb_set TIM1_BRK_IRQHandler, Default_Handler

    .weak TIM1_UP_IRQHandler
    .thumb_set TIM1_UP_IRQHandler, Default_Handler

    .weak TIM1_TRG_COM_IRQHandler
    .thumb_set TIM1_TRG_COM_IRQHandler, Default_Handler

    .weak TIM1_CC_IRQHandler
    .thumb_set TIM1_CC_IRQHandler, Default_Handler

    .weak TIM2_IRQHandler
    .thumb_set TIM2_IRQHandler, Default_Handler

    .weak TIM3_IRQHandler
    .thumb_set TIM3_IRQHandler, Default_Handler

    .weak TIM4_IRQHandler
    .thumb_set TIM4_IRQHandler, Default_Handler

    .weak I2C1_EV_IRQHandler
    .thumb_set I2C1_EV_IRQHandler, Default_Handler

    .weak I2C1_ER_IRQHandler
    .thumb_set I2C1_ER_IRQHandler, Default_Handler

    .weak I2C2_EV_IRQHandler
    .thumb_set I2C2_EV_IRQHandler, Default_Handler

    .weak I2C2_ER_IRQHandler
    .thumb_set I2C2_ER_IRQHandler, Default_Handler

    .weak SPI1_IRQHandler
    .thumb_set SPI1_IRQHandler, Default_Handler

    .weak SPI2_IRQHandler
    .thumb_set SPI2_IRQHandler, Default_Handler

    .weak USART1_IRQHandler
    .thumb_set USART1_IRQHandler, Default_Handler

    .weak USART2_IRQHandler
    .thumb_set USART2_IRQHandler, Default_Handler

    .weak USART3_IRQHandler
    .thumb_set USART3_IRQHandler, Default_Handler

    .weak EXTI15_10_IRQHandler
    .thumb_set EXTI15_10_IRQHandler, Default_Handler

    .weak RTC_Alarm_IRQHandler
    .thumb_set RTC_Alarm_IRQHandler, Default_Handler

    .weak USBWakeUp_IRQHandler
    .thumb_set USBWakeUp_IRQHandler, Default_Handler

    .end
