/**
 * stm32f103.h - STM32F103 Register Definitions
 *
 * Minimal CMSIS-style register definitions for the STM32F103 (Cortex-M3).
 * This provides direct hardware register access without depending on
 * vendor HAL libraries, demonstrating bare-metal register-level programming.
 *
 * Memory-mapped I/O on ARM:
 * Peripherals are accessed by reading/writing to specific memory addresses.
 * We define structs that overlay the register layout, then cast the base
 * address to a pointer to that struct. The 'volatile' qualifier tells the
 * compiler that these memory locations can change without software action
 * (due to hardware), preventing dangerous optimizations.
 */

#ifndef STM32F103_H
#define STM32F103_H

#include <stdint.h>

/* ============================================================================
 * Cortex-M3 Core Peripheral Base Addresses
 * These are defined by ARM, not ST - same on all Cortex-M3 devices.
 * The Private Peripheral Bus (PPB) occupies 0xE0000000 - 0xE00FFFFF.
 * ============================================================================ */
#define SCS_BASE            (0xE000E000UL)
#define SYSTICK_BASE        (SCS_BASE + 0x0010UL)
#define NVIC_BASE           (SCS_BASE + 0x0100UL)
#define SCB_BASE            (SCS_BASE + 0x0D00UL)

/* ============================================================================
 * STM32F103 Peripheral Base Addresses
 * Defined by ST in the reference manual (RM0008).
 * ============================================================================ */
#define PERIPH_BASE         (0x40000000UL)
#define APB1_BASE           (PERIPH_BASE)
#define APB2_BASE           (PERIPH_BASE + 0x00010000UL)
#define AHB_BASE            (PERIPH_BASE + 0x00020000UL)

#define RCC_BASE            (AHB_BASE + 0x1000UL)
#define FLASH_R_BASE        (AHB_BASE + 0x2000UL)

#define GPIOA_BASE          (APB2_BASE + 0x0800UL)
#define GPIOB_BASE          (APB2_BASE + 0x0C00UL)
#define GPIOC_BASE          (APB2_BASE + 0x1000UL)
#define USART1_BASE         (APB2_BASE + 0x3800UL)
#define USART2_BASE         (APB1_BASE + 0x4400UL)
#define AFIO_BASE           (APB2_BASE + 0x0000UL)

/* ============================================================================
 * System Control Block (SCB) - Cortex-M3 Core
 *
 * Controls system-level configuration including:
 * - Exception priorities
 * - System handler control
 * - Fault status
 * - Vector table offset
 * ============================================================================ */
typedef struct {
    volatile uint32_t CPUID;    /* 0x00: CPU ID Base Register */
    volatile uint32_t ICSR;     /* 0x04: Interrupt Control and State */
    volatile uint32_t VTOR;     /* 0x08: Vector Table Offset Register */
    volatile uint32_t AIRCR;    /* 0x0C: Application Interrupt/Reset Control */
    volatile uint32_t SCR;      /* 0x10: System Control Register */
    volatile uint32_t CCR;      /* 0x14: Configuration and Control */
    volatile uint8_t  SHP[12];  /* 0x18: System Handler Priority (4-7, 8-11) */
    volatile uint32_t SHCSR;    /* 0x24: System Handler Control and State */
    volatile uint32_t CFSR;     /* 0x28: Configurable Fault Status */
    volatile uint32_t HFSR;     /* 0x2C: Hard Fault Status */
    volatile uint32_t DFSR;     /* 0x30: Debug Fault Status */
    volatile uint32_t MMFAR;    /* 0x34: MemManage Fault Address */
    volatile uint32_t BFAR;     /* 0x38: Bus Fault Address */
    volatile uint32_t AFSR;     /* 0x3C: Auxiliary Fault Status */
} SCB_TypeDef;

