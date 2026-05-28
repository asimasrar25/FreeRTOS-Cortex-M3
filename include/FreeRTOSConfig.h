/**
 * FreeRTOSConfig.h - FreeRTOS Kernel Configuration
 *
 * This file tailors the FreeRTOS kernel to our specific hardware and
 * application requirements. Every #define here controls a kernel feature,
 * memory allocation strategy, or scheduling behavior.
 *
 * Configuration Philosophy:
 * - Enable preemptive scheduling (tasks can be interrupted by higher priority)
 * - Use heap_4 allocator (coalescing free blocks, good general-purpose choice)
 * - Enable all debugging hooks for development
 * - Configure for 72 MHz Cortex-M3 with 1 kHz tick rate
 *
 * ARM Cortex-M3 Specific Configuration:
 * - 4 priority bits implemented (STM32F103)
 * - Priorities are in the upper nibble (shifted left by 4)
 * - configMAX_SYSCALL_INTERRUPT_PRIORITY defines the boundary between
 *   FreeRTOS-managed interrupts and higher-priority "raw" interrupts
 */

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* ============================================================================
 * Scheduler Configuration
 * ============================================================================ */

/* 1 = Preemptive scheduler (higher priority tasks preempt lower ones)
 * 0 = Cooperative scheduler (tasks only switch on explicit yield or block) */
#define configUSE_PREEMPTION                    1

/* 1 = Enable time slicing (equal-priority tasks share CPU time in round-robin)
 * Only relevant with preemption enabled */
#define configUSE_TIME_SLICING                  1

/* CPU clock frequency in Hz - must match SystemCoreClock */
#define configCPU_CLOCK_HZ                      ((uint32_t)72000000)

/* Scheduler tick frequency (1000 Hz = 1 ms tick period)
 * Higher values give finer timing granularity but more interrupt overhead */
#define configTICK_RATE_HZ                      ((TickType_t)1000)

/* Maximum number of priority levels (0 = lowest, configMAX_PRIORITIES-1 = highest)
 * Each level costs ~4 bytes RAM for the ready list. 8 is typical for embedded. */
#define configMAX_PRIORITIES                    8

/* Idle task stack size in words (not bytes). The idle task runs when no other
 * task is ready. 128 words = 512 bytes, sufficient for idle + hooks. */
#define configMINIMAL_STACK_SIZE                ((uint16_t)128)

/* Maximum task name length including null terminator.
 * Used for debug output and trace visualization. */
#define configMAX_TASK_NAME_LEN                 16

/* Use 32-bit tick counter (0) or 16-bit (1).
 * 32-bit allows delays up to ~49 days at 1 kHz before rollover. */
#define configUSE_16_BIT_TICKS                  0

/* Allow the idle task to yield if another idle-priority task is ready.
 * Prevents idle priority tasks from starving each other. */
#define configIDLE_SHOULD_YIELD                 1

/* ============================================================================
 * Memory Allocation Configuration
 * ============================================================================ */

/* Total heap available for dynamic allocation (task stacks, queues, etc.)
 * Must fit within SRAM alongside .data, .bss, and MSP stack.
 * 8KB provides room for several tasks and kernel objects. */
#define configTOTAL_HEAP_SIZE                   ((size_t)(8 * 1024))

/* 1 = Tasks/objects can be created dynamically (pvPortMalloc)
 * This is the traditional FreeRTOS approach. */
#define configSUPPORT_DYNAMIC_ALLOCATION        1

/* 0 = Don't support static allocation (simplifies the port) */
#define configSUPPORT_STATIC_ALLOCATION         0

/* ============================================================================
 * Hook (Callback) Functions
 * ============================================================================ */

/* Stack overflow detection method:
 * 1 = Check if SP went below stack start after context switch
 * 2 = Also fill stack with pattern and check for corruption
 * Method 2 catches more cases but costs slightly more time. */
#define configCHECK_FOR_STACK_OVERFLOW          2

/* Idle hook: called each iteration of the idle task loop.
 * Useful for entering low-power modes or background work. */
#define configUSE_IDLE_HOOK                     1

/* Tick hook: called from the tick ISR every tick.
 * Useful for periodic sampling or watchdog servicing. */
#define configUSE_TICK_HOOK                     0

