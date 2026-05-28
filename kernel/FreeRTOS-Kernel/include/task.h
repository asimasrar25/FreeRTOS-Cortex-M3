/**
 * task.h - FreeRTOS Task Management API
 *
 * Defines the public API for creating, managing, and deleting tasks.
 * This is a minimal but functional implementation covering the core
 * task management features needed for a working RTOS.
 */

#ifndef INC_TASK_H
#define INC_TASK_H

#include "FreeRTOS.h"
#include "list.h"

/* ============================================================================
 * Task Handle and TCB
 * ============================================================================ */

/* Opaque handle to a task (pointer to TCB) */
typedef void *TaskHandle_t;

/* Task states */
typedef enum {
    eRunning = 0,
    eReady,
    eBlocked,
    eSuspended,
    eDeleted,
    eInvalid
} eTaskState;

/* Task notification values */
#define taskNOTIFICATION_RECEIVED   ((BaseType_t)1)
#define taskNO_NOTIFICATION         ((BaseType_t)0)

/* ============================================================================
 * Task Control Block (TCB) - Internal Kernel Structure
 *
 * The TCB holds all state for a single task. The first field MUST be
 * pxTopOfStack because the PendSV handler accesses it at offset 0
 * from the TCB pointer.
 * ============================================================================ */
typedef struct tskTaskControlBlock {
    volatile StackType_t *pxTopOfStack;  /* MUST be first - used by asm port */

    ListItem_t xStateListItem;           /* List item for ready/blocked lists */
    ListItem_t xEventListItem;           /* List item for event lists */

    UBaseType_t uxPriority;              /* Task priority (0=lowest) */
    StackType_t *pxStack;                /* Start (low address) of stack */
    char pcTaskName[configMAX_TASK_NAME_LEN]; /* Debug name */

    UBaseType_t uxBasePriority;          /* Base priority (before inheritance) */
    UBaseType_t uxMutexesHeld;           /* Count of mutexes held */

    uint32_t ulRunTimeCounter;           /* Accumulated runtime ticks */
} TCB_t;

/* ============================================================================
 * Task Creation and Deletion
 * ============================================================================ */

/**
 * xTaskCreate - Create a new task and add it to the ready list
 *
 * @param pxTaskCode:       Task function entry point
 * @param pcName:           Debug name string
 * @param usStackDepth:     Stack size in words (not bytes)
 * @param pvParameters:     Parameter passed to task function
 * @param uxPriority:       Task priority (0 to configMAX_PRIORITIES-1)
 * @param pxCreatedTask:    Optional handle output (can be NULL)
 *
 * @return pdPASS if created successfully, pdFAIL on memory allocation failure
 */
BaseType_t xTaskCreate(TaskFunction_t pxTaskCode,
                       const char * const pcName,
                       const uint16_t usStackDepth,
                       void * const pvParameters,
                       UBaseType_t uxPriority,
                       TaskHandle_t * const pxCreatedTask);

/**
 * vTaskDelete - Remove a task from the scheduler and free its resources
 *
 * @param xTaskToDelete: Handle of task to delete, or NULL for calling task
 */
void vTaskDelete(TaskHandle_t xTaskToDelete);

/* ============================================================================
 * Task Control
 * ============================================================================ */

/**
 * vTaskDelay - Block the calling task for a specified number of ticks
 *
 * @param xTicksToDelay: Number of tick periods to delay
 */
void vTaskDelay(const TickType_t xTicksToDelay);

/**
 * vTaskDelayUntil - Block until a specified absolute tick count
 * Provides accurate periodic timing regardless of execution time.
 *
 * @param pxPreviousWakeTime: Pointer to variable holding last wake time
 * @param xTimeIncrement:     Cycle time in ticks
 */
void vTaskDelayUntil(TickType_t * const pxPreviousWakeTime,
                     const TickType_t xTimeIncrement);

/**
 * vTaskSuspend / vTaskResume - Suspend/resume a task indefinitely
 */
void vTaskSuspend(TaskHandle_t xTaskToSuspend);
void vTaskResume(TaskHandle_t xTaskToResume);

/* ============================================================================
 * Task Utilities
 * ============================================================================ */

/**
 * vTaskPrioritySet - Change a task's priority at runtime
 */
void vTaskPrioritySet(TaskHandle_t xTask, UBaseType_t uxNewPriority);

/**
 * uxTaskPriorityGet - Query a task's current priority
 */
UBaseType_t uxTaskPriorityGet(TaskHandle_t xTask);

/**
 * xTaskGetCurrentTaskHandle - Get handle of the calling task
 */
TaskHandle_t xTaskGetCurrentTaskHandle(void);

/**
 * uxTaskGetStackHighWaterMark - Get minimum free stack ever (in words)
 * Useful for detecting near-overflow conditions.
 */
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t xTask);

/**
 * xTaskGetTickCount - Get the current tick count
 */
TickType_t xTaskGetTickCount(void);

/**
 * pcTaskGetName - Get task name string from handle
 */
char *pcTaskGetName(TaskHandle_t xTaskToQuery);

/**
 * xTaskGetSchedulerState - Check if scheduler is running/suspended/not started
 */
BaseType_t xTaskGetSchedulerState(void);

/* ============================================================================
 * Scheduler Control
 * ============================================================================ */

/**
 * vTaskStartScheduler - Start the FreeRTOS scheduler
 * Creates the idle task, then calls xPortStartScheduler().
 * Does not return.
 */
void vTaskStartScheduler(void);

/**
 * vTaskEndScheduler - Stop the scheduler (rarely used in embedded)
 */
void vTaskEndScheduler(void);

/**
 * taskYIELD - Request a context switch (macro wrapping portYIELD)
 */
#define taskYIELD()     portYIELD()

/**
 * taskENTER_CRITICAL / taskEXIT_CRITICAL - Critical section from tasks
 */
#define taskENTER_CRITICAL()    portENTER_CRITICAL()
#define taskEXIT_CRITICAL()     portEXIT_CRITICAL()

/**
 * taskDISABLE_INTERRUPTS / taskENABLE_INTERRUPTS
 */
#define taskDISABLE_INTERRUPTS()    portDISABLE_INTERRUPTS()
#define taskENABLE_INTERRUPTS()     portENABLE_INTERRUPTS()

/* ============================================================================
 * Idle Task Hook (defined by application)
 * ============================================================================ */
#if (configUSE_IDLE_HOOK == 1)
extern void vApplicationIdleHook(void);
#endif

#if (configUSE_TICK_HOOK == 1)
extern void vApplicationTickHook(void);
#endif

#if (configCHECK_FOR_STACK_OVERFLOW > 0)
extern void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName);
#endif

#if (configUSE_MALLOC_FAILED_HOOK == 1)
extern void vApplicationMallocFailedHook(void);
#endif

/* Global TCB pointer - accessed by the port assembly code */
extern TCB_t * volatile pxCurrentTCB;

#endif /* INC_TASK_H */