/* ICSR bit definitions */
#define SCB_ICSR_PENDSVSET      (1UL << 28)  /* Set PendSV pending */
#define SCB_ICSR_PENDSVCLR      (1UL << 27)  /* Clear PendSV pending */
#define SCB_ICSR_PENDSTSET      (1UL << 26)  /* Set SysTick pending */
#define SCB_ICSR_PENDSTCLR      (1UL << 25)  /* Clear SysTick pending */

/* AIRCR bit definitions */
#define SCB_AIRCR_VECTKEY       (0x05FA0000UL)  /* Write key */
#define SCB_AIRCR_PRIGROUP_Pos  (8)
#define SCB_AIRCR_SYSRESETREQ   (1UL << 2)

/* SHCSR bit definitions */
#define SCB_SHCSR_MEMFAULTENA   (1UL << 16)
#define SCB_SHCSR_BUSFAULTENA   (1UL << 17)
#define SCB_SHCSR_USGFAULTENA   (1UL << 18)

/* CFSR (Configurable Fault Status Register) sub-register masks */
#define SCB_CFSR_MMFSR_Pos      (0)   /* MemManage Fault Status */
#define SCB_CFSR_BFSR_Pos       (8)   /* Bus Fault Status */
#define SCB_CFSR_UFSR_Pos       (16)  /* Usage Fault Status */

/* ============================================================================
 * SysTick Timer - Cortex-M3 Core
 *
 * 24-bit down-counter providing periodic interrupts for OS tick.
 * Counts down from LOAD to 0, then reloads and optionally fires interrupt.
 * ============================================================================ */
typedef struct {
    volatile uint32_t CTRL;   /* 0x00: Control and Status */
    volatile uint32_t LOAD;   /* 0x04: Reload Value (24-bit) */
    volatile uint32_t VAL;    /* 0x08: Current Value (24-bit) */
    volatile uint32_t CALIB;  /* 0x0C: Calibration Value */
} SysTick_TypeDef;

/* SysTick CTRL bit definitions */
#define SYSTICK_CTRL_ENABLE     (1UL << 0)   /* Counter enable */
#define SYSTICK_CTRL_TICKINT    (1UL << 1)   /* Interrupt enable */
#define SYSTICK_CTRL_CLKSOURCE  (1UL << 2)   /* 1=processor clock, 0=external */
#define SYSTICK_CTRL_COUNTFLAG  (1UL << 16)  /* Set when counter reaches 0 */

/* ============================================================================
 * NVIC - Nested Vectored Interrupt Controller
 *
 * Manages all external (peripheral) interrupts:
 * - Enable/disable individual interrupts
 * - Set/clear pending status
 * - Configure priority levels
 * - Determine active interrupt
 * ============================================================================ */
typedef struct {
    volatile uint32_t ISER[8];   /* 0x000: Interrupt Set Enable */
    uint32_t RESERVED0[24];
    volatile uint32_t ICER[8];   /* 0x080: Interrupt Clear Enable */
    uint32_t RESERVED1[24];
    volatile uint32_t ISPR[8];   /* 0x100: Interrupt Set Pending */
    uint32_t RESERVED2[24];
    volatile uint32_t ICPR[8];   /* 0x180: Interrupt Clear Pending */
    uint32_t RESERVED3[24];
    volatile uint32_t IABR[8];   /* 0x200: Interrupt Active Bit */
    uint32_t RESERVED4[56];
    volatile uint8_t  IP[240];   /* 0x300: Interrupt Priority (8-bit) */
    uint32_t RESERVED5[644];
    volatile uint32_t STIR;      /* 0xE00: Software Trigger Interrupt */
} NVIC_TypeDef;

/* ============================================================================
 * RCC - Reset and Clock Control (STM32-specific)
 *
 * Controls all clocks in the system:
 * - HSI/HSE oscillator enable and ready flags
 * - PLL configuration and enable
 * - System clock switch
 * - Bus prescalers (AHB, APB1, APB2)
 * - Peripheral clock enable bits
 * ============================================================================ */
