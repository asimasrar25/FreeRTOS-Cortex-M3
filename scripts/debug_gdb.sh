#!/bin/bash
# ============================================================================
# debug_gdb.sh - Launch GDB with FreeRTOS debugging commands
#
# Usage:
#   ./scripts/debug_gdb.sh
#
# Prerequisites:
#   1. QEMU must be running with GDB server:
#      ./scripts/run_qemu.sh --debug
#   2. arm-none-eabi-gdb installed
#
# This script launches GDB pre-configured with:
#   - Connection to QEMU's GDB server (port 1234)
#   - Useful breakpoints (main, HardFault, task entry points)
#   - Custom commands for inspecting FreeRTOS state
#   - Display settings optimized for embedded debugging
# ============================================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
FIRMWARE="$PROJECT_DIR/build/firmware.elf"
GDB_INIT="$PROJECT_DIR/scripts/gdb_init.gdb"

# Check firmware
if [ ! -f "$FIRMWARE" ]; then
    echo "Error: $FIRMWARE not found. Run 'make' first."
    exit 1
fi

# Find GDB
GDB=""
for cmd in arm-none-eabi-gdb gdb-multiarch; do
    if command -v "$cmd" &> /dev/null; then
        GDB="$cmd"
        break
    fi
done

if [ -z "$GDB" ]; then
    echo "Error: No ARM GDB found."
    echo "Install: sudo apt install gdb-multiarch"
    exit 1
fi

echo "Connecting GDB to QEMU (port 1234)..."
echo "Make sure QEMU is running: ./scripts/run_qemu.sh --debug"
echo ""

# Launch GDB with init commands
exec "$GDB" "$FIRMWARE" \
    -ex "set confirm off" \
    -ex "set pagination off" \
    -ex "target remote :1234" \
    -ex "load" \
    -ex "break main" \
    -ex "break HardFault_Handler" \
    -ex "break vApplicationStackOverflowHook" \
    -ex "break vApplicationMallocFailedHook" \
    -ex "info break" \
    -ex "echo \n=== GDB Connected ===\n" \
    -ex "echo Useful commands:\n" \
    -ex "echo   c                - Continue execution\n" \
    -ex "echo   info registers   - Show all registers\n" \
    -ex "echo   p/x \$psp         - Show Process Stack Pointer\n" \
    -ex "echo   p/x \$msp         - Show Main Stack Pointer\n" \
    -ex "echo   x/32x \$psp       - Dump task stack (32 words)\n" \
    -ex "echo   p pxCurrentTCB   - Show current task TCB\n" \
    -ex "echo   p *pxCurrentTCB  - Show current TCB contents\n" \
    -ex "echo   bt               - Backtrace\n" \
    -ex "echo   n/s              - Next/Step\n" \
    -ex "echo ===========================\n\n" \
    -ex "continue"
