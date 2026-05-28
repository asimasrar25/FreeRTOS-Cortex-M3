# GDB Initialization Script for FreeRTOS Cortex-M3 Debugging
#
# Load with: arm-none-eabi-gdb -x scripts/gdb_init.gdb build/firmware.elf
#
# Provides custom commands for FreeRTOS state inspection.

# Connect to QEMU
target remote :1234

# Display settings
set print pretty on
set print array on
set pagination off
set confirm off

# Load symbols
load

# Breakpoints on critical events
break HardFault_Handler
break vApplicationStackOverflowHook
break vApplicationMallocFailedHook

# Custom commands

define task-info
    printf "\n=== Current Task ===\n"
    printf "Name:     %s\n", pxCurrentTCB->pcTaskName
    printf "Priority: %d\n", pxCurrentTCB->uxPriority
    printf "Stack:    0x%08x (top)\n", pxCurrentTCB->pxTopOfStack
    printf "Stack:    0x%08x (base)\n", pxCurrentTCB->pxStack
    printf "Tick:     %d\n", xTickCount
    printf "PSP:      0x%08x\n", $psp
    printf "MSP:      0x%08x\n", $msp
    printf "====================\n\n"
end
document task-info
Print information about the currently running FreeRTOS task.
end

define dump-frame
    printf "\n=== Exception Frame (PSP) ===\n"
    set $frame = (uint32_t *)$psp
    printf "R0   = 0x%08x\n", $frame[0]
    printf "R1   = 0x%08x\n", $frame[1]
    printf "R2   = 0x%08x\n", $frame[2]
    printf "R3   = 0x%08x\n", $frame[3]
    printf "R12  = 0x%08x\n", $frame[4]
    printf "LR   = 0x%08x (return addr)\n", $frame[5]
    printf "PC   = 0x%08x (interrupted)\n", $frame[6]
    printf "xPSR = 0x%08x\n", $frame[7]
    printf "=============================\n\n"
end
document dump-frame
Dump the hardware exception frame from the Process Stack Pointer.
Use when stopped in an exception handler to see interrupted context.
end

define ready-tasks
    printf "\n=== Ready Task Lists ===\n"
    set $i = 0
    while $i < 8
        if pxReadyTasksLists[$i].uxNumberOfItems > 0
            printf "Priority %d: %d task(s) ready\n", $i, pxReadyTasksLists[$i].uxNumberOfItems
        end
        set $i = $i + 1
    end
    printf "========================\n\n"
end
document ready-tasks
Show how many tasks are in each priority ready list.
end

define heap-info
    printf "\n=== Heap Status ===\n"
    printf "Free:     %d bytes\n", xPortGetFreeHeapSize()
    printf "Min ever: %d bytes\n", xPortGetMinimumEverFreeHeapSize()
    printf "Total:    %d bytes\n", 8192
    printf "===================\n\n"
end
document heap-info
Show FreeRTOS heap allocation status.
end

define cortex-m3-regs
    printf "\n=== Cortex-M3 System Registers ===\n"
    printf "CONTROL: 0x%08x\n", $control
    printf "BASEPRI: 0x%08x\n", $basepri
    printf "PRIMASK: 0x%08x\n", $primask
    printf "FAULTMASK: 0x%08x\n", $faultmask
    printf "MSP:     0x%08x\n", $msp
    printf "PSP:     0x%08x\n", $psp
    printf "LR:      0x%08x\n", $lr
    printf "PC:      0x%08x\n", $pc
    printf "xPSR:    0x%08x\n", $xpsr
    printf "==================================\n\n"
end
document cortex-m3-regs
Show Cortex-M3 special registers (CONTROL, BASEPRI, stack pointers).
end

# Print welcome message
printf "\n"
printf "=== FreeRTOS Cortex-M3 GDB Session ===\n"
printf "Custom commands:\n"
printf "  task-info     - Current task details\n"
printf "  dump-frame    - Exception frame from PSP\n"
printf "  ready-tasks   - Ready list summary\n"
printf "  heap-info     - Heap allocation status\n"
printf "  cortex-m3-regs - Special CPU registers\n"
printf "======================================\n\n"