typedef struct {
    volatile uint32_t CR;        /* 0x00: Clock Control */
    volatile uint32_t CFGR;      /* 0x04: Clock Configuration */
    volatile uint32_t CIR;       /* 0x08: Clock Interrupt */
    volatile uint32_t APB2RSTR;  /* 0x0C: APB2 Peripheral Reset */
    volatile uint32_t APB1RSTR;  /* 0x10: APB1 Peripheral Reset */
    volatile uint32_t AHBENR;    /* 0x14: AHB Peripheral Clock Enable */
    volatile uint32_t APB2ENR;   /* 0x18: APB2 Peripheral Clock Enable */
    volatile uint32_t APB1ENR;   /* 0x1C: APB1 Peripheral Clock Enable */
    volatile uint32_t BDCR;      /* 0x20: Backup Domain Control */
    volatile uint32_t CSR;       /* 0x24: Control/Status */
} RCC_TypeDef;

/* RCC_CR bit definitions */
#define RCC_CR_HSION            (1UL << 0)
#define RCC_CR_HSIRDY           (1UL << 1)
#define RCC_CR_HSEON            (1UL << 16)
#define RCC_CR_HSERDY           (1UL << 17)
#define RCC_CR_PLLON            (1UL << 24)
#define RCC_CR_PLLRDY           (1UL << 25)

/* RCC_CFGR bit definitions */
#define RCC_CFGR_SW             (0x3UL << 0)
#define RCC_CFGR_SW_HSI         (0x0UL << 0)
#define RCC_CFGR_SW_HSE         (0x1UL << 0)
#define RCC_CFGR_SW_PLL         (0x2UL << 0)
#define RCC_CFGR_SWS            (0x3UL << 2)
#define RCC_CFGR_SWS_HSI        (0x0UL << 2)
#define RCC_CFGR_SWS_HSE        (0x1UL << 2)
#define RCC_CFGR_SWS_PLL        (0x2UL << 2)
#define RCC_CFGR_HPRE_DIV1      (0x0UL << 4)
#define RCC_CFGR_PPRE1_DIV2     (0x4UL << 8)
#define RCC_CFGR_PPRE2_DIV1     (0x0UL << 11)
#define RCC_CFGR_PLLSRC_HSI_DIV2  (0x0UL << 16)
#define RCC_CFGR_PLLMULL16      (0xEUL << 18)

/* RCC_APB2ENR bit definitions */
#define RCC_APB2ENR_AFIOEN      (1UL << 0)
#define RCC_APB2ENR_IOPAEN      (1UL << 2)
#define RCC_APB2ENR_IOPBEN      (1UL << 3)
#define RCC_APB2ENR_IOPCEN      (1UL << 4)
#define RCC_APB2ENR_USART1EN    (1UL << 14)

/* ============================================================================
 * Flash Access Control
 * ============================================================================ */
typedef struct {
    volatile uint32_t ACR;       /* 0x00: Access Control Register */
    volatile uint32_t KEYR;      /* 0x04: Key Register */
    volatile uint32_t OPTKEYR;   /* 0x08: Option Key Register */
    volatile uint32_t SR;        /* 0x0C: Status Register */
    volatile uint32_t CR;        /* 0x10: Control Register */
    volatile uint32_t AR;        /* 0x14: Address Register */
    volatile uint32_t RESERVED;
    volatile uint32_t OBR;       /* 0x1C: Option Byte Register */
    volatile uint32_t WRPR;      /* 0x20: Write Protection Register */
} FLASH_TypeDef;

#define FLASH_ACR_LATENCY_0     (0x0UL)
#define FLASH_ACR_LATENCY_1     (0x1UL)
#define FLASH_ACR_LATENCY_2     (0x2UL)
#define FLASH_ACR_PRFTBE        (1UL << 4)

