/**
 * portASM.s - FreeRTOS Cortex-M3 Context Switch Assembly
 *
 * This is the most critical file in the entire FreeRTOS port.
 * It implements the actual context switching mechanism that allows
 * multiple tasks to share a single CPU.
 *
 * ┌─────────────────────────────────────────────────────────────────┐
 * │                    CONTEXT SWITCH FLOW                           │
 * ├─────────────────────────────────────────────────────────────────┤
 * │                                                                 │
 * │  1. SysTick fires (or taskYIELD called)                        │
 * │  2. PendSV is set to pending                                    │
 * │  3. Once all higher-priority ISRs complete, PendSV executes     │
 * │  4. PendSV handler:                                             │
 * │     a. Hardware has already pushed {R0-R3,R12,LR,PC,xPSR}     │
 * │     b. Read PSP (Process Stack Pointer of interrupted task)     │
 * │     c. Save R4-R11 onto the task's stack (software frame)       │
 * │     d. Save new PSP into task's TCB (pxCurrentTCB->pxTopOfStack)│
 * │     e. Call vTaskSwitchContext() to select next task             │
 * │     f. Load new task's PSP from its TCB                         │
 * │     g. Restore R4-R11 from new task's stack                     │
 * │     h. Set PSP to new task's stack position                     │
 * │     i. Return (EXC_RETURN = 0xFFFFFFFD)                        │
 * │     j. Hardware pops {R0-R3,R12,LR,PC,xPSR} from new PSP      │
 * │     k. New task resumes execution                               │
 * │                                                                 │
 * └─────────────────────────────────────────────────────────────────┘
 *
 * Stack Usage:
 * - MSP (Main Stack Pointer): Used in Handler mode (all ISRs)
 * - PSP (Process Stack Pointer): Used in Thread mode (all tasks)
 *
 * EXC_RETURN Values (Cortex-M3):
 * - 0xFFFFFFF1: Return to Handler mode, use MSP
 * - 0xFFFFFFF9: Return to Thread mode, use MSP
 * - 0xFFFFFFFD: Return to Thread mode, use PSP  <-- FreeRTOS uses this
 */

    .syntax unified
    .cpu cortex-m3
    .fpu softvfp
    .thumb

/* configMAX_SYSCALL_INTERRUPT_PRIORITY value (must match FreeRTOSConfig.h)
 * = configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS)
 * = 5 << (8 - 4) = 5 << 4 = 80 = 0x50 */
.equ configMAX_SYSCALL_INTERRUPT_PRIORITY, 0x50

/* External references needed by this module */
    .extern pxCurrentTCB        /* Pointer to current task's TCB */
    .extern vTaskSwitchContext  /* Scheduler function to select next task */

/* ============================================================================
 * xPortPendSVHandler - PendSV Exception Handler (Context Switch)
 *
 * This handler performs the actual task-to-task context switch.
 * It is triggered by setting the PendSV pending bit in ICSR.
 *
 * Entry conditions:
 * - Hardware has already saved {R0-R3, R12, LR, PC, xPSR} onto PSP
 * - We are now in Handler mode using MSP
 * - LR contains EXC_RETURN value (0xFFFFFFFD for Thread/PSP return)
 *
 * Register usage in this handler:
 *   R0: PSP value / scratch
 *   R1: address of pxCurrentTCB
 *   R2: value of pxCurrentTCB (pointer to current TCB)
 *   R3: configMAX_SYSCALL_INTERRUPT_PRIORITY
 *   R4-R11: being saved/restored (task context)
 *
 * IMPORTANT: This function is declared .type function and .global so the
 * linker can resolve the vector table reference. The 'naked' equivalent
 * is achieved by us managing the full entry/exit without compiler help.
 * ============================================================================ */
    .section .text.PendSV_Handler
    .global PendSV_Handler
    .type PendSV_Handler, %function
