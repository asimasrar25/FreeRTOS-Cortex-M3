/**
 * queue.h - FreeRTOS Queue API
 *
 * Queues are the primary inter-task communication mechanism in FreeRTOS.
 * They provide thread-safe FIFO data transfer between tasks and ISRs.
 * Semaphores and mutexes are built on top of queues internally.
 */

#ifndef INC_QUEUE_H
#define INC_QUEUE_H

#include "FreeRTOS.h"

/* Opaque queue handle */
typedef void *QueueHandle_t;

/* Semaphore/mutex handles are queues with zero-length items */
typedef QueueHandle_t SemaphoreHandle_t;

/* ============================================================================
 * Queue Creation
 * ============================================================================ */

/**
 * xQueueCreate - Create a new queue
 *
 * @param uxQueueLength: Maximum number of items the queue can hold
 * @param uxItemSize:    Size of each item in bytes
 * @return Queue handle, or NULL on failure
 */
QueueHandle_t xQueueCreate(const UBaseType_t uxQueueLength,
                           const UBaseType_t uxItemSize);

/**
 * vQueueDelete - Delete a queue and free its memory
 */
void vQueueDelete(QueueHandle_t xQueue);

/* ============================================================================
 * Queue Send/Receive
 * ============================================================================ */

/**
 * xQueueSend - Add an item to the back of a queue (task context)
 *
 * @param xQueue:       Queue handle
 * @param pvItemToQueue: Pointer to data to copy into the queue
 * @param xTicksToWait:  Max ticks to block if queue is full (0 = don't block)
 * @return pdPASS if sent, errQUEUE_FULL if timeout expired
 */
BaseType_t xQueueSend(QueueHandle_t xQueue,
                      const void * const pvItemToQueue,
                      TickType_t xTicksToWait);

#define xQueueSendToBack(xQueue, pvItem, xTicks) \
    xQueueSend((xQueue), (pvItem), (xTicks))

/**
 * xQueueReceive - Remove an item from the front of a queue (task context)
 *
 * @param xQueue:       Queue handle
 * @param pvBuffer:     Buffer to receive the copied data
 * @param xTicksToWait: Max ticks to block if queue is empty
 * @return pdPASS if received, pdFAIL if timeout expired
 */
BaseType_t xQueueReceive(QueueHandle_t xQueue,
                         void * const pvBuffer,
                         TickType_t xTicksToWait);

/**
 * ISR-safe versions (no blocking, return higher-priority-task-woken flag)
 */
BaseType_t xQueueSendFromISR(QueueHandle_t xQueue,
                             const void * const pvItemToQueue,
                             BaseType_t * const pxHigherPriorityTaskWoken);

BaseType_t xQueueReceiveFromISR(QueueHandle_t xQueue,
                                void * const pvBuffer,
                                BaseType_t * const pxHigherPriorityTaskWoken);

/* ============================================================================
 * Semaphore API (built on queues)
 * ============================================================================ */

#define xSemaphoreCreateBinary() \
    xQueueCreate((UBaseType_t)1, (UBaseType_t)0)

#define xSemaphoreCreateCounting(uxMaxCount, uxInitialCount) \
    xQueueCreate((uxMaxCount), (UBaseType_t)0)

#define xSemaphoreCreateMutex() \
    xQueueCreate((UBaseType_t)1, (UBaseType_t)0)

#define xSemaphoreTake(xSemaphore, xBlockTime) \
    xQueueReceive((xSemaphore), NULL, (xBlockTime))

#define xSemaphoreGive(xSemaphore) \
    xQueueSend((xSemaphore), NULL, (TickType_t)0)

#define xSemaphoreGiveFromISR(xSemaphore, pxWoken) \
    xQueueSendFromISR((xSemaphore), NULL, (pxWoken))

/* Error codes */
#define errQUEUE_FULL   ((BaseType_t)0)
#define errQUEUE_EMPTY  ((BaseType_t)0)

#endif /* INC_QUEUE_H */
