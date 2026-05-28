/**
 * systick.c - SysTick Timer Driver for FreeRTOS Tick
 *
 * The SysTick timer is a 24-bit countdown timer integrated into the
 * Cortex-M3 core (not a peripheral - it's part of the CPU itself).
 * It provides the heartbeat for FreeRTOS task scheduling.
 *
 * SysTick Register Map (base 0xE000E010):
 *
 *   CTRL (0x00):  Control and Status
 *     [0]  ENABLE:    Counter enable
 *     [1]  TICKINT:   Exception request enable
 *     [2]  CLKSOURCE: 1=processor clock, 0=external reference
 *     [16] COUNTFLAG: Set when counter reaches 0 (cleared on read)
 *
 *   LOAD (0x04):  Reload Value (24-bit)
 *     Written with the tick period minus 1. Counter reloads this value
 *     when it reaches 0.
 *
 *   VAL (0x08):   Current Value (24-bit)
 *     Reading returns current count. Writing any value clears to 0.
 *
 * Timing Calculation:
 *   Tick period = SystemCoreClock / configTICK_RATE_HZ
 *   At 72 MHz and 1000 Hz tick: period = 72000 cycles = 1 ms
 *   Reload value = period - 1 = 71999
 *
 * Interrupt Flow:
 *   1. Counter counts down from LOAD value
 *   2. Counter reaches 0 -> COUNTFLAG set, exception pending
 *   3. SysTick_Handler executes (mapped to xPortSysTickHandler)
 *   4. Handler calls xTaskIncrementTick()
 *   5. If context switch needed, PendSV is pended
 *   6. Counter reloads from LOAD register automatically
 *   7. PendSV executes after SysTick handler returns (tail-chaining)
 */

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f103.h"
#include "drivers.h"

/* Module-level tick counter for diagnostics */
static volatile uint32_t ulSysTickOverflowCount = 0;

/**
 * SysTick_Handler - FreeRTOS Scheduler Tick Interrupt
 *
 * This is called every 1 ms (at 1 kHz tick rate). It:
 * 1. Increments the kernel tick count
 * 2. Checks for delayed tasks that need to wake up
 * 3. Checks for time-slice expiry (round-robin)
 * 4. Pends PendSV if a context switch is needed
 *
 * Name mapping: SysTick_Handler -> xPortSysTickHandler (via FreeRTOSConfig.h)
 */
void xPortSysTickHandler(void)
{
    /* Raise priority to prevent other FreeRTOS API calls from interrupting
     * the tick processing (which modifies kernel lists). */
    uint32_t ulPreviousMask = portSET_INTERRUPT_MASK_FROM_ISR();

    /* Process the tick - returns pdTRUE if a context switch is needed */
    if (xTaskIncrementTick() != pdFALSE)
    {
        /* A higher-priority task is now ready, or time slice expired.
         * Pend PendSV to perform the context switch after this ISR exits.
         *
         * We don't switch context directly in SysTick because:
         * 1. Other ISRs might be pending (tail-chaining)
         * 2. PendSV at lowest priority ensures all ISRs complete first
         * 3. This prevents corrupting ISR state during context switch */
        SCB->ICSR |= SCB_ICSR_PENDSVSET;
    }

    portCLEAR_INTERRUPT_MASK_FROM_ISR(ulPreviousMask);
}

/**
 * systick_init - Configure and start the SysTick timer
 *
 * Call this before starting the scheduler. Note: The FreeRTOS port layer
 * (xPortStartScheduler) also configures SysTick, so this function provides
 * an explicit initialization point for debugging and clarity.
 */
void systick_init(void)
{
    /* Disable SysTick during configuration */
    SYSTICK->CTRL = 0;

    /* Set reload value for desired tick rate.
     * reload = (SystemCoreClock / TickRate) - 1
     * At 72 MHz and 1000 Hz: reload = 71999 */
    SYSTICK->LOAD = (SystemCoreClock / configTICK_RATE_HZ) - 1UL;

    /* Clear current value (write any value to clear) */
    SYSTICK->VAL = 0;

    /* Enable with processor clock source and interrupt:
     * CLKSOURCE = 1 (processor clock, not external reference)
     * TICKINT   = 1 (enable SysTick exception)
     * ENABLE    = 1 (start counting) */
    SYSTICK->CTRL = SYSTICK_CTRL_CLKSOURCE |
                    SYSTICK_CTRL_TICKINT |
                    SYSTICK_CTRL_ENABLE;
}

/**
 * systick_get_count - Get current SysTick counter value
 * Returns the number of cycles remaining in the current tick period.
 * Useful for sub-tick timing measurements.
 */
uint32_t systick_get_count(void)
{
    return SYSTICK->VAL;
}

/**
 * systick_get_reload - Get the reload value
 * Returns the tick period in CPU cycles.
 */
uint32_t systick_get_reload(void)
{
    return SYSTICK->LOAD;
}

/* System clock frequency (defined in system_init.c) */
extern uint32_t SystemCoreClock;
