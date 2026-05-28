/**
 * interrupt.c - Interrupt Management and Fault Handlers
 *
 * Implements:
 * 1. HardFault handler with full register dump
 * 2. NVIC management utilities (enable, priority, pending)
 * 3. Fault status register decoding
 * 4. Crash diagnostic output
 *
 * Cortex-M3 Exception Model:
 *
 * Exception priorities (lower number = higher priority):
 *   -3: Reset (highest, always taken)
 *   -2: NMI (non-maskable)
 *   -1: HardFault (escalation from other faults)
 *    0+: Configurable priority exceptions (SVC, PendSV, SysTick, IRQs)
 *
 * Fault Escalation:
 *   If a fault occurs and its handler cannot execute (disabled, same/lower
 *   priority already active), it escalates to HardFault. HardFault is the
 *   "catch-all" fault handler.
 *
 * Exception Stack Frame:
 *   On exception entry, hardware pushes to the ACTIVE stack (PSP or MSP):
 *     [SP+28] xPSR
 *     [SP+24] PC     <-- Address of instruction that was interrupted
 *     [SP+20] LR     <-- Caller's return address
 *     [SP+16] R12
 *     [SP+12] R3
 *     [SP+8]  R2
 *     [SP+4]  R1
 *     [SP+0]  R0     <-- SP points here after push
 *
 * EXC_RETURN (in LR during handler):
 *   Bit 2: Stack pointer used (0=MSP, 1=PSP)
 *   Used to determine which stack the exception frame is on.
 */

#include "stm32f103.h"
#include "drivers.h"
#include "FreeRTOS.h"
#include "task.h"

/* Stack frame offsets (in words) as pushed by hardware on exception entry */
#define FRAME_R0_OFFSET     0
#define FRAME_R1_OFFSET     1
#define FRAME_R2_OFFSET     2
#define FRAME_R3_OFFSET     3
#define FRAME_R12_OFFSET    4
#define FRAME_LR_OFFSET     5
#define FRAME_PC_OFFSET     6
#define FRAME_XPSR_OFFSET   7

/**
 * fault_dump_registers - Print saved register state from exception frame
 *
 * @param stack_frame: Pointer to the exception stack frame (on PSP or MSP)
 *
 * This function extracts and prints all registers that were saved by the
 * exception entry hardware. The PC value is particularly important - it
 * shows the exact instruction that caused the fault.
 */
static void fault_dump_registers(uint32_t *stack_frame)
{
    uart_puts("\n=== HARD FAULT REGISTER DUMP ===\n");
    uart_printf("  R0  = %x\n", stack_frame[FRAME_R0_OFFSET]);
    uart_printf("  R1  = %x\n", stack_frame[FRAME_R1_OFFSET]);
    uart_printf("  R2  = %x\n", stack_frame[FRAME_R2_OFFSET]);
    uart_printf("  R3  = %x\n", stack_frame[FRAME_R3_OFFSET]);
    uart_printf("  R12 = %x\n", stack_frame[FRAME_R12_OFFSET]);
    uart_printf("  LR  = %x\n", stack_frame[FRAME_LR_OFFSET]);
    uart_printf("  PC  = %x  <-- Faulting instruction\n",
                stack_frame[FRAME_PC_OFFSET]);
    uart_printf("  xPSR= %x\n", stack_frame[FRAME_XPSR_OFFSET]);
}

/**
 * fault_decode_cfsr - Decode and print Configurable Fault Status Register
 *
 * CFSR contains three sub-registers:
 * - MMFSR (bits 7:0):   Memory Management Fault Status
 * - BFSR (bits 15:8):   Bus Fault Status
 * - UFSR (bits 31:16):  Usage Fault Status
 */
