/**
 * port.c - FreeRTOS Cortex-M3 Port Implementation
 *
 * This file implements the hardware-dependent functions that the FreeRTOS
 * kernel requires to manage tasks on ARM Cortex-M3.
 *
 * Key Responsibilities:
 * 1. Initialize task stack frames (pxPortInitialiseStack)
 * 2. Start the scheduler (xPortStartScheduler)
 * 3. Manage critical sections (vPortEnterCritical / vPortExitCritical)
 * 4. Configure SysTick for the scheduler tick
 * 5. Handle SVC for first task launch
 *
 * Context Switch Architecture:
 *
 * On Cortex-M3, context switching uses two mechanisms:
 * - SVC (Supervisor Call): Used ONCE to start the first task
 * - PendSV (Pendable Service): Used for ALL subsequent context switches
 *
 * Why PendSV?
 * PendSV is set to the lowest interrupt priority. When a context switch
 * is needed (from SysTick tick or explicit yield), PendSV is pended.
 * It only executes when ALL other ISRs have completed, ensuring we never
 * context-switch in the middle of an ISR (which would corrupt state).
 *
 * Stack Frame on Exception Entry (pushed by hardware automatically):
 *
 *   High Address (before exception)
 *   +----------+
 *   |   xPSR   |  <-- bit[24] must be 1 (Thumb state)
 *   +----------+
 *   |    PC    |  <-- task entry point (return address)
 *   +----------+
 *   |    LR    |  <-- return address for task (usually task delete handler)
 *   +----------+
 *   |    R12   |
 *   +----------+
 *   |    R3    |
 *   +----------+
 *   |    R2    |
 *   +----------+
 *   |    R1    |
 *   +----------+
 *   |    R0    |  <-- task parameter (pvParameters)
 *   +----------+  <-- PSP after hardware push (exception entry)
 *   Low Address
 *
 * Software-saved context (saved by PendSV handler, on top of hardware frame):
 *
 *   +----------+
 *   |    R4    |
 *   +----------+
 *   |    R5    |
 *   +----------+
 *   |    R6    |
 *   +----------+
 *   |    R7    |
 *   +----------+
 *   |    R8    |
 *   +----------+
 *   |    R9    |
 *   +----------+
 *   |    R10   |
 *   +----------+
 *   |    R11   |
 *   +----------+  <-- PSP after full context save
 */

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f103.h"

/* Forward declarations for static functions */
static void prvPortStartFirstTask(void);
static void prvTaskExitError(void);

/* ============================================================================
 * Port Constants - NVIC Register Addresses
 * ============================================================================ */

/* System Handler Priority Registers (for PendSV, SysTick, SVC) */
#define portNVIC_SYSPRI2_REG    (*((volatile uint32_t *)0xE000ED20))
#define portNVIC_SYSPRI1_REG    (*((volatile uint32_t *)0xE000ED18))

/* SysTick registers */
#define portNVIC_SYSTICK_CTRL   (*((volatile uint32_t *)0xE000E010))
#define portNVIC_SYSTICK_LOAD   (*((volatile uint32_t *)0xE000E014))
#define portNVIC_SYSTICK_VAL    (*((volatile uint32_t *)0xE000E018))

/* Priority values for PendSV and SysTick (lowest priority = 0xFF shifted) */
#define portNVIC_PENDSV_PRI     (((uint32_t)configKERNEL_INTERRUPT_PRIORITY) << 16)
#define portNVIC_SYSTICK_PRI    (((uint32_t)configKERNEL_INTERRUPT_PRIORITY) << 24)

/* Initial xPSR value: Thumb bit set (mandatory for Cortex-M) */
#define portINITIAL_XPSR        (0x01000000UL)

/* EXC_RETURN value for returning to Thread mode using PSP */
#define portINITIAL_EXC_RETURN  (0xFFFFFFFDUL)

