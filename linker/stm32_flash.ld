/*
 * STM32F103 Linker Script for ARM Cortex-M3
 * Target: STM32F103C8T6 (Blue Pill) - 64KB Flash, 20KB SRAM
 *
 * Memory Map:
 *   FLASH: 0x08000000 - 0x0800FFFF (64KB)
 *   SRAM:  0x20000000 - 0x20004FFF (20KB)
 *
 * The Cortex-M3 fetches the initial SP from address 0x00000000 and the
 * reset vector from 0x00000004. On STM32, FLASH is aliased to 0x00000000
 * at boot, so the vector table at 0x08000000 is accessible at 0x00000000.
 *
 * Section Layout in FLASH:
 *   .isr_vector  - Interrupt vector table (must be first, at FLASH origin)
 *   .text        - Code (.text, .rodata, ARM exception tables)
 *   .data_init   - Initial values for .data (copied to SRAM at startup)
 *
 * Section Layout in SRAM:
 *   .data        - Initialized global/static variables (copied from FLASH)
 *   .bss         - Zero-initialized global/static variables
 *   ._heap       - Dynamic memory allocation region
 *   [stack]      - Grows downward from top of SRAM
 */

/* Entry point - Reset_Handler is the first code executed after reset */
ENTRY(Reset_Handler)

/* Memory regions definition
 * ORIGIN: start address of the region
 * LENGTH: size of the region
 */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
    SRAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}

/* Stack and heap sizes - these are used by the startup code and FreeRTOS
 * The main stack (MSP) is used in handler mode (interrupts/exceptions).
 * FreeRTOS tasks each get their own stack allocated from the heap or
 * statically defined. The MSP stack here is for pre-scheduler code and ISRs.
 */
_stack_size = 0x400;  /* 1KB for MSP (handler mode stack) */
_heap_size  = 0x2000; /* 8KB heap for FreeRTOS task stacks and dynamic allocation */

/* Top of SRAM - initial stack pointer value
 * ARM Cortex-M3 stack is full-descending: SP points to last pushed item,
 * and decrements before push. So initial SP = top of allocated stack region.
 */
_estack = ORIGIN(SRAM) + LENGTH(SRAM);

SECTIONS
{
    /* Vector table must be placed at the very beginning of FLASH.
     * The Cortex-M3 hardware reads the first two words:
     *   [0x00000000] Initial SP value
     *   [0x00000004] Reset vector (address of Reset_Handler)
     * Remaining entries are exception/interrupt vectors.
     */
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))   /* KEEP prevents linker garbage collection */
        . = ALIGN(4);
    } > FLASH

    /* Code section - contains all executable code and read-only data.
     * .text    : compiled machine code
     * .rodata  : read-only data (const variables, string literals)
     * .glue_7  : ARM/Thumb interworking stubs (ARM to Thumb)
     * .glue_7t : ARM/Thumb interworking stubs (Thumb to ARM)
     * .eh_frame: exception handling frame (C++ unwind info, usually empty)
     */
    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text*)
        *(.glue_7)
        *(.glue_7t)
        *(.eh_frame)

        /* Read-only data immediately follows code in FLASH */
        *(.rodata)
        *(.rodata*)

        . = ALIGN(4);
        _etext = .;   /* End of text+rodata in FLASH */
    } > FLASH

    /* ARM exception table sections - used for stack unwinding.
     * Required by some toolchains even for C-only projects.
     */
    .ARM.extab :
    {
        *(.ARM.extab* .gnu.linkonce.armextab.*)
    } > FLASH

    .ARM :
    {
        __exidx_start = .;
        *(.ARM.exidx*)
        __exidx_end = .;
    } > FLASH

    /* Initialized data section.
     * Variables with initial values (e.g., int x = 42) live in SRAM at runtime
     * but their initial values are stored in FLASH. The startup code copies
     * from FLASH (_sidata) to SRAM (_sdata .. _edata).
     *
     * AT>FLASH: Load address (where initial values are stored)
     * >SRAM:   Virtual/runtime address (where variables are accessed)
     */
    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;    /* Start of .data in SRAM */

        *(.data)
        *(.data*)

        . = ALIGN(4);
        _edata = .;    /* End of .data in SRAM */
    } > SRAM AT> FLASH

    /* Uninitialized data section (Block Started by Symbol).
     * Variables without explicit initialization (e.g., int count;) are placed
     * here. The startup code zeros this entire region before calling main().
     * NOLOAD: linker does not allocate space in the output file for this section.
     */
    .bss :
    {
        . = ALIGN(4);
        _sbss = .;     /* Start of .bss in SRAM */
        __bss_start__ = _sbss;

        *(.bss)
        *(.bss*)
        *(COMMON)      /* Uninitialized globals from C files */

        . = ALIGN(4);
        _ebss = .;     /* End of .bss in SRAM */
        __bss_end__ = _ebss;
    } > SRAM

    /* Heap section - used for dynamic memory allocation.
     * FreeRTOS uses this for task stacks (with heap_4.c allocator).
     * Located after .bss, grows upward toward the stack.
     */
    ._heap :
    {
        . = ALIGN(8);  /* 8-byte alignment for double-word access */
        _heap_start = .;
        . = . + _heap_size;
        . = ALIGN(8);
        _heap_end = .;
    } > SRAM

    /* Stack collision detection:
     * Verify that heap + stack don't exceed available SRAM.
     * The stack grows DOWN from _estack, heap grows UP from _heap_start.
     * If this ASSERT fires, reduce heap/stack sizes or optimize RAM usage.
     */
    ASSERT((_heap_end + _stack_size) <= _estack,
           "ERROR: SRAM overflow - heap and stack regions collide")

    /* Provide symbols for stack boundaries (used by fault handlers) */
    _stack_start = _estack - _stack_size;

    /* Discard debug sections to reduce binary size for embedded targets */
    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
    }
}
