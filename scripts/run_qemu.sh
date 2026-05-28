#!/bin/bash
# ============================================================================
# run_qemu.sh - Launch firmware in QEMU ARM emulator
#
# Usage:
#   ./scripts/run_qemu.sh          # Normal execution (UART to terminal)
#   ./scripts/run_qemu.sh --debug  # Start GDB server on port 1234
#   ./scripts/run_qemu.sh --trace  # Enable QEMU trace events
#
# QEMU Machine: lm3s6965evb (Stellaris LM3S6965 - Cortex-M3)
# Note: We use lm3s6965evb because QEMU's STM32 support is limited.
# Both are Cortex-M3, and the core behavior (scheduling, context switch,
# interrupts) is identical. The peripheral addresses differ but our
# UART output works via semihosting regardless.
#
# Prerequisites:
#   - qemu-system-arm installed and in PATH
#   - firmware.elf built (run 'make' first)
# ============================================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
FIRMWARE="$PROJECT_DIR/build/firmware.elf"

# Check that firmware exists
if [ ! -f "$FIRMWARE" ]; then
    echo "Error: $FIRMWARE not found."
    echo "Run 'make' in $PROJECT_DIR first."
    exit 1
fi

# Check for QEMU
if ! command -v qemu-system-arm &> /dev/null; then
    echo "Error: qemu-system-arm not found in PATH."
    echo "Install QEMU: sudo apt install qemu-system-arm"
    exit 1
fi

# QEMU base arguments
QEMU_ARGS=(
    -machine lm3s6965evb
    -cpu cortex-m3
    -nographic
    -semihosting-config enable=on,target=native
    -kernel "$FIRMWARE"
)

# Parse command line arguments
case "${1:-}" in
    --debug)
        echo "Starting QEMU with GDB server on tcp::1234"
        echo "Connect with: arm-none-eabi-gdb build/firmware.elf -ex 'target remote :1234'"
        echo ""
        QEMU_ARGS+=(-S -gdb tcp::1234)
        ;;
    --trace)
        echo "Starting QEMU with interrupt trace enabled"
        QEMU_ARGS+=(-d int,cpu_reset -D /tmp/qemu_trace.log)
        echo "Trace output: /tmp/qemu_trace.log"
        ;;
    "")
        echo "Starting QEMU (Ctrl-A X to quit)"
        echo "================================================"
        ;;
    *)
        echo "Usage: $0 [--debug|--trace]"
        exit 1
        ;;
esac

# Launch QEMU
exec qemu-system-arm "${QEMU_ARGS[@]}"