/* Malloc failed hook: called when pvPortMalloc returns NULL.
 * Critical for debugging memory exhaustion in embedded systems. */
#define configUSE_MALLOC_FAILED_HOOK            1

/* ============================================================================
 * Synchronization Primitives
 * ============================================================================ */

/* Enable mutexes (binary semaphores with priority inheritance) */
#define configUSE_MUTEXES                       1

/* Enable counting semaphores */
#define configUSE_COUNTING_SEMAPHORES           1

/* Enable recursive mutexes */
#define configUSE_RECURSIVE_MUTEXES             1

/* Enable queue sets (wait on multiple queues simultaneously) */
#define configUSE_QUEUE_SETS                    0

/* ============================================================================
 * Software Timer Configuration
 * ============================================================================ */

/* Enable the software timer feature */
#define configUSE_TIMERS                        1

/* Timer task priority - typically high to ensure timers fire on time */
#define configTIMER_TASK_PRIORITY               (configMAX_PRIORITIES - 1)

/* Timer command queue length - how many pending timer operations can queue */
#define configTIMER_QUEUE_LENGTH                10

/* Timer task stack depth in words */
#define configTIMER_TASK_STACK_DEPTH            (configMINIMAL_STACK_SIZE * 2)

/* ============================================================================
 * ARM Cortex-M3 Interrupt Configuration
 *
 * Critical for correct FreeRTOS operation on Cortex-M.
 *
 * The Cortex-M3 NVIC uses programmable priority levels. STM32F103
 * implements 4 priority bits (values 0-15, where 0 = highest priority).
 * Priority values are stored in the UPPER bits of 8-bit priority registers.
 *
 * Interrupt Priority Partitioning:
 *   Priority 0-4:  "Raw" interrupts - NOT managed by FreeRTOS
 *                  These can preempt FreeRTOS critical sections.
 *                  Must NEVER call FreeRTOS API functions.
 *   Priority 5-15: FreeRTOS-managed interrupts
 *                  Can safely call FromISR() API functions.
 *                  Cannot preempt FreeRTOS critical sections.
 *
 * PendSV and SysTick MUST be at the lowest priority (15) to ensure
 * context switches never preempt application ISRs.
 * ============================================================================ */

/* Number of priority bits implemented in hardware (STM32F103 = 4 bits) */
#define configPRIO_BITS                         4

/* Lowest interrupt priority (used for PendSV and SysTick) */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         15

/* Highest priority that can call FreeRTOS API (FromISR functions).
 * Interrupts above this (lower numeric value) are "raw" and ultra-fast. */
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5

/* Hardware priority values (shifted to register position) */
#define configKERNEL_INTERRUPT_PRIORITY \
    (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

/* ============================================================================
 * FreeRTOS API Function Inclusion
 *
 * Set to 1 to include the function in the build, 0 to exclude.
 * Excluding unused functions saves code space on flash-constrained devices.
 * ============================================================================ */
#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_xResumeFromISR                  1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_xTaskGetIdleTaskHandle          1
#define INCLUDE_eTaskGetState                   1

/* ============================================================================
 * Cortex-M Exception Handler Name Mapping
 *
 * FreeRTOS needs to install its own PendSV, SVC, and SysTick handlers.
 * These defines map FreeRTOS internal names to the vector table names
 * used in our startup code and vector table.
 * ============================================================================ */
#define xPortPendSVHandler      PendSV_Handler
#define vPortSVCHandler         SVC_Handler
#define xPortSysTickHandler     SysTick_Handler

/* ============================================================================
 * Debug/Assert Configuration
 * ============================================================================ */

/* configASSERT is the FreeRTOS equivalent of assert().
 * When triggered, it disables interrupts and halts in a loop.
 * In a debug session, the debugger will break here showing the call stack. */
extern void assert_failed(const char *file, int line);
#define configASSERT(x) if ((x) == 0) { \
    __asm volatile ("cpsid i"); \
    for (;;); \
}

/* Enable runtime stats (requires a timer with higher resolution than tick) */
#define configGENERATE_RUN_TIME_STATS           0

/* Enable trace facility for visualization tools */
#define configUSE_TRACE_FACILITY                1

/* Enable stats formatting functions */
#define configUSE_STATS_FORMATTING_FUNCTIONS    1

#endif /* FREERTOS_CONFIG_H */
