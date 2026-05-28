/**
 * tasks.c - Core Application Tasks
 *
 * Implements the primary demonstration tasks that show FreeRTOS
 * scheduling, preemption, and inter-task timing in action.
 *
 * Task Summary:
 *   LED Task:     Priority 2, 500ms period - simulates LED blink
 *   Counter Task: Priority 3, 250ms period - incrementing counter
 *
 * These tasks produce visible UART output proving that:
 * 1. Multiple tasks run concurrently via preemptive scheduling
 * 2. Higher-priority tasks preempt lower-priority ones
 * 3. vTaskDelay correctly blocks and releases CPU
 * 4. Context switching preserves task state correctly
 */

#include "FreeRTOS.h"
#include "task.h"
#include "drivers.h"

/* ============================================================================
 * LED Simulation Task
 *
 * Simulates an LED toggle at 1 Hz (500ms on, 500ms off).
 * In real hardware, this would write to a GPIO pin.
 * Here it logs state changes to demonstrate periodic execution.
 *
 * Priority: 2 (medium)
 * Period:   500 ms
 * Stack:    256 words (1024 bytes)
 * ============================================================================ */

static void task_led_func(void *pvParameters)
{
    (void)pvParameters;
    uint32_t led_state = 0;
    TickType_t xLastWakeTime;

    /* Initialize the xLastWakeTime variable with the current time.
     * vTaskDelayUntil uses this for precise periodic timing. */
    xLastWakeTime = xTaskGetTickCount();

    uart_log("LED", "Task started (Priority 2, Period 500ms)");

    for (;;)
    {
        led_state ^= 1;

        if (led_state)
        {
            uart_printf("[TICK %u] [LED] ON  (PC13 = LOW)\n",
                       (uint32_t)xTaskGetTickCount());
            /* On real hardware: GPIOC->BRR = (1 << 13); */
        }
        else
        {
            uart_printf("[TICK %u] [LED] OFF (PC13 = HIGH)\n",
                       (uint32_t)xTaskGetTickCount());
            /* On real hardware: GPIOC->BSRR = (1 << 13); */
        }

        /* Block for exactly 500ms using absolute timing.
         * This ensures precise 1 Hz toggle regardless of execution time. */
        vTaskDelayUntil(&xLastWakeTime, 500);
    }
}

void task_led_create(void)
{
    BaseType_t ret;

    ret = xTaskCreate(task_led_func,
                      "LED",
                      256,     /* Stack: 256 words = 1024 bytes */
                      NULL,
                      2,       /* Priority 2 */
                      NULL);

    if (ret == pdPASS)
    {
        uart_puts("[BOOT]   Created: LED task (pri=2, stack=1024B)\n");
    }
    else
    {
        uart_puts("[BOOT]   FAILED: LED task creation\n");
    }
}

/* ============================================================================
 * Counter Task
 *
 * Demonstrates a compute-bound task that runs at higher priority.
 * Increments a counter and reports every 250ms.
 * Shows preemption of lower-priority tasks (LED task).
 *
 * Priority: 3 (high)
 * Period:   250 ms
 * Stack:    256 words (1024 bytes)
 * ============================================================================ */

static void task_counter_func(void *pvParameters)
{
    (void)pvParameters;
    uint32_t counter = 0;

    uart_log("COUNT", "Task started (Priority 3, Period 250ms)");

    for (;;)
    {
        counter++;

        uart_printf("[TICK %u] [COUNT] Counter = %u\n",
                   (uint32_t)xTaskGetTickCount(), counter);

        /* Report stack high water mark periodically for monitoring */
        if ((counter % 20) == 0)
        {
            UBaseType_t hwm = uxTaskGetStackHighWaterMark(NULL);
            uart_printf("[TICK %u] [COUNT] Stack HWM: %u words free\n",
                       (uint32_t)xTaskGetTickCount(), (uint32_t)hwm);
        }

        vTaskDelay(250);
    }
}

void task_counter_create(void)
{
    BaseType_t ret;

    ret = xTaskCreate(task_counter_func,
                      "COUNTER",
                      256,
                      NULL,
                      3,       /* Priority 3 - higher than LED */
                      NULL);

    if (ret == pdPASS)
    {
        uart_puts("[BOOT]   Created: Counter task (pri=3, stack=1024B)\n");
    }
    else
    {
        uart_puts("[BOOT]   FAILED: Counter task creation\n");
    }
}