/* SysTick configuration bits */
#define portNVIC_SYSTICK_CLK    (0x00000004UL)  /* Use processor clock */
#define portNVIC_SYSTICK_INT    (0x00000002UL)  /* Enable interrupt */
#define portNVIC_SYSTICK_EN     (0x00000001UL)  /* Enable counter */

/* ============================================================================
 * Module-Level State
 * ============================================================================ */

/* Critical section nesting depth. Must track nesting because critical
 * sections can be called recursively. Only re-enable interrupts when
 * the outermost critical section exits (count reaches 0). */
static volatile UBaseType_t uxCriticalNesting = 0xAAAAAAAAUL;

/* ============================================================================
 * Stack Initialization
 *
 * pxPortInitialiseStack() - Set up a task's stack frame
 *
 * Called by xTaskCreate() when a new task is created. We must arrange the
 * stack so that when the scheduler first switches to this task, the
 * PendSV handler will restore the correct state and the task will begin
 * executing at its entry function with the correct parameter.
 *
 * The initial stack frame mimics what would be saved during a real context
 * switch: hardware-saved registers (xPSR, PC, LR, R12, R3-R0) at the
 * bottom, software-saved registers (R4-R11) on top.
 *
 * Parameters:
 *   pxTopOfStack: pointer to top of allocated stack memory
 *   pxCode:       task function entry point
 *   pvParameters: argument passed to task function (in R0)
 *
 * Returns: adjusted stack pointer (top of initialized frame)
 * ============================================================================ */
StackType_t *pxPortInitialiseStack(StackType_t *pxTopOfStack,
                                    TaskFunction_t pxCode,
                                    void *pvParameters)
{
    /* ARM AAPCS requires 8-byte stack alignment at public interfaces.
     * Ensure we start aligned, then simulate what hardware exception
     * entry would push. */

    /* Offset to simulate auto-alignment by hardware (Cortex-M3 may
     * insert padding for 8-byte alignment on exception entry) */
    pxTopOfStack--;

    /* Hardware-saved context (pushed automatically on exception entry):
     * These are at the BOTTOM of the saved frame because hardware
     * pushes them first (stack grows downward). */

    *pxTopOfStack = portINITIAL_XPSR;   /* xPSR: Thumb bit MUST be set */
    pxTopOfStack--;

    *pxTopOfStack = ((StackType_t)pxCode) & 0xFFFFFFFEUL;  /* PC: task entry, bit[0] cleared */
    pxTopOfStack--;

    *pxTopOfStack = (StackType_t)prvTaskExitError;  /* LR: error handler if task returns */
    pxTopOfStack--;

    *pxTopOfStack = 0x12121212UL;   /* R12 - distinctive pattern for debugging */
    pxTopOfStack--;

    *pxTopOfStack = 0x03030303UL;   /* R3 */
    pxTopOfStack--;

    *pxTopOfStack = 0x02020202UL;   /* R2 */
    pxTopOfStack--;

    *pxTopOfStack = 0x01010101UL;   /* R1 */
    pxTopOfStack--;

    *pxTopOfStack = (StackType_t)pvParameters;  /* R0: task parameter */

    /* Software-saved context (pushed manually by PendSV handler):
     * R4-R11 are callee-saved registers. We initialize them with
     * distinctive patterns to aid debugging - if you see these values
     * in a register dump, the task hasn't used that register yet. */
    pxTopOfStack--;
    *pxTopOfStack = 0x11111111UL;   /* R11 */
    pxTopOfStack--;
    *pxTopOfStack = 0x10101010UL;   /* R10 */
    pxTopOfStack--;
    *pxTopOfStack = 0x09090909UL;   /* R9 */
    pxTopOfStack--;
    *pxTopOfStack = 0x08080808UL;   /* R8 */
    pxTopOfStack--;
    *pxTopOfStack = 0x07070707UL;   /* R7 */
    pxTopOfStack--;
    *pxTopOfStack = 0x06060606UL;   /* R6 */
    pxTopOfStack--;
    *pxTopOfStack = 0x05050505UL;   /* R5 */
    pxTopOfStack--;
    *pxTopOfStack = 0x04040404UL;   /* R4 */

    return pxTopOfStack;
}