/* ============================================================================
 * GPIO - General Purpose I/O
 *
 * STM32F103 GPIO configuration uses CRL (pins 0-7) and CRH (pins 8-15).
 * Each pin has 4 configuration bits:
 *   MODE[1:0]: 00=input, 01=10MHz, 10=2MHz, 11=50MHz output
 *   CNF[1:0]:  depends on MODE (input: analog/floating/pull, output: PP/OD/AF)
 * ============================================================================ */
typedef struct {
    volatile uint32_t CRL;   /* 0x00: Configuration Low (pins 0-7) */
    volatile uint32_t CRH;   /* 0x04: Configuration High (pins 8-15) */
    volatile uint32_t IDR;   /* 0x08: Input Data */
    volatile uint32_t ODR;   /* 0x0C: Output Data */
    volatile uint32_t BSRR;  /* 0x10: Bit Set/Reset */
    volatile uint32_t BRR;   /* 0x14: Bit Reset */
    volatile uint32_t LCKR;  /* 0x18: Configuration Lock */
} GPIO_TypeDef;

/* GPIO mode/config values (4 bits per pin in CRL/CRH) */
#define GPIO_MODE_INPUT         (0x0UL)  /* Input mode */
#define GPIO_MODE_OUTPUT_10MHZ  (0x1UL)  /* Output, max speed 10 MHz */
#define GPIO_MODE_OUTPUT_2MHZ   (0x2UL)  /* Output, max speed 2 MHz */
#define GPIO_MODE_OUTPUT_50MHZ  (0x3UL)  /* Output, max speed 50 MHz */
#define GPIO_CNF_OUTPUT_PP      (0x0UL)  /* General purpose push-pull */
#define GPIO_CNF_OUTPUT_OD      (0x1UL)  /* General purpose open-drain */
#define GPIO_CNF_AF_PP          (0x2UL)  /* Alternate function push-pull */
#define GPIO_CNF_AF_OD          (0x3UL)  /* Alternate function open-drain */
#define GPIO_CNF_INPUT_ANALOG   (0x0UL)  /* Analog input */
#define GPIO_CNF_INPUT_FLOATING (0x1UL)  /* Floating input */
#define GPIO_CNF_INPUT_PUPD     (0x2UL)  /* Input with pull-up/pull-down */

/* ============================================================================
 * USART - Universal Synchronous/Asynchronous Receiver/Transmitter
 *
 * Provides serial communication. USART1 is on APB2 (72 MHz),
 * USART2/3 are on APB1 (36 MHz). Baud rate = fPCLK / (16 * USARTDIV).
 * ============================================================================ */
typedef struct {
    volatile uint32_t SR;    /* 0x00: Status Register */
    volatile uint32_t DR;    /* 0x04: Data Register */
    volatile uint32_t BRR;   /* 0x08: Baud Rate Register */
    volatile uint32_t CR1;   /* 0x0C: Control Register 1 */
    volatile uint32_t CR2;   /* 0x10: Control Register 2 */
    volatile uint32_t CR3;   /* 0x14: Control Register 3 */
    volatile uint32_t GTPR;  /* 0x18: Guard Time and Prescaler */
} USART_TypeDef;

/* USART_SR bit definitions */
#define USART_SR_PE             (1UL << 0)   /* Parity Error */
#define USART_SR_FE             (1UL << 1)   /* Framing Error */
#define USART_SR_NE             (1UL << 2)   /* Noise Error */
#define USART_SR_ORE            (1UL << 3)   /* Overrun Error */
#define USART_SR_IDLE           (1UL << 4)   /* IDLE line detected */
#define USART_SR_RXNE           (1UL << 5)   /* Read Data Not Empty */
#define USART_SR_TC             (1UL << 6)   /* Transmission Complete */
#define USART_SR_TXE            (1UL << 7)   /* Transmit Data Empty */