PendSV_Handler:
    /* ---- Save current task context ----
     *
     * At this point, the hardware has already pushed the "exception frame"
     * (R0-R3, R12, LR, PC, xPSR) onto the task's stack (PSP).
     * We need to save the remaining registers (R4-R11) that the hardware
     * does NOT automatically save. */

    mrs r0, psp                 /* R0 = current task's PSP (after hw push) */
    isb                         /* Instruction barrier after MSR */

    /* Get pointer to pxCurrentTCB.
     * pxCurrentTCB is a global variable containing a pointer to the TCB
     * of the currently running task. The first field of the TCB is
     * pxTopOfStack - the saved stack pointer for that task. */
    ldr r3, =pxCurrentTCB       /* R3 = &pxCurrentTCB */
    ldr r2, [r3]                /* R2 = pxCurrentTCB (pointer to current TCB) */

    /* Save R4-R11 onto the current task's stack.
     * STMDB: Store Multiple, Decrement Before.
     * This pushes R4-R11 onto the stack pointed to by R0, decrementing R0.
     * After this, R0 points to the new top of the task's saved context. */
    stmdb r0!, {r4-r11}         /* Push R4-R11 onto task stack, R0 updated */

    /* Save the updated PSP (with R4-R11 saved) into the task's TCB.
     * TCB->pxTopOfStack is the first field (offset 0) of the TCB struct. */
    str r0, [r2]                /* pxCurrentTCB->pxTopOfStack = R0 (new PSP) */

    /* ---- Call the scheduler to select the next task ----
     *
     * We must save LR (which contains EXC_RETURN) because the C function
     * call will overwrite LR. We push R3 too to maintain 8-byte alignment
     * (ARM calling convention requires 8-byte stack alignment). */
    stmdb sp!, {r3, r14}        /* Save R3 and LR on MSP (handler stack) */

    /* Raise interrupt priority to prevent other FreeRTOS-managed interrupts
     * from executing during the context switch. This protects pxCurrentTCB
     * from being modified by a nested ISR calling a FreeRTOS API. */
    mov r0, #configMAX_SYSCALL_INTERRUPT_PRIORITY
    msr basepri, r0             /* Mask lower-priority interrupts */
    dsb                         /* Ensure BASEPRI write completes */
    isb

    /* Call the scheduler to determine which task should run next.
     * vTaskSwitchContext() updates pxCurrentTCB to point to the
     * highest-priority ready task. */
    bl vTaskSwitchContext

    /* Restore interrupt priority (allow FreeRTOS-managed interrupts again) */
    mov r0, #0
    msr basepri, r0             /* Unmask all interrupts */

    /* Restore saved R3 (pxCurrentTCB address) and LR (EXC_RETURN) */
    ldmia sp!, {r3, r14}        /* Pop R3 and LR from MSP */

    /* ---- Restore next task context ----
     *
     * pxCurrentTCB now points to the NEXT task (updated by scheduler).
     * Load its saved PSP from its TCB. */
    ldr r1, [r3]                /* R1 = new pxCurrentTCB */
    ldr r0, [r1]                /* R0 = new task's pxTopOfStack */

    /* Restore R4-R11 from the new task's stack.
     * LDMIA: Load Multiple, Increment After.
     * This pops R4-R11 from the stack, incrementing R0 past them. */
    ldmia r0!, {r4-r11}         /* Pop R4-R11 from new task stack */

    /* Set PSP to point to the new task's stack (after R4-R11 are popped).
     * The remaining hardware frame {R0-R3,R12,LR,PC,xPSR} is still on
     * the stack and will be popped automatically by the exception return. */
    msr psp, r0                 /* Set PSP for the new task */
    isb                         /* Ensure PSP write takes effect */

    /* Return from exception using EXC_RETURN in LR.
     * Value 0xFFFFFFFD means: return to Thread mode, use PSP.
     * The hardware will pop {R0-R3,R12,LR,PC,xPSR} from PSP automatically,
     * resuming the new task at its previously interrupted PC. */
    bx lr

    .size PendSV_Handler, . - PendSV_Handler


/* ============================================================================
 * vPortSVCHandler - SVC Exception Handler (First Task Launch)
 *
 * This handler is called ONCE when the scheduler starts (via SVC #0 in
 * prvPortStartFirstTask). Its job is to launch the very first task.
 *
 * At scheduler start:
 * - pxCurrentTCB points to the highest-priority ready task
 * - That task's stack has been initialized by pxPortInitialiseStack
 * - We need to restore the task's context and "return" into it
 *
 * After this handler executes, the processor is in Thread mode using PSP,
 * running the first task. All subsequent context switches use PendSV.
 *
 * Flow:
 * 1. Read pxCurrentTCB to get the first task's TCB
 * 2. Load pxTopOfStack from the TCB (stack with initialized context)
 * 3. Restore R4-R11 (software context)
 * 4. Set PSP to remaining stack (hardware context)
 * 5. Set MSP back to initial value (clean handler stack)
 * 6. Switch to using PSP via CONTROL register
 * 7. Return with EXC_RETURN=0xFFFFFFFD (hardware pops rest from PSP)
 * ============================================================================ */
    .section .text.SVC_Handler
    .global SVC_Handler
    .type SVC_Handler, %function
SVC_Handler:
    /* Load the first task's stack pointer from its TCB */
    ldr r3, =pxCurrentTCB       /* R3 = &pxCurrentTCB */
    ldr r1, [r3]                /* R1 = pxCurrentTCB */
    ldr r0, [r1]                /* R0 = first task's pxTopOfStack */

    /* Restore R4-R11 (the software-saved portion of the context).
     * These were placed on the stack by pxPortInitialiseStack(). */
    ldmia r0!, {r4-r11}         /* Pop R4-R11, R0 advances past them */

    /* Set PSP to point to the hardware frame portion of the stack.
     * After ldmia, R0 points to where {R0-R3,R12,LR,PC,xPSR} begins. */
    msr psp, r0                 /* Process Stack Pointer = task stack */
    isb

    /* Ensure BASEPRI is clear (all interrupts unmasked for the first task) */
    mov r0, #0
    msr basepri, r0

    /* Set LR to EXC_RETURN value for Thread mode + PSP.
     * When we execute 'bx lr', the hardware will:
     * 1. Recognize the magic EXC_RETURN value
     * 2. Switch from Handler mode to Thread mode
     * 3. Switch from MSP to PSP
     * 4. Pop {R0-R3,R12,LR,PC,xPSR} from PSP
     * 5. Begin executing at PC (the task entry point) */
    orr r14, #0xd               /* LR = 0xFFFFFFFD (Thread mode, PSP) */

    /* Return from exception - starts the first task */
    bx r14

    .size SVC_Handler, . - SVC_Handler


/* ============================================================================
 * xPortSysTickHandler - SysTick Timer Interrupt Handler
 *
 * Called every tick (1 ms at 1 kHz). Increments the tick count and
 * checks if a context switch is needed (e.g., a higher-priority task
 * became ready, or time slice expired for round-robin tasks).
 *
 * This is implemented in C but declared here for reference.
 * The actual implementation calls xTaskIncrementTick() and if it returns
 * pdTRUE (switch needed), sets PendSV pending.
 *
 * Note: We implement this in C in systick.c for readability, but declare
 * the entry point here. The vector table uses the SysTick_Handler name
 * which is mapped to xPortSysTickHandler via FreeRTOSConfig.h.
 * ============================================================================ */

    .end
