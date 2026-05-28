/**
 * drivers.h - Driver Interface Declarations
 *
 * Public API for all hardware drivers used in this project.
 */

#ifndef DRIVERS_H
#define DRIVERS_H

#include <stdint.h>

/* ============================================================================
 * UART Driver (uart.c)
 * ============================================================================ */
void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *str);
void uart_put_hex(uint32_t val);
void uart_put_dec(uint32_t val);
void uart_printf(const char *fmt, ...);
void uart_log(const char *tag, const char *msg);
void uart_log_task_switch(const char *from_task, const char *to_task);

/* ============================================================================
 * SysTick Driver (systick.c)
 * ============================================================================ */
void systick_init(void);
uint32_t systick_get_count(void);
uint32_t systick_get_reload(void);

/* ============================================================================
 * Interrupt/NVIC Driver (interrupt.c)
 * ============================================================================ */
void nvic_enable_irq(uint32_t irq_num);
void nvic_disable_irq(uint32_t irq_num);
void nvic_set_priority(uint32_t irq_num, uint8_t priority);
void nvic_set_pending(uint32_t irq_num);
void nvic_clear_pending(uint32_t irq_num);
void fault_enable_all(void);

/* Hard fault C handler (called from assembly trampoline) */
void hard_fault_handler_c(uint32_t *stack_frame, uint32_t lr_value);

/* System clock (defined in system_init.c) */
extern uint32_t SystemCoreClock;

#endif /* DRIVERS_H */
