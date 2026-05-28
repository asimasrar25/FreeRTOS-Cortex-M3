/**
 * demo_tasks.c - Advanced Demonstration Tasks
 *
 * Implements additional tasks that exercise more complex RTOS features:
 * - UART monitoring task (system health reporting)
 * - Periodic task (precise timing with vTaskDelayUntil)
 *
 * These tasks demonstrate:
 * 1. Different priority levels and scheduling behavior
 * 2. Task introspection (stack usage, tick count)
 * 3. Periodic timing precision
 * 4. System resource monitoring
 */

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f103.h"
#include "drivers.h"

/* ============================================================================
 * UART Monitor Task
 *
 * System health monitoring task that periodically reports:
 * - Current tick count
 * - Free heap memory
 * - Minimum-ever free heap (high water mark for memory)
 * - Stack usage of other tasks
 *
 * This task runs at the lowest application priority to avoid
 * interfering with real-time tasks. It only runs when nothing
 * more important needs the CPU.
 *
 * Priority: 1 (low - just above idle)
 * Period:   2000 ms
 * Stack:    512 words (2048 bytes) - larger due to printf usage
 * ============================================================================ */

static void task_uart_monitor_func(void *pvParameters)
{
    (void)pvParameters;
    uint32_t report_num = 0;

    uart_log("MONITOR", "Task started (Priority 1, Period 2000ms)");

    for (;;)
    {
        report_num++;

        uart_puts("\n");
        uart_puts("--- System Status Report ---\n");
        uart_printf("  Report #:    %u\n", report_num);
        uart_printf("  Tick count:  %u\n", (uint32_t)xTaskGetTickCount());
        uart_printf("  Uptime:      %u seconds\n",
                   (uint32_t)(xTaskGetTickCount() / configTICK_RATE_HZ));
        uart_printf("  Free heap:   %u bytes\n",
                   (uint32_t)xPortGetFreeHeapSize());
        uart_printf("  Min heap:    %u bytes (all-time low)\n",
                   (uint32_t)xPortGetMinimumEverFreeHeapSize());
        uart_printf("  MSP:         %x\n", __get_MSP());
        uart_printf("  PSP:         %x\n", __get_PSP());

        /* Report own stack usage */
        UBaseType_t my_hwm = uxTaskGetStackHighWaterMark(NULL);
        uart_printf("  Monitor HWM: %u words\n", (uint32_t)my_hwm);

        uart_puts("----------------------------\n\n");

        vTaskDelay(2000);
    }
}

void task_uart_monitor_create(void)
{
    BaseType_t ret;

    ret = xTaskCreate(task_uart_monitor_func,
                      "MONITOR",
                      512,     /* Larger stack for printf formatting */
                      NULL,
                      1,       /* Priority 1 - low, non-intrusive */
                      NULL);

    if (ret == pdPASS)
    {
        uart_puts("[BOOT]   Created: Monitor task (pri=1, stack=2048B)\n");
    }
    else
    {
        uart_puts("[BOOT]   FAILED: Monitor task creation\n");
    }
}

/* ============================================================================
 * Periodic Task
 *
 * Demonstrates precise periodic execution using vTaskDelayUntil.
 * Unlike vTaskDelay (which delays FROM the current moment), vTaskDelayUntil
 * delays UNTIL a specific absolute tick count. This eliminates timing drift
 * caused by execution time and scheduling jitter.
 *
 * Timing comparison:
 *   vTaskDelay(100): execute, then wait 100 ticks. Period > 100 ticks.
 *   vTaskDelayUntil(&t, 100): execute at tick t, next at t+100 exactly.
 *
 * This task also demonstrates priority 4 (highest application priority)
 * preempting all other application tasks.
 *
 * Priority: 4 (highest application task)
 * Period:   1000 ms (exact, compensating for execution time)
 * Stack:    256 words (1024 bytes)
 * ============================================================================ */

static void task_periodic_func(void *pvParameters)
{
    (void)pvParameters;
    TickType_t xLastWakeTime;
    uint32_t iteration = 0;
    TickType_t xExpectedWake;

    /* Capture the initial time for periodic timing reference */
    xLastWakeTime = xTaskGetTickCount();
    xExpectedWake = xLastWakeTime;

    uart_log("PERIODIC", "Task started (Priority 4, Period 1000ms exact)");

    for (;;)
    {
        iteration++;
        xExpectedWake += 1000;

        TickType_t xActualWake = xTaskGetTickCount();
        int32_t jitter = (int32_t)xActualWake - (int32_t)xExpectedWake;

        uart_printf("[TICK %u] [PERIODIC] Iteration %u (jitter: %d ticks)\n",
                   (uint32_t)xActualWake, iteration, jitter);

        /* Demonstrate that this high-priority task preempts others.
         * Any task running when our deadline arrives gets preempted. */
        if ((iteration % 5) == 0)
        {
            uart_printf("[TICK %u] [PERIODIC] Scheduler state: %d\n",
                       (uint32_t)xTaskGetTickCount(),
                       (int)xTaskGetSchedulerState());
        }

        /* Precise 1-second period using absolute timing */
        vTaskDelayUntil(&xLastWakeTime, 1000);
    }
}

void task_periodic_create(void)
{
    BaseType_t ret;

    ret = xTaskCreate(task_periodic_func,
                      "PERIODIC",
                      256,
                      NULL,
                      4,       /* Priority 4 - highest application task */
                      NULL);

    if (ret == pdPASS)
    {
        uart_puts("[BOOT]   Created: Periodic task (pri=4, stack=1024B)\n");
    }
    else
    {
        uart_puts("[BOOT]   FAILED: Periodic task creation\n");
    }
}
