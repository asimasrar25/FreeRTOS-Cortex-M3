/**
 * uart.c - USART1 Driver for Debug Output
 *
 * Implements a lightweight UART driver for USART1 on STM32F103.
 * Used for debug logging, task state output, and semihosting fallback.
 *
 * USART1 Pin Configuration:
 *   TX: PA9  (Alternate Function Push-Pull, 50 MHz)
 *   RX: PA10 (Input Floating)
 *
 * Baud Rate Calculation:
 *   USART1 is on APB2 (72 MHz clock)
 *   BRR = fPCLK / (16 * BaudRate)
 *   For 115200 baud: BRR = 72000000 / (16 * 115200) = 39.0625
 *   Mantissa = 39 (0x27), Fraction = 0.0625 * 16 = 1
 *   BRR register value = (39 << 4) | 1 = 0x271
 *
 * This driver supports both real UART output (for QEMU with proper
 * machine model) and ARM semihosting (for debug output via GDB).
 */

#include <stdarg.h>
#include <string.h>
#include "stm32f103.h"
#include "drivers.h"
#include "FreeRTOS.h"
#include "task.h"

/* Baud rate configuration */
#define UART_BAUD_RATE  115200UL
#define UART_PCLK       72000000UL  /* APB2 clock frequency */

/* Baud rate derived values */

/**
 * uart_init - Initialize USART1 for 115200 8N1
 *
 * Configuration steps:
 * 1. Configure GPIO PA9 as alternate function push-pull (TX)
 * 2. Configure GPIO PA10 as floating input (RX)
 * 3. Set baud rate divisor
 * 4. Enable transmitter, receiver, and USART
 */
void uart_init(void)
{
    /* Configure PA9 (USART1_TX) as Alternate Function Push-Pull, 50 MHz
     * CRH controls pins 8-15. PA9 uses bits [7:4] in CRH.
     * MODE = 11 (50 MHz output), CNF = 10 (AF push-pull) */
    uint32_t reg = GPIOA->CRH;
    reg &= ~(0xFUL << 4);  /* Clear PA9 config bits */
    reg |= (GPIO_MODE_OUTPUT_50MHZ | (GPIO_CNF_AF_PP << 2)) << 4;
    GPIOA->CRH = reg;

    /* Configure PA10 (USART1_RX) as Floating Input
     * PA10 uses bits [11:8] in CRH.
     * MODE = 00 (input), CNF = 01 (floating input) */
    reg = GPIOA->CRH;
    reg &= ~(0xFUL << 8);  /* Clear PA10 config bits */
    reg |= (GPIO_MODE_INPUT | (GPIO_CNF_INPUT_FLOATING << 2)) << 8;
    GPIOA->CRH = reg;

    /* Disable USART before configuration */
    USART1->CR1 = 0;

    /* Set baud rate.
     * BRR = fPCLK / BaudRate = 72000000 / 115200 = 625.0
     * For 16x oversampling: mantissa = 625/16=39, fraction = 625%16=1
     * BRR = (mantissa << 4) | fraction = (39 << 4) | 1 = 0x271 */
    USART1->BRR = UART_PCLK / UART_BAUD_RATE;

    /* Enable USART: TE (transmitter), RE (receiver), UE (USART enable)
     * Word length: 8 bits (default), Stop bits: 1 (default), Parity: None (default) */
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

/**
 * uart_putc - Transmit a single character
 *
 * Polls the TXE (Transmit Data Register Empty) flag before writing.
 * This is a blocking operation - suitable for debug output but not
 * for high-throughput applications (use DMA for that).
 */
void uart_putc(char c)
{
    /* Wait until transmit data register is empty */
    while (!(USART1->SR & USART_SR_TXE))
        ;

    USART1->DR = (uint32_t)c;

    /* If newline, also send carriage return for terminal compatibility */
    if (c == '\n')
    {
        while (!(USART1->SR & USART_SR_TXE))
            ;
        USART1->DR = '\r';
    }
}

/**
 * uart_puts - Transmit a null-terminated string
 */
void uart_puts(const char *str)
{
    while (*str)
    {
        uart_putc(*str++);
    }
}

/**
 * uart_put_hex - Print a 32-bit value in hexadecimal
 */
void uart_put_hex(uint32_t val)
{
    static const char hex_chars[] = "0123456789ABCDEF";
    char buf[11];  /* "0x" + 8 hex digits + null */
    int i;

    buf[0] = '0';
    buf[1] = 'x';

    for (i = 0; i < 8; i++)
    {
        buf[2 + i] = hex_chars[(val >> (28 - i * 4)) & 0xF];
    }
    buf[10] = '\0';

    uart_puts(buf);
}

/**
 * uart_put_dec - Print a 32-bit unsigned value in decimal
 */
void uart_put_dec(uint32_t val)
{
    char buf[12];  /* Max 10 digits + null */
    int i = 0;

    if (val == 0)
    {
        uart_putc('0');
        return;
    }

    while (val > 0)
    {
        buf[i++] = '0' + (val % 10);
        val /= 10;
    }

    /* Print in reverse order */
    while (--i >= 0)
    {
        uart_putc(buf[i]);
    }
}

/**
 * uart_printf - Minimal printf implementation for embedded debug output
 *
 * Supports: %s, %c, %d, %u, %x, %p, %%
 * No floating point, no width/precision specifiers (keeps code small).
 */
void uart_printf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);

    while (*fmt)
    {
        if (*fmt == '%')
        {
            fmt++;
            switch (*fmt)
            {
                case 's':
                {
                    const char *s = va_arg(args, const char *);
                    uart_puts(s ? s : "(null)");
                    break;
                }
                case 'c':
                {
                    char c = (char)va_arg(args, int);
                    uart_putc(c);
                    break;
                }
                case 'd':
                {
                    int32_t val = va_arg(args, int32_t);
                    if (val < 0)
                    {
                        uart_putc('-');
                        val = -val;
                    }
                    uart_put_dec((uint32_t)val);
                    break;
                }
                case 'u':
                {
                    uint32_t val = va_arg(args, uint32_t);
                    uart_put_dec(val);
                    break;
                }
                case 'x':
                case 'p':
                {
                    uint32_t val = va_arg(args, uint32_t);
                    uart_put_hex(val);
                    break;
                }
                case '%':
                    uart_putc('%');
                    break;
                default:
                    uart_putc('%');
                    uart_putc(*fmt);
                    break;
            }
        }
        else
        {
            uart_putc(*fmt);
        }
        fmt++;
    }

    va_end(args);
}

/**
 * uart_log - Timestamped log output
 *
 * Prints: [TICK nnnnn] message
 * The tick count provides relative timing information for trace analysis.
 */
void uart_log(const char *tag, const char *msg)
{
    TickType_t tick = xTaskGetTickCount();
    uart_printf("[TICK %u] [%s] %s\n", (uint32_t)tick, tag, msg);
}

/**
 * uart_log_task_switch - Log a task context switch
 *
 * Format: [TICK nnnnn] Switching: OldTask -> NewTask
 */
void uart_log_task_switch(const char *from_task, const char *to_task)
{
    TickType_t tick = xTaskGetTickCount();
    uart_printf("[TICK %u] Switching: %s -> %s\n",
                (uint32_t)tick, from_task, to_task);
}

/**
 * _write - Newlib syscall redirect for printf/puts
 *
 * When using newlib's printf (if linked), this routes output to UART.
 * Also works for semihosting fallback.
 */
int _write(int file, char *ptr, int len)
{
    (void)file;
    int i;
    for (i = 0; i < len; i++)
    {
        uart_putc(ptr[i]);
    }
    return len;
}
