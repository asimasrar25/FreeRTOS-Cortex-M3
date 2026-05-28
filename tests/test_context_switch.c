/**
 * test_context_switch.c - Context Switch Verification Tests
 *
 * These test tasks verify that context switching preserves all registers
 * correctly. Each task writes distinctive patterns to registers and
 * validates them after every delay (which triggers a context switch).
 *
 * If context switching has a bug (e.g., missing register save/restore),
 * these tests will detect it by finding corrupted register values.
 *
 * How it works:
 * 1. Task A fills R4-R11 with pattern 0xAABBCC00 + offset
 * 2. Task A delays (triggers context switch to Task B)
 * 3. Task B fills R4-R11 with different pattern 0xDDEEFF00 + offset
 * 4. Task B delays (context switches back to Task A)
 * 5. Task A reads R4-R11 and verifies original pattern preserved
 *
 * This catches common port bugs like:
 * - Forgetting to save a register
 * - Save/restore order mismatch
 * - Stack alignment issues corrupting values
 * - STMDB/LDMIA direction errors
 */

#include "FreeRTOS.h"
#include "task.h"
#include "drivers.h"

static volatile uint32_t ulRegTestError = 0;
static volatile uint32_t ulRegTest1Counter = 0;
static volatile uint32_t ulRegTest2Counter = 0;

/**
 * Register Test Task 1
 *
 * Fills R4-R11 with known values, delays to force context switch,
 * then verifies all values are intact after being restored.
 */
static void prvRegTestTask1(void *pvParameters)
{
    (void)pvParameters;

    for (;;)
    {
        /* Write known patterns to callee-saved registers.
         * Using inline asm to directly manipulate R4-R11. */
        __asm volatile(
            " mov r4,  #0x04    \n"
            " mov r5,  #0x05    \n"
            " mov r6,  #0x06    \n"
            " mov r7,  #0x07    \n"
            " mov r8,  #0x08    \n"
            " mov r9,  #0x09    \n"
            " mov r10, #0x0A    \n"
            " mov r11, #0x0B    \n"
        );

        /* This delay causes a context switch - other tasks will run
         * and potentially corrupt our registers if the port is broken */
        vTaskDelay(1);

        /* Verify all registers still hold our values */
        __asm volatile(
            " cmp r4,  #0x04    \n"
            " bne reg_error_1   \n"
            " cmp r5,  #0x05    \n"
            " bne reg_error_1   \n"
            " cmp r6,  #0x06    \n"
            " bne reg_error_1   \n"
            " cmp r7,  #0x07    \n"
            " bne reg_error_1   \n"
            " cmp r8,  #0x08    \n"
            " bne reg_error_1   \n"
            " cmp r9,  #0x09    \n"
            " bne reg_error_1   \n"
            " cmp r10, #0x0A    \n"
            " bne reg_error_1   \n"
            " cmp r11, #0x0B    \n"
            " bne reg_error_1   \n"
            " b reg_ok_1        \n"
            "reg_error_1:       \n"
            " mov r0, #1        \n"
            " b reg_done_1      \n"
            "reg_ok_1:          \n"
            " mov r0, #0        \n"
            "reg_done_1:        \n"
            ::: "r0"
        );

        /* Check if error flag was set */
        register uint32_t r0_val __asm("r0");
        if (r0_val != 0)
        {
            ulRegTestError = 1;
            uart_puts("[TEST] !!! REG TEST 1 FAILED - Context switch corrupted registers!\n");
            vTaskSuspend(NULL);
        }

        ulRegTest1Counter++;

        if ((ulRegTest1Counter % 100) == 0)
        {
            uart_printf("[TEST] RegTest1: %u iterations OK\n", ulRegTest1Counter);
        }
    }
}

/**
 * Register Test Task 2
 *
 * Same as Task 1 but with different register values.
 * If either task's values appear in the other task's registers,
 * we know the context switch failed.
 */
static void prvRegTestTask2(void *pvParameters)
{
    (void)pvParameters;

    for (;;)
    {
        /* Different values from Task 1 to detect cross-contamination */
        __asm volatile(
            " mov r4,  #0x14    \n"
            " mov r5,  #0x15    \n"
            " mov r6,  #0x16    \n"
            " mov r7,  #0x17    \n"
            " mov r8,  #0x18    \n"
            " mov r9,  #0x19    \n"
            " mov r10, #0x1A    \n"
            " mov r11, #0x1B    \n"
        );

        vTaskDelay(1);

        __asm volatile(
            " cmp r4,  #0x14    \n"
            " bne reg_error_2   \n"
            " cmp r5,  #0x15    \n"
            " bne reg_error_2   \n"
            " cmp r6,  #0x16    \n"
            " bne reg_error_2   \n"
            " cmp r7,  #0x17    \n"
            " bne reg_error_2   \n"
            " cmp r8,  #0x18    \n"
            " bne reg_error_2   \n"
            " cmp r9,  #0x19    \n"
            " bne reg_error_2   \n"
            " cmp r10, #0x1A    \n"
            " bne reg_error_2   \n"
            " cmp r11, #0x1B    \n"
            " bne reg_error_2   \n"
            " b reg_ok_2        \n"
            "reg_error_2:       \n"
            " mov r0, #1        \n"
            " b reg_done_2      \n"
            "reg_ok_2:          \n"
            " mov r0, #0        \n"
            "reg_done_2:        \n"
            ::: "r0"
        );

        register uint32_t r0_val __asm("r0");
        if (r0_val != 0)
        {
            ulRegTestError = 2;
            uart_puts("[TEST] !!! REG TEST 2 FAILED - Context switch corrupted registers!\n");
            vTaskSuspend(NULL);
        }

        ulRegTest2Counter++;

        if ((ulRegTest2Counter % 100) == 0)
        {
            uart_printf("[TEST] RegTest2: %u iterations OK\n", ulRegTest2Counter);
        }
    }
}

/**
 * Create register test tasks (called from main if testing is desired)
 */
void test_context_switch_create(void)
{
    xTaskCreate(prvRegTestTask1, "REGT1", 128, NULL, 1, NULL);
    xTaskCreate(prvRegTestTask2, "REGT2", 128, NULL, 1, NULL);
    uart_puts("[TEST] Register test tasks created\n");
}

/**
 * Check if register tests have detected any errors
 */
uint32_t test_context_switch_get_error(void)
{
    return ulRegTestError;
}
