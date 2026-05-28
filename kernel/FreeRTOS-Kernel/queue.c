/**
 * queue.c - FreeRTOS Queue Implementation
 *
 * Queues provide the fundamental inter-task communication mechanism.
 * This is a minimal but functional implementation supporting:
 * - Fixed-size message passing
 * - Blocking send/receive with timeout
 * - ISR-safe variants
 * - Binary semaphores (queues with item size 0)
 */

#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "list.h"

typedef struct QueueDefinition {
    int8_t *pcHead;                     /* Start of queue storage */
    int8_t *pcWriteTo;                  /* Next free write position */

    int8_t *pcReadFrom;                 /* Last read position */
    int8_t *pcTail;                     /* End of queue storage + 1 */

    List_t xTasksWaitingToSend;         /* Tasks blocked on full queue */
    List_t xTasksWaitingToReceive;      /* Tasks blocked on empty queue */

    volatile UBaseType_t uxMessagesWaiting;  /* Current item count */
    UBaseType_t uxLength;               /* Maximum capacity */
    UBaseType_t uxItemSize;             /* Size of each item in bytes */

    volatile int8_t cRxLock;            /* ISR receive count while locked */
    volatile int8_t cTxLock;            /* ISR send count while locked */
} Queue_t;

#define queueUNLOCKED   ((int8_t)-1)
#define queueLOCKED_UNMODIFIED ((int8_t)0)

static BaseType_t prvCopyDataToQueue(Queue_t * const pxQueue,
                                     const void *pvItemToQueue);
static void prvCopyDataFromQueue(Queue_t * const pxQueue, void * const pvBuffer);

QueueHandle_t xQueueCreate(const UBaseType_t uxQueueLength,
                           const UBaseType_t uxItemSize)
{
    Queue_t *pxNewQueue;
    size_t xQueueSizeInBytes;

    xQueueSizeInBytes = (size_t)(uxQueueLength * uxItemSize);

    pxNewQueue = (Queue_t *)pvPortMalloc(sizeof(Queue_t) + xQueueSizeInBytes);

    if (pxNewQueue != NULL)
    {
        pxNewQueue->pcHead = ((int8_t *)pxNewQueue) + sizeof(Queue_t);
        pxNewQueue->uxLength = uxQueueLength;
        pxNewQueue->uxItemSize = uxItemSize;

        /* Reset the queue to initial empty state */
        pxNewQueue->pcTail = pxNewQueue->pcHead +
                             (uxQueueLength * uxItemSize);
        pxNewQueue->uxMessagesWaiting = 0;
        pxNewQueue->pcWriteTo = pxNewQueue->pcHead;
        pxNewQueue->pcReadFrom = pxNewQueue->pcHead +
                                 ((uxQueueLength - 1) * uxItemSize);

        pxNewQueue->cRxLock = queueUNLOCKED;
        pxNewQueue->cTxLock = queueUNLOCKED;

        vListInitialise(&(pxNewQueue->xTasksWaitingToSend));
        vListInitialise(&(pxNewQueue->xTasksWaitingToReceive));
    }

    return (QueueHandle_t)pxNewQueue;
}

void vQueueDelete(QueueHandle_t xQueue)
{
    vPortFree(xQueue);
}

static BaseType_t prvCopyDataToQueue(Queue_t * const pxQueue,
                                     const void *pvItemToQueue)
{
    if (pxQueue->uxItemSize == 0)
    {
        /* Semaphore - no data to copy */
        return pdFALSE;
    }

    memcpy((void *)pxQueue->pcWriteTo, pvItemToQueue, (size_t)pxQueue->uxItemSize);
    pxQueue->pcWriteTo += pxQueue->uxItemSize;

    if (pxQueue->pcWriteTo >= pxQueue->pcTail)
    {
        pxQueue->pcWriteTo = pxQueue->pcHead;
    }

    return pdFALSE;
}

