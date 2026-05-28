/**
 * portmacro.h - FreeRTOS Cortex-M3 Port Macros
 *
 * This header defines the architecture-specific types, constants, and macros
 * that the portable layer of FreeRTOS requires. The kernel is written in
 * portable C, but it relies on this file to abstract hardware differences.
 *
 * Key Responsibilities:
 * - Define base types (stack width, tick type, etc.)
 * - Define critical section implementation
 * - Define yield mechanism
 * - Define byte order and alignment requirements
 *
 * ARM Cortex-M3 Specifics:
 * - 32-bit architecture, full-descending stack
 * - Uses BASEPRI register for interrupt masking (not PRIMASK)
 *   This allows FreeRTOS to have a "syscall" priority ceiling while
 *   leaving higher-priority interrupts unaffected
 * - Context switch via PendSV exception (triggered by writing to ICSR)
 */

#ifndef PORTMACRO_H
#define PORTMACRO_H

#include <stdint.h>

/* ============================================================================
 * Type Definitions
 *
 * FreeRTOS uses its own type names for portability. On Cortex-M3:
 * - Stack is 32 bits wide (ARM registers are 32-bit)
 * - Base type is 32 bits (natural word size)
 * - Tick type is 32 bits (configured via configUSE_16_BIT_TICKS)
 * ============================================================================ */

#define portCHAR        char
#define portFLOAT       float
#define portDOUBLE      double
#define portLONG        long
#define portSHORT       short

/* Stack grows downward on ARM, each entry is 32 bits */
typedef uint32_t StackType_t;

/* Signed/unsigned base types used throughout the kernel */
typedef int32_t  BaseType_t;
typedef uint32_t UBaseType_t;

/* Tick counter type - 32-bit allows ~49 days at 1 kHz before overflow */
typedef uint32_t TickType_t;
#define portMAX_DELAY   ((TickType_t)0xFFFFFFFFUL)

/* ============================================================================
 * Architecture Constants
 * ============================================================================ */

/* Stack grows from high addresses to low addresses on ARM */
#define portSTACK_GROWTH            (-1)

/* Minimum alignment for stack pointer (8-byte per ARM ABI AAPCS) */
#define portBYTE_ALIGNMENT          8

/* SysTick tick period for the port (used by the port timer setup) */
#define portTICK_PERIOD_MS          ((TickType_t)1000 / configTICK_RATE_HZ)

/* ============================================================================
 * Critical Section Implementation
 *
 * FreeRTOS critical sections protect shared data from concurrent access.
 * On Cortex-M3, we use BASEPRI rather than PRIMASK to mask interrupts.
 *
 * BASEPRI advantage: Only masks interrupts at or below a certain priority.
 * Interrupts above configMAX_SYSCALL_INTERRUPT_PRIORITY remain enabled,
 * providing guaranteed low-latency for time-critical ISRs.
 *
 * Two flavors:
 * 1. Task-level: portENTER_CRITICAL / portEXIT_CRITICAL (nesting-safe)
 * 2. ISR-level: portSET_INTERRUPT_MASK_FROM_ISR / portCLEAR_INTERRUPT_MASK_FROM_ISR
 * ============================================================================ */

/* Task-level critical section: disable/enable FreeRTOS-managed interrupts.
 * These maintain a nesting count so nested calls work correctly. */
extern void vPortEnterCritical(void);
extern void vPortExitCritical(void);
#define portENTER_CRITICAL()        vPortEnterCritical()
#define portEXIT_CRITICAL()         vPortExitCritical()

/* ISR-level critical section: save/restore BASEPRI.
 * Returns the previous BASEPRI value so it can be restored on exit. */
extern uint32_t ulPortRaiseBASEPRI(void);
extern void vPortSetBASEPRI(uint32_t ulNewMask);
#define portSET_INTERRUPT_MASK_FROM_ISR()       ulPortRaiseBASEPRI()
#define portCLEAR_INTERRUPT_MASK_FROM_ISR(x)    vPortSetBASEPRI(x)

/* Disable ALL interrupts (PRIMASK) - used only during scheduler startup */
#define portDISABLE_INTERRUPTS()    __asm volatile ("cpsid i" ::: "memory")
#define portENABLE_INTERRUPTS()     __asm volatile ("cpsie i" ::: "memory")

/* ============================================================================
 * Yield (Context Switch Request)
 *
 * To request a context switch, we set the PendSV exception to pending.
 * PendSV has the lowest priority, so it will execute only when no other
 * ISR is active - this prevents context switches from corrupting ISR state.
 *
 * The actual context save/restore happens in the PendSV handler (portASM.s).
 *
 * ICSR address: 0xE000ED04 (Interrupt Control and State Register)
 * Bit 28: PENDSVSET - writing 1 sets PendSV to pending
 * ============================================================================ */
#define portNVIC_INT_CTRL_REG       (*((volatile uint32_t *)0xE000ED04))
#define portNVIC_PENDSVSET_BIT      (1UL << 28)

#define portYIELD() do { \
    portNVIC_INT_CTRL_REG = portNVIC_PENDSVSET_BIT; \
    __asm volatile ("dsb" ::: "memory"); \
    __asm volatile ("isb" ::: "memory"); \
} while (0)

/* Yield from within an ISR - same mechanism, PendSV will tail-chain */
#define portEND_SWITCHING_ISR(xSwitchRequired) \
    if (xSwitchRequired) portYIELD()

#define portYIELD_FROM_ISR(x) portEND_SWITCHING_ISR(x)

/* ============================================================================
 * Task Function Prototype
 * ============================================================================ */
#define portTASK_FUNCTION_PROTO(vFunction, pvParameters) \
    void vFunction(void *pvParameters)

#define portTASK_FUNCTION(vFunction, pvParameters) \
    void vFunction(void *pvParameters)

/* ============================================================================
 * Inline Assembly Helpers
 * ============================================================================ */

/* Force a function to be inlined (used for performance-critical port code) */
#define portFORCE_INLINE    __attribute__((always_inline)) static inline

/* Memory barrier to prevent compiler reordering across this point */
#define portMEMORY_BARRIER() __asm volatile ("" ::: "memory")

/* ============================================================================
 * Interrupt Priority Mask for Critical Sections
 *
 * This is the BASEPRI value written during critical sections.
 * It masks all interrupts at configMAX_SYSCALL_INTERRUPT_PRIORITY and below.
 * Interrupts above this priority (lower numeric value) remain unmasked.
 * ============================================================================ */
#define portMAX_PRIGROUP_BITS   (4)  /* STM32F103 implements 4 priority bits */

/* Suppress compiler warnings for unused parameters in port code */
#define portNOP()   __asm volatile ("nop")

#endif /* PORTMACRO_H */
