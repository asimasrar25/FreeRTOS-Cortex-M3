/**
 * FreeRTOS.h - FreeRTOS Kernel Master Header
 *
 * This header must be included before any other FreeRTOS header.
 * It includes the configuration (FreeRTOSConfig.h) and the port-specific
 * definitions (portmacro.h), establishing the foundation types and macros
 * that all other kernel modules depend on.
 */

#ifndef INC_FREERTOS_H
#define INC_FREERTOS_H

#include <stddef.h>
#include <stdint.h>

/* Application-specific configuration must be included first */
#include "FreeRTOSConfig.h"

/* Port-specific type definitions and macros */
#include "portmacro.h"

/* ============================================================================
 * FreeRTOS Type Definitions
 * ============================================================================ */

/* Task function signature: void task_func(void *param) */
typedef void (*TaskFunction_t)(void *);

/* Boolean-like base types for return values */
#define pdTRUE      ((BaseType_t)1)
#define pdFALSE     ((BaseType_t)0)
#define pdPASS      (pdTRUE)
#define pdFAIL      (pdFALSE)

/* Null pointer definition */
#ifndef NULL
    #define NULL ((void *)0)
#endif

/* ============================================================================
 * Scheduler State Values
 * ============================================================================ */
#define taskSCHEDULER_SUSPENDED     ((BaseType_t)0)
#define taskSCHEDULER_NOT_STARTED   ((BaseType_t)1)
#define taskSCHEDULER_RUNNING       ((BaseType_t)2)

/* ============================================================================
 * Memory Allocation Prototypes
 * ============================================================================ */
void *pvPortMalloc(size_t xSize);
void vPortFree(void *pv);
void vPortInitialiseBlocks(void);
size_t xPortGetFreeHeapSize(void);
size_t xPortGetMinimumEverFreeHeapSize(void);

/* ============================================================================
 * Port Function Prototypes
 * ============================================================================ */
StackType_t *pxPortInitialiseStack(StackType_t *pxTopOfStack,
                                    TaskFunction_t pxCode,
                                    void *pvParameters);
BaseType_t xPortStartScheduler(void);
void vPortEndScheduler(void);
void vPortYield(void);

/* ============================================================================
 * Kernel Internal Functions (used by port layer)
 * ============================================================================ */
extern void vTaskSwitchContext(void);
extern BaseType_t xTaskIncrementTick(void);


/* ============================================================================
 * Assert Macro
 * ============================================================================ */
#ifndef configASSERT
    #define configASSERT(x)
#endif

/* Trace macros - default to empty if not defined by trace tool */
#ifndef traceTASK_SWITCHED_IN
    #define traceTASK_SWITCHED_IN()
#endif
#ifndef traceTASK_SWITCHED_OUT
    #define traceTASK_SWITCHED_OUT()
#endif
#ifndef traceINCREASE_TICK_COUNT
    #define traceINCREASE_TICK_COUNT(x)
#endif

/* mtCOVERAGE_TEST_MARKER - used for code coverage in test builds */
#ifndef mtCOVERAGE_TEST_MARKER
    #define mtCOVERAGE_TEST_MARKER()
#endif

#endif /* INC_FREERTOS_H */