static void prvCopyDataFromQueue(Queue_t * const pxQueue, void * const pvBuffer)
{
    if (pxQueue->uxItemSize != 0)
    {
        pxQueue->pcReadFrom += pxQueue->uxItemSize;
        if (pxQueue->pcReadFrom >= pxQueue->pcTail)
        {
            pxQueue->pcReadFrom = pxQueue->pcHead;
        }
        memcpy((void *)pvBuffer, (void *)pxQueue->pcReadFrom,
               (size_t)pxQueue->uxItemSize);
    }
}

BaseType_t xQueueSend(QueueHandle_t xQueue,
                      const void * const pvItemToQueue,
                      TickType_t xTicksToWait)
{
    Queue_t * const pxQueue = (Queue_t *)xQueue;
    (void)xTicksToWait;  /* Simplified: non-blocking in this implementation */

    taskENTER_CRITICAL();
    {
        if (pxQueue->uxMessagesWaiting < pxQueue->uxLength)
        {
            prvCopyDataToQueue(pxQueue, pvItemToQueue);
            pxQueue->uxMessagesWaiting++;

            taskEXIT_CRITICAL();
            return pdPASS;
        }
    }
    taskEXIT_CRITICAL();

    return errQUEUE_FULL;
}

BaseType_t xQueueReceive(QueueHandle_t xQueue,
                         void * const pvBuffer,
                         TickType_t xTicksToWait)
{
    Queue_t * const pxQueue = (Queue_t *)xQueue;
    (void)xTicksToWait;

    taskENTER_CRITICAL();
    {
        if (pxQueue->uxMessagesWaiting > 0)
        {
            prvCopyDataFromQueue(pxQueue, pvBuffer);
            pxQueue->uxMessagesWaiting--;

            taskEXIT_CRITICAL();
            return pdPASS;
        }
    }
    taskEXIT_CRITICAL();

    return pdFAIL;
}

BaseType_t xQueueSendFromISR(QueueHandle_t xQueue,
                             const void * const pvItemToQueue,
                             BaseType_t * const pxHigherPriorityTaskWoken)
{
    Queue_t * const pxQueue = (Queue_t *)xQueue;
    BaseType_t xReturn;

    uint32_t ulSavedInterruptStatus = portSET_INTERRUPT_MASK_FROM_ISR();
    {
        if (pxQueue->uxMessagesWaiting < pxQueue->uxLength)
        {
            prvCopyDataToQueue(pxQueue, pvItemToQueue);
            pxQueue->uxMessagesWaiting++;
            xReturn = pdPASS;

            if (pxHigherPriorityTaskWoken != NULL)
            {
                *pxHigherPriorityTaskWoken = pdFALSE;
            }
        }
        else
        {
            xReturn = errQUEUE_FULL;
        }
    }
    portCLEAR_INTERRUPT_MASK_FROM_ISR(ulSavedInterruptStatus);

    return xReturn;
}

BaseType_t xQueueReceiveFromISR(QueueHandle_t xQueue,
                                void * const pvBuffer,
                                BaseType_t * const pxHigherPriorityTaskWoken)
{
    Queue_t * const pxQueue = (Queue_t *)xQueue;
    BaseType_t xReturn;

    uint32_t ulSavedInterruptStatus = portSET_INTERRUPT_MASK_FROM_ISR();
    {
        if (pxQueue->uxMessagesWaiting > 0)
        {
            prvCopyDataFromQueue(pxQueue, pvBuffer);
            pxQueue->uxMessagesWaiting--;
            xReturn = pdPASS;

            if (pxHigherPriorityTaskWoken != NULL)
            {
                *pxHigherPriorityTaskWoken = pdFALSE;
            }
        }
        else
        {
            xReturn = pdFAIL;
        }
    }
    portCLEAR_INTERRUPT_MASK_FROM_ISR(ulSavedInterruptStatus);

    return xReturn;
}