/* USART_CR1 bit definitions */
#define USART_CR1_RE            (1UL << 2)   /* Receiver Enable */
#define USART_CR1_TE            (1UL << 3)   /* Transmitter Enable */
#define USART_CR1_RXNEIE        (1UL << 5)   /* RXNE Interrupt Enable */
#define USART_CR1_TCIE          (1UL << 6)   /* TC Interrupt Enable */
#define USART_CR1_TXEIE         (1UL << 7)   /* TXE Interrupt Enable */
#define USART_CR1_UE            (1UL << 13)  /* USART Enable */

/* ============================================================================
 * Peripheral Instance Pointers
 *
 * These macros cast the base addresses to typed pointers, enabling
 * register access like: RCC->CR |= RCC_CR_HSION;
 * The cast is to a pointer to a volatile struct, ensuring proper access.
 * ============================================================================ */
#define SCB         ((SCB_TypeDef *)SCB_BASE)
#define SYSTICK     ((SysTick_TypeDef *)SYSTICK_BASE)
#define NVIC        ((NVIC_TypeDef *)NVIC_BASE)
#define RCC         ((RCC_TypeDef *)RCC_BASE)
#define FLASH       ((FLASH_TypeDef *)FLASH_R_BASE)
#define GPIOA       ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOB       ((GPIO_TypeDef *)GPIOB_BASE)
#define GPIOC       ((GPIO_TypeDef *)GPIOC_BASE)
#define USART1      ((USART_TypeDef *)USART1_BASE)
#define USART2      ((USART_TypeDef *)USART2_BASE)

/* ============================================================================
 * Cortex-M3 Intrinsic Functions
 *
 * These inline assembly functions provide access to special CPU instructions
 * that cannot be generated by the C compiler.
 * ============================================================================ */

/* Disable all interrupts (set PRIMASK) */
static inline void __disable_irq(void)
{
    __asm volatile ("cpsid i" ::: "memory");
}

/* Enable all interrupts (clear PRIMASK) */
static inline void __enable_irq(void)
{
    __asm volatile ("cpsie i" ::: "memory");
}

/* Data Synchronization Barrier - ensures all memory accesses complete */
static inline void __DSB(void)
{
    __asm volatile ("dsb 0xF" ::: "memory");
}

/* Instruction Synchronization Barrier - flushes pipeline */
static inline void __ISB(void)
{
    __asm volatile ("isb 0xF" ::: "memory");
}

/* No Operation - useful for timing delays and avoiding compiler optimization */
static inline void __NOP(void)
{
    __asm volatile ("nop");
}

/* Wait For Interrupt - puts CPU in low-power state until next interrupt */
static inline void __WFI(void)
{
    __asm volatile ("wfi");
}

/* Set BASEPRI - mask interrupts below a certain priority level */
static inline void __set_BASEPRI(uint32_t value)
{
    __asm volatile ("msr basepri, %0" :: "r" (value) : "memory");
}

/* Get BASEPRI */
static inline uint32_t __get_BASEPRI(void)
{
    uint32_t result;
    __asm volatile ("mrs %0, basepri" : "=r" (result));
    return result;
}

/* Get Main Stack Pointer */
static inline uint32_t __get_MSP(void)
{
    uint32_t result;
    __asm volatile ("mrs %0, msp" : "=r" (result));
    return result;
}

/* Set Process Stack Pointer */
static inline void __set_PSP(uint32_t value)
{
    __asm volatile ("msr psp, %0" :: "r" (value) : "memory");
}

/* Get Process Stack Pointer */
static inline uint32_t __get_PSP(void)
{
    uint32_t result;
    __asm volatile ("mrs %0, psp" : "=r" (result));
    return result;
}

/* Set CONTROL register (selects MSP/PSP, privilege level) */
static inline void __set_CONTROL(uint32_t value)
{
    __asm volatile ("msr control, %0" :: "r" (value) : "memory");
    __asm volatile ("isb");
}

#endif /* STM32F103_H */
