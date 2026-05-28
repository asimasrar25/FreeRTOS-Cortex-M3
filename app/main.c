/**
 * main.c - Application Entry Point
 *
 * This is the C-level entry point called by the startup code after
 * hardware initialization (SystemInit). It performs:
 *
 * 1. Driver initialization (UART for debug, fault handlers)
 * 2. Boot banner output
 * 3. FreeRTOS task creation
 * 4. Scheduler launch (does not return)
 *
 * After vTaskStartScheduler() is called, main() never returns.
 * The CPU is then owned by the FreeRTOS scheduler, cycling between
 * tasks based on priority and timing.
 */

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f103.h"
#include "drivers.h"

/* Task function prototypes (defined in tasks.c and demo_tasks.c) */
extern void task_led_create(void);
extern void task_counter_create(void);
extern void task_uart_monitor_create(void);
extern void task_periodic_create(void);

/**
 * print_boot_banner - Display system information at startup
 */
static void print_boot_banner(void)
{
    uart_puts("\n");
    uart_puts("========================================\n");
    uart_puts("  FreeRTOS Cortex-M3 Port\n");
    uart_puts("  Target: STM32F103 (QEMU)\n");
    uart_puts("  Clock:  72 MHz (PLL from HSI)\n");
    uart_puts("  Tick:   1000 Hz (1 ms period)\n");
    uart_puts("========================================\n");
    uart_puts("\n");

    uart_printf("[BOOT] System clock: %u Hz\n", SystemCoreClock);
    uart_printf("[BOOT] Heap size:    %u bytes\n", (uint32_t)configTOTAL_HEAP_SIZE);
    uart_printf("[BOOT] Max priorities: %u\n", (uint32_t)configMAX_PRIORITIES);
    uart_printf("[BOOT] Tick rate:    %u Hz\n", (uint32_t)configTICK_RATE_HZ);
    uart_puts("\n");
}

/**
 * print_memory_layout - Display memory map for debugging
 */
static void print_memory_layout(void)
{
    extern uint32_t _sdata, _edata, _sbss, _ebss;
    extern uint32_t _estack, _heap_start, _heap_end;

    uart_puts("[BOOT] Memory Layout:\n");
    uart_printf("  .data:   %x - %x (%u bytes)\n",
                (uint32_t)&_sdata, (uint32_t)&_edata,
                (uint32_t)&_edata - (uint32_t)&_sdata);
    uart_printf("  .bss:    %x - %x (%u bytes)\n",
                (uint32_t)&_sbss, (uint32_t)&_ebss,
                (uint32_t)&_ebss - (uint32_t)&_sbss);
    uart_printf("  heap:    %x - %x (%u bytes)\n",
                (uint32_t)&_heap_start, (uint32_t)&_heap_end,
                (uint32_t)&_heap_end - (uint32_t)&_heap_start);
    uart_printf("  stack:   -> %x (MSP initial)\n", (uint32_t)&_estack);
    uart_printf("  MSP now: %x\n", __get_MSP());
    uart_puts("\n");
}

/**
 * main - Application entry point
 *
 * Initializes hardware drivers, creates FreeRTOS tasks, and starts
 * the scheduler. This function does not return.
 */
int main(void)
{
    /* Initialize UART for debug output (must be first for logging) */
    uart_init();

    /* Enable configurable fault handlers for better diagnostics */
    fault_enable_all();

    /* Print boot information */
    print_boot_banner();
    print_memory_layout();

    /* Create application tasks */
    uart_puts("[BOOT] Creating tasks...\n");

    task_led_create();
    task_counter_create();
    task_uart_monitor_create();
    task_periodic_create();

    uart_printf("[BOOT] Free heap after task creation: %u bytes\n",
                (uint32_t)xPortGetFreeHeapSize());
    uart_puts("\n");
    uart_puts("[BOOT] Starting FreeRTOS scheduler...\n");
    uart_puts("========================================\n\n");

    /* Start the scheduler - this function never returns.
     * It creates the idle task, configures SysTick, and launches
     * the highest priority ready task via SVC. */
    vTaskStartScheduler();

    /* Should never reach here. If we do, heap was exhausted during
     * idle task creation. */
    uart_puts("[FATAL] Scheduler failed to start!\n");
    for (;;) { }

    return 0;
}

/* ============================================================================
 * FreeRTOS Application Hook Functions
 *
 * These are called by the kernel when specific events occur.
 * They must be defined when the corresponding configUSE_*_HOOK is 1.
 * ============================================================================ */

/**
 * vApplicationIdleHook - Called each iteration of the idle task
 *
 * The idle task runs at priority 0 and executes whenever no other task
 * is ready. This hook can be used for:
 * - Entering low-power sleep modes (WFI instruction)
 * - Background maintenance tasks
 * - Power consumption measurement
 *
 * IMPORTANT: This function must NOT block or call any API that could block.
 */
void vApplicationIdleHook(void)
{
    /* In a real system, enter low-power mode here:
     * __WFI(); -- Wait For Interrupt (sleep until next interrupt)
     *
     * In QEMU, WFI may behave differently, so we just NOP. */
    __NOP();
}

/**
 * vApplicationStackOverflowHook - Called on stack overflow detection
 *
 * If the kernel detects that a task's stack has overflowed, this hook
 * is called with the offending task's handle and name. This is a
 * non-recoverable error - we print diagnostics and halt.
 */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;

    uart_puts("\n!!! STACK OVERFLOW DETECTED !!!\n");
    uart_printf("  Task: %s\n", pcTaskName);
    uart_printf("  PSP:  %x\n", __get_PSP());
    uart_puts("  System halted.\n");

    portDISABLE_INTERRUPTS();
    for (;;) { }
}

/**
 * vApplicationMallocFailedHook - Called when pvPortMalloc returns NULL
 *
 * Memory allocation failure is usually fatal in embedded systems.
 * We print diagnostics showing remaining heap to help debug.
 */
void vApplicationMallocFailedHook(void)
{
    uart_puts("\n!!! MALLOC FAILED !!!\n");
    uart_printf("  Free heap: %u bytes\n", (uint32_t)xPortGetFreeHeapSize());
    uart_printf("  Min ever:  %u bytes\n",
                (uint32_t)xPortGetMinimumEverFreeHeapSize());
    uart_puts("  System halted.\n");

    portDISABLE_INTERRUPTS();
    for (;;) { }
}

/**
 * assert_failed - Called by configASSERT on assertion failure
 */
void assert_failed(const char *file, int line)
{
    uart_printf("\n!!! ASSERT FAILED: %s:%d !!!\n", file, line);
    portDISABLE_INTERRUPTS();
    for (;;) { }
}