static void fault_decode_cfsr(void)
{
    uint32_t cfsr = SCB->CFSR;

    uart_puts("\n=== FAULT STATUS DECODE ===\n");
    uart_printf("  CFSR = %x\n", cfsr);

    /* Memory Management Faults */
    if (cfsr & 0x000000FF)
    {
        uart_puts("  MemManage Fault:\n");
        if (cfsr & (1 << 0)) uart_puts("    - Instruction access violation\n");
        if (cfsr & (1 << 1)) uart_puts("    - Data access violation\n");
        if (cfsr & (1 << 3)) uart_puts("    - Unstacking error (return from exception)\n");
        if (cfsr & (1 << 4)) uart_puts("    - Stacking error (exception entry)\n");
        if (cfsr & (1 << 7))
        {
            uart_printf("    - Fault address: %x\n", SCB->MMFAR);
        }
    }

    /* Bus Faults */
    if (cfsr & 0x0000FF00)
    {
        uart_puts("  Bus Fault:\n");
        if (cfsr & (1 << 8))  uart_puts("    - Instruction bus error\n");
        if (cfsr & (1 << 9))  uart_puts("    - Precise data bus error\n");
        if (cfsr & (1 << 10)) uart_puts("    - Imprecise data bus error\n");
        if (cfsr & (1 << 11)) uart_puts("    - Unstacking error\n");
        if (cfsr & (1 << 12)) uart_puts("    - Stacking error\n");
        if (cfsr & (1 << 15))
        {
            uart_printf("    - Fault address: %x\n", SCB->BFAR);
        }
    }

    /* Usage Faults */
    if (cfsr & 0xFFFF0000)
    {
        uart_puts("  Usage Fault:\n");
        if (cfsr & (1 << 16)) uart_puts("    - Undefined instruction\n");
        if (cfsr & (1 << 17)) uart_puts("    - Invalid state (Thumb bit)\n");
        if (cfsr & (1 << 18)) uart_puts("    - Invalid PC load (bad EXC_RETURN)\n");
        if (cfsr & (1 << 19)) uart_puts("    - No coprocessor\n");
        if (cfsr & (1 << 24)) uart_puts("    - Unaligned access\n");
        if (cfsr & (1 << 25)) uart_puts("    - Divide by zero\n");
    }
}

/**
 * fault_dump_hfsr - Decode Hard Fault Status Register
 *
 * HFSR tells us WHY the hard fault occurred:
 * - VECTTBL: Bus fault on vector table read
 * - FORCED: Escalation from a configurable fault (most common)
 * - DEBUGEVT: Fault during debug event
 */
static void fault_decode_hfsr(void)
{
    uint32_t hfsr = SCB->HFSR;

    uart_printf("  HFSR = %x\n", hfsr);

    if (hfsr & (1UL << 1))
        uart_puts("    - Bus fault on vector table read\n");
    if (hfsr & (1UL << 30))
        uart_puts("    - Forced: escalated from configurable fault\n");
    if (hfsr & (1UL << 31))
        uart_puts("    - Debug event fault\n");
}

/**
 * hard_fault_handler_c - C-language HardFault handler
 *
 * Called from the assembly trampoline with the correct stack pointer.
 * Prints comprehensive crash diagnostics to UART.
 *
 * @param stack_frame: Exception stack frame pointer (PSP or MSP)
 * @param lr_value:    EXC_RETURN value (tells us which stack was active)
 */