/**
 * prvTaskExitError - Called if a task function returns
 *
 * Tasks should never return (they should call vTaskDelete(NULL) instead).
 * If one does, we trap here. This makes the error visible in a debugger.
 */
static void prvTaskExitError(void)
{
    volatile uint32_t ulDummy = 0;
    portDISABLE_INTERRUPTS();
    (void)ulDummy;
    for (;;) { }
}

/* ============================================================================
 * Scheduler Startup
 *
 * xPortStartScheduler() - Configure hardware and launch the first task
 *
 * This function:
 * 1. Sets PendSV and SysTick to lowest priority
 * 2. Configures SysTick timer for the desired tick rate
 * 3. Initializes the critical nesting count
 * 4. Starts the first task via SVC (Supervisor Call)
 *
 * It never returns - once the first task starts, the scheduler owns the CPU.
 * ============================================================================ */
BaseType_t xPortStartScheduler(void)
{
    /* Set PendSV and SysTick to the lowest priority.
     * This is CRITICAL: PendSV must be lowest so context switches
     * never preempt application ISRs. If PendSV were higher priority,
     * a context switch could occur while an ISR's registers are on the
     * wrong stack, corrupting state. */
    portNVIC_SYSPRI2_REG |= portNVIC_PENDSV_PRI;
    portNVIC_SYSPRI2_REG |= portNVIC_SYSTICK_PRI;

    /* Configure SysTick to generate interrupts at configTICK_RATE_HZ.
     * Reload value = (clock cycles per tick) - 1
     * At 72 MHz and 1000 Hz tick: reload = 72000 - 1 = 71999 */
    portNVIC_SYSTICK_LOAD = (configCPU_CLOCK_HZ / configTICK_RATE_HZ) - 1UL;
    portNVIC_SYSTICK_VAL  = 0UL;  /* Clear current value to start fresh */
    portNVIC_SYSTICK_CTRL = portNVIC_SYSTICK_CLK |
                            portNVIC_SYSTICK_INT |
                            portNVIC_SYSTICK_EN;

    /* Initialize critical nesting count - scheduler is about to start */
    uxCriticalNesting = 0;

    /* Start the first task by triggering SVC.
     * The SVC handler (vPortSVCHandler in portASM.s) will:
     * 1. Load the top-of-stack for the highest-priority ready task
     * 2. Restore its context (R4-R11 from software frame)
     * 3. Set PSP to point to the hardware frame
     * 4. Return to Thread mode using PSP (EXC_RETURN = 0xFFFFFFFD)
     * This causes the hardware to pop R0-R3,R12,LR,PC,xPSR from PSP,
     * effectively "returning" into the task as if it were interrupted. */
    prvPortStartFirstTask();

    /* Should never reach here - prvPortStartFirstTask does not return */
    return 0;
}

/**
 * prvPortStartFirstTask - Trigger SVC to start the first task
 *
 * We read the vector table address from VTOR (0xE000ED08), then read
 * the initial MSP value from the first entry. This resets MSP to the
 * top of the main stack (since we'll be using PSP for tasks from now on).
 * Then we trigger SVC #0 to enter handler mode and start the first task.
 */
static void prvPortStartFirstTask(void)
{
    __asm volatile(
        " ldr r0, =0xE000ED08   \n"  /* VTOR register address */
        " ldr r0, [r0]          \n"  /* Read vector table base address */
        " ldr r0, [r0]          \n"  /* First entry = initial MSP value */
        " msr msp, r0           \n"  /* Reset MSP to initial value */
        " cpsie i               \n"  /* Enable interrupts (needed for SVC) */
        " cpsie f               \n"  /* Enable faults */
        " dsb                   \n"  /* Data sync barrier */
        " isb                   \n"  /* Instruction sync barrier */
        " svc 0                 \n"  /* Trigger SVC - starts first task */
        " nop                   \n"  /* Unreachable after SVC */
    );
}

/* ============================================================================
 * Critical Section Management
 *
 * Critical sections disable FreeRTOS-managed interrupts to protect shared
 * data. They nest safely using uxCriticalNesting counter.
 *
 * Implementation uses BASEPRI rather than PRIMASK. This means interrupts
 * above configMAX_SYSCALL_INTERRUPT_PRIORITY still fire during critical
 * sections - useful for ultra-low-latency ISRs that don't touch FreeRTOS.
 * ============================================================================ */

void vPortEnterCritical(void)
{
    /* Raise BASEPRI to mask FreeRTOS-managed interrupts */
    portDISABLE_INTERRUPTS();
    uxCriticalNesting++;

    /* Memory barrier to ensure the increment is visible before
     * any subsequent memory accesses in the critical section */
    __asm volatile ("dsb" ::: "memory");
    __asm volatile ("isb" ::: "memory");
}

void vPortExitCritical(void)
{
    configASSERT(uxCriticalNesting > 0);
    uxCriticalNesting--;

    if (uxCriticalNesting == 0)
    {
        /* Only re-enable when the outermost critical section exits */
        portENABLE_INTERRUPTS();
    }
}

/* ============================================================================
 * ISR-Safe Interrupt Masking
 *
 * These are used by FreeRTOS "FromISR" API functions to safely enter
 * critical sections from within interrupt handlers.
 *
 * ulPortRaiseBASEPRI: Saves current BASEPRI, then raises it to mask
 *   FreeRTOS-managed interrupts. Returns the old value.
 *
 * vPortSetBASEPRI: Restores BASEPRI to a previously saved value.
 *   If the saved value was 0 (no masking), this unmasks interrupts.
 * ============================================================================ */

uint32_t ulPortRaiseBASEPRI(void)
{
    uint32_t ulOriginalBASEPRI, ulNewBASEPRI;

    ulNewBASEPRI = configMAX_SYSCALL_INTERRUPT_PRIORITY;

    __asm volatile(
        " mrs %0, basepri       \n"  /* Read current BASEPRI */
        " msr basepri, %1      \n"  /* Set new (higher) BASEPRI */
        " isb                   \n"  /* Ensure change takes effect */
        " dsb                   \n"
        : "=r" (ulOriginalBASEPRI)
        : "r" (ulNewBASEPRI)
        : "memory"
    );

    return ulOriginalBASEPRI;
}

void vPortSetBASEPRI(uint32_t ulNewMask)
{
    __asm volatile(
        " msr basepri, %0       \n"  /* Restore saved BASEPRI value */
        :
        : "r" (ulNewMask)
        : "memory"
    );
}

/* ============================================================================
 * Yield from non-ISR context
 *
 * vPortYield() triggers PendSV to perform a context switch.
 * Called by taskYIELD() macro or when a higher-priority task becomes ready.
 * ============================================================================ */
void vPortYield(void)
{
    /* Pend PendSV exception to perform context switch */
    portNVIC_INT_CTRL_REG = portNVIC_PENDSVSET_BIT;

    /* Barriers ensure the PendSV is visible to the CPU before we return.
     * Without these, the CPU might execute additional instructions before
     * recognizing the pending exception. */
    __asm volatile ("dsb" ::: "memory");
    __asm volatile ("isb" ::: "memory");
}

/* ============================================================================
 * End Scheduler (not typically used in embedded systems)
 * ============================================================================ */
void vPortEndScheduler(void)
{
    /* Not implemented - embedded systems run forever.
     * Disable interrupts and halt to prevent undefined behavior. */
    portDISABLE_INTERRUPTS();
    for (;;) { }
}