void hard_fault_handler_c(uint32_t *stack_frame, uint32_t lr_value)
{
    uart_puts("\n\n!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    uart_puts("!!!   HARD FAULT EXCEPTION    !!!\n");
    uart_puts("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");

    /* Determine which stack was in use */
    if (lr_value & 0x4)
    {
        uart_puts("\n  Exception on: PSP (Task stack)\n");
        uart_printf("  Active task: %s\n", pcTaskGetName(NULL));
    }
    else
    {
        uart_puts("\n  Exception on: MSP (Handler/kernel stack)\n");
    }

    uart_printf("  EXC_RETURN = %x\n", lr_value);

    /* Print register dump from exception frame */
    fault_dump_registers(stack_frame);

    /* Decode fault status registers */
    fault_decode_cfsr();
    fault_decode_hfsr();

    /* Print current stack pointer values for GDB inspection */
    uart_puts("\n=== STACK POINTERS ===\n");
    uart_printf("  MSP = %x\n", __get_MSP());
    uart_printf("  PSP = %x\n", __get_PSP());

    /* Print task info if available */
    uart_puts("\n=== TASK STATE ===\n");
    uart_printf("  Current task: %s\n", pcTaskGetName(NULL));
    uart_printf("  Tick count:   %u\n", (uint32_t)xTaskGetTickCount());

    uart_puts("\nSystem halted. Connect GDB for post-mortem analysis.\n");
    uart_puts("Use: info registers, x/32x $psp, bt\n");

    /* Halt in a debugger-friendly way */
    __asm volatile ("bkpt #0");

    for (;;)
    {
        __NOP();
    }
}

/**
 * HardFault_Handler - Assembly entry point for HardFault
 *
 * Determines which stack pointer was active when the fault occurred
 * (by examining bit 2 of EXC_RETURN in LR), then calls the C handler
 * with the correct stack frame pointer.
 *
 * bit[2] of EXC_RETURN:
 *   0 = MSP was active (fault in handler mode or pre-OS code)
 *   1 = PSP was active (fault in a task)
 */
__attribute__((naked))
void HardFault_Handler(void)
{
    __asm volatile(
        " tst lr, #4            \n"  /* Test bit 2 of EXC_RETURN */
        " ite eq                \n"  /* If-Then-Else block */
        " mrseq r0, msp         \n"  /* If 0: stack frame is on MSP */
        " mrsne r0, psp         \n"  /* If 1: stack frame is on PSP */
        " mov r1, lr            \n"  /* Pass EXC_RETURN as second arg */
        " b hard_fault_handler_c\n"  /* Branch to C handler */
    );
}

/* ============================================================================
 * NVIC Utility Functions
 * ============================================================================ */

/**
 * nvic_enable_irq - Enable a peripheral interrupt in the NVIC
 *
 * @param irq_num: IRQ number (0-67 for STM32F103)
 *
 * NVIC uses 32-bit enable registers (ISER[0..7]).
 * IRQ 0-31 in ISER[0], IRQ 32-63 in ISER[1], etc.
 */
void nvic_enable_irq(uint32_t irq_num)
{
    NVIC->ISER[irq_num >> 5] = (1UL << (irq_num & 0x1F));
}

/**
 * nvic_disable_irq - Disable a peripheral interrupt
 */
void nvic_disable_irq(uint32_t irq_num)
{
    NVIC->ICER[irq_num >> 5] = (1UL << (irq_num & 0x1F));
}

/**
 * nvic_set_priority - Set interrupt priority level
 *
 * @param irq_num:  IRQ number
 * @param priority: Priority value (0-15, where 0 is highest)
 *
 * STM32F103 uses 4 priority bits in the upper nibble of IP[n].
 */
void nvic_set_priority(uint32_t irq_num, uint8_t priority)
{
    NVIC->IP[irq_num] = (priority << 4) & 0xF0;
}

/**
 * nvic_set_pending - Software-trigger an interrupt
 */
void nvic_set_pending(uint32_t irq_num)
{
    NVIC->ISPR[irq_num >> 5] = (1UL << (irq_num & 0x1F));
}

/**
 * nvic_clear_pending - Clear a pending interrupt flag
 */
void nvic_clear_pending(uint32_t irq_num)
{
    NVIC->ICPR[irq_num >> 5] = (1UL << (irq_num & 0x1F));
}

/**
 * fault_enable_all - Enable all configurable fault handlers
 *
 * By default, MemManage, BusFault, and UsageFault are disabled.
 * When disabled, they escalate to HardFault. Enabling them allows
 * more specific fault diagnosis.
 */
void fault_enable_all(void)
{
    SCB->SHCSR |= SCB_SHCSR_MEMFAULTENA |
                  SCB_SHCSR_BUSFAULTENA |
                  SCB_SHCSR_USGFAULTENA;
}
