/**
 * tasks.c - FreeRTOS Task Scheduler Implementation
 *
 * This is the heart of the FreeRTOS kernel. It implements:
 * - Task creation and deletion
 * - The ready list management
 * - Delay and blocking
 * - Context switch selection (vTaskSwitchContext)
 * - Tick processing (xTaskIncrementTick)
 * - Idle task
 *
 * Scheduling Algorithm:
 * FreeRTOS uses a priority-based preemptive scheduler with optional
 * round-robin time slicing within equal priorities.
 *
 * 1. At each scheduling point, the highest-priority non-empty ready list
 *    is selected.
 * 2. Within that list, the next task is chosen (round-robin if time slicing).
 * 3. If a higher-priority task becomes ready (unblocked), it preempts
 *    the current task immediately.
 *
 * Data Structures:
 * - pxReadyTasksLists[]: Array of lists, one per priority level
 * - xDelayedTaskList1/2: Two delay lists (swapped on tick overflow)
 * - xPendingReadyList: Tasks made ready from ISR while scheduler suspended
 */

#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "list.h"

/* ============================================================================
 * Scheduler State
 * ============================================================================ */

/* Ready lists: one list per priority level. Index 0 = lowest priority. */
static List_t pxReadyTasksLists[configMAX_PRIORITIES];

/* Delayed (blocked) task lists. We maintain two and swap them on tick overflow
 * to handle the 32-bit tick counter wrapping without complex comparisons. */
static List_t xDelayedTaskList1;
static List_t xDelayedTaskList2;
static List_t * volatile pxDelayedTaskList;
static List_t * volatile pxOverflowDelayedTaskList;

/* Tasks deleted but not yet cleaned up (freed in idle task) */
static List_t xTasksWaitingTermination;
static volatile UBaseType_t uxDeletedTasksWaitingCleanUp = 0;

/* Suspended tasks list */
static List_t xSuspendedTaskList;

/* Global current TCB pointer - used by port assembly for context switch */
TCB_t * volatile pxCurrentTCB = NULL;

/* Task counters */
static volatile UBaseType_t uxCurrentNumberOfTasks = 0;
static volatile TickType_t xTickCount = 0;
static volatile UBaseType_t uxTopReadyPriority = 0;
static volatile BaseType_t xSchedulerRunning = pdFALSE;
static volatile BaseType_t xNumOfOverflows = 0;
static volatile TickType_t xNextTaskUnblockTime = portMAX_DELAY;

/* Yield pending flag - set when a yield is needed but couldn't execute */
static volatile BaseType_t xYieldPending = pdFALSE;

/* Scheduler suspension count - non-zero means scheduler is suspended */
static volatile UBaseType_t uxSchedulerSuspended = 0;

/* Idle task handle and stack */
static TaskHandle_t xIdleTaskHandle = NULL;

/* Stack overflow check pattern */
#define tskSTACK_FILL_BYTE  (0xA5U)

/* ============================================================================
 * Internal Helper Macros
 * ============================================================================ */

/* Add a task to its priority's ready list */
#define prvAddTaskToReadyList(pxTCB) do { \
    if ((pxTCB)->uxPriority > uxTopReadyPriority) { \
        uxTopReadyPriority = (pxTCB)->uxPriority; \
    } \
    vListInsertEnd(&(pxReadyTasksLists[(pxTCB)->uxPriority]), \
                   &((pxTCB)->xStateListItem)); \
} while (0)

/* Reset the top ready priority by scanning from current top downward */
#define taskRESET_READY_PRIORITY(uxPriority) do { \
    if (listCURRENT_LIST_LENGTH(&(pxReadyTasksLists[(uxPriority)])) == 0) { \
        while (uxTopReadyPriority > 0 && \
               listLIST_IS_EMPTY(&(pxReadyTasksLists[uxTopReadyPriority]))) { \
            uxTopReadyPriority--; \
        } \
    } \
} while (0)

/* Select the highest priority task to run */
#define taskSELECT_HIGHEST_PRIORITY_TASK() do { \
    UBaseType_t uxTopPriority = uxTopReadyPriority; \
    while (listLIST_IS_EMPTY(&(pxReadyTasksLists[uxTopPriority]))) { \
        --uxTopPriority; \
    } \
    listGET_OWNER_OF_NEXT_ENTRY(pxCurrentTCB, &(pxReadyTasksLists[uxTopPriority])); \
    uxTopReadyPriority = uxTopPriority; \
} while (0)

/* ============================================================================
 * Scheduler Initialization
 * ============================================================================ */

static void prvInitialiseTaskLists(void)
{
    UBaseType_t uxPriority;

    for (uxPriority = 0; uxPriority < (UBaseType_t)configMAX_PRIORITIES; uxPriority++)
    {
        vListInitialise(&(pxReadyTasksLists[uxPriority]));
    }

    vListInitialise(&xDelayedTaskList1);
    vListInitialise(&xDelayedTaskList2);
    vListInitialise(&xTasksWaitingTermination);
    vListInitialise(&xSuspendedTaskList);

    pxDelayedTaskList = &xDelayedTaskList1;
    pxOverflowDelayedTaskList = &xDelayedTaskList2;
}

/* ============================================================================
 * Task Creation
 * ============================================================================ */

BaseType_t xTaskCreate(TaskFunction_t pxTaskCode,
                       const char * const pcName,
                       const uint16_t usStackDepth,
                       void * const pvParameters,
                       UBaseType_t uxPriority,
                       TaskHandle_t * const pxCreatedTask)
{
    TCB_t *pxNewTCB;
    StackType_t *pxStack;
    BaseType_t xReturn;

    /* Allocate stack memory */
    pxStack = (StackType_t *)pvPortMalloc((size_t)usStackDepth * sizeof(StackType_t));

    if (pxStack != NULL)
    {
        /* Allocate TCB */
        pxNewTCB = (TCB_t *)pvPortMalloc(sizeof(TCB_t));

        if (pxNewTCB != NULL)
        {
            pxNewTCB->pxStack = pxStack;
        }
        else
        {
            vPortFree(pxStack);
            return pdFAIL;
        }
    }
    else
    {
        return pdFAIL;
    }

    /* Initialize the TCB */
    if (uxPriority >= (UBaseType_t)configMAX_PRIORITIES)
    {
        uxPriority = (UBaseType_t)configMAX_PRIORITIES - 1;
    }
    pxNewTCB->uxPriority = uxPriority;
    pxNewTCB->uxBasePriority = uxPriority;
    pxNewTCB->uxMutexesHeld = 0;

    /* Copy task name */
    if (pcName != NULL)
    {
        size_t i;
        for (i = 0; i < (size_t)configMAX_TASK_NAME_LEN - 1 && pcName[i] != '\0'; i++)
        {
            pxNewTCB->pcTaskName[i] = pcName[i];
        }
        pxNewTCB->pcTaskName[i] = '\0';
    }
    else
    {
        pxNewTCB->pcTaskName[0] = '\0';
    }

    /* Initialize list items */
    vListInitialiseItem(&(pxNewTCB->xStateListItem));
    vListInitialiseItem(&(pxNewTCB->xEventListItem));

    /* Set owner of list items to this TCB */
    listSET_LIST_ITEM_OWNER(&(pxNewTCB->xStateListItem), pxNewTCB);

    /* Event list item value: higher priority = lower value = closer to list front */
    listSET_LIST_ITEM_VALUE(&(pxNewTCB->xEventListItem),
                            (TickType_t)configMAX_PRIORITIES - (TickType_t)uxPriority);
    listSET_LIST_ITEM_OWNER(&(pxNewTCB->xEventListItem), pxNewTCB);

    /* Fill stack with known pattern for high water mark detection */
    #if (configCHECK_FOR_STACK_OVERFLOW > 1)
    {
        memset(pxNewTCB->pxStack, (int)tskSTACK_FILL_BYTE,
               (size_t)usStackDepth * sizeof(StackType_t));
    }
    #endif

    /* Initialize the stack frame. The port layer sets up the initial
     * context so the task will start executing at pxTaskCode when first
     * scheduled. Stack grows downward, so top = base + size - 1. */
    pxNewTCB->pxTopOfStack = pxPortInitialiseStack(
        pxNewTCB->pxStack + (usStackDepth - 1),
        pxTaskCode,
        pvParameters);

    /* Return handle if requested */
    if (pxCreatedTask != NULL)
    {
        *pxCreatedTask = (TaskHandle_t)pxNewTCB;
    }

    /* Add to scheduler */
    taskENTER_CRITICAL();
    {
        uxCurrentNumberOfTasks++;

        if (pxCurrentTCB == NULL)
        {
            /* First task created - initialize lists and set as current */
            pxCurrentTCB = pxNewTCB;
            if (uxCurrentNumberOfTasks == 1)
            {
                prvInitialiseTaskLists();
            }
        }
        else
        {
            /* If scheduler isn't running, the highest priority task should
             * be set as current so it runs first when scheduler starts. */
            if (xSchedulerRunning == pdFALSE)
            {
                if (pxCurrentTCB->uxPriority <= uxPriority)
                {
                    pxCurrentTCB = pxNewTCB;
                }
            }
        }

        /* Add to ready list */
        prvAddTaskToReadyList(pxNewTCB);
        xReturn = pdPASS;
    }
    taskEXIT_CRITICAL();

    /* If scheduler is running and new task is higher priority, yield */
    if (xSchedulerRunning != pdFALSE)
    {
        if (pxCurrentTCB->uxPriority < uxPriority)
        {
            taskYIELD();
        }
    }

    return xReturn;
}

/* ============================================================================
 * Task Deletion
 * ============================================================================ */

void vTaskDelete(TaskHandle_t xTaskToDelete)
{
    TCB_t *pxTCB;

    taskENTER_CRITICAL();
    {
        pxTCB = (xTaskToDelete == NULL) ? pxCurrentTCB : (TCB_t *)xTaskToDelete;

        /* Remove from ready/blocked list */
        if (uxListRemove(&(pxTCB->xStateListItem)) == 0)
        {
            taskRESET_READY_PRIORITY(pxTCB->uxPriority);
        }

        /* Remove from event list if on one */
        if (listLIST_ITEM_CONTAINER(&(pxTCB->xEventListItem)) != NULL)
        {
            uxListRemove(&(pxTCB->xEventListItem));
        }

        uxCurrentNumberOfTasks--;

        if (pxTCB == pxCurrentTCB)
        {
            /* Can't free ourselves - idle task will clean up */
            vListInsertEnd(&xTasksWaitingTermination, &(pxTCB->xStateListItem));
            ++uxDeletedTasksWaitingCleanUp;
        }
        else
        {
            vPortFree(pxTCB->pxStack);
            vPortFree(pxTCB);
        }
    }
    taskEXIT_CRITICAL();

    if (pxTCB == pxCurrentTCB)
    {
        portYIELD();
    }
}

/* ============================================================================
 * Task Delay
 * ============================================================================ */

void vTaskDelay(const TickType_t xTicksToDelay)
{
    TickType_t xTimeToWake;

    if (xTicksToDelay > 0)
    {
        taskENTER_CRITICAL();
        {
            /* Calculate absolute wake time */
            xTimeToWake = xTickCount + xTicksToDelay;

            /* Remove from ready list */
            if (uxListRemove(&(pxCurrentTCB->xStateListItem)) == 0)
            {
                taskRESET_READY_PRIORITY(pxCurrentTCB->uxPriority);
            }

            /* Set item value to wake time for sorted insertion */
            listSET_LIST_ITEM_VALUE(&(pxCurrentTCB->xStateListItem), xTimeToWake);

            if (xTimeToWake < xTickCount)
            {
                /* Overflow - add to overflow delayed list */
                vListInsert(pxOverflowDelayedTaskList,
                           &(pxCurrentTCB->xStateListItem));
            }
            else
            {
                vListInsert(pxDelayedTaskList,
                           &(pxCurrentTCB->xStateListItem));

                /* Update next unblock time if this task wakes sooner */
                if (xTimeToWake < xNextTaskUnblockTime)
                {
                    xNextTaskUnblockTime = xTimeToWake;
                }
            }
        }
        taskEXIT_CRITICAL();
    }

    /* Force a context switch since this task is now blocked */
    portYIELD();
}

void vTaskDelayUntil(TickType_t * const pxPreviousWakeTime,
                     const TickType_t xTimeIncrement)
{
    TickType_t xTimeToWake;
    BaseType_t xShouldDelay = pdFALSE;

    taskENTER_CRITICAL();
    {
        const TickType_t xConstTickCount = xTickCount;
        xTimeToWake = *pxPreviousWakeTime + xTimeIncrement;

        if (xConstTickCount < *pxPreviousWakeTime)
        {
            /* Tick counter has overflowed since last wake */
            if ((xTimeToWake < *pxPreviousWakeTime) && (xTimeToWake > xConstTickCount))
            {
                xShouldDelay = pdTRUE;
            }
        }
        else
        {
            if ((xTimeToWake < *pxPreviousWakeTime) || (xTimeToWake > xConstTickCount))
            {
                xShouldDelay = pdTRUE;
            }
        }

        *pxPreviousWakeTime = xTimeToWake;

        if (xShouldDelay != pdFALSE)
        {
            /* Remove from ready list */
            if (uxListRemove(&(pxCurrentTCB->xStateListItem)) == 0)
            {
                taskRESET_READY_PRIORITY(pxCurrentTCB->uxPriority);
            }

            listSET_LIST_ITEM_VALUE(&(pxCurrentTCB->xStateListItem), xTimeToWake);

            if (xTimeToWake < xConstTickCount)
            {
                vListInsert(pxOverflowDelayedTaskList,
                           &(pxCurrentTCB->xStateListItem));
            }
            else
            {
                vListInsert(pxDelayedTaskList,
                           &(pxCurrentTCB->xStateListItem));

                if (xTimeToWake < xNextTaskUnblockTime)
                {
                    xNextTaskUnblockTime = xTimeToWake;
                }
            }
        }
    }
    taskEXIT_CRITICAL();

    if (xShouldDelay != pdFALSE)
    {
        portYIELD();
    }
}

/* ============================================================================
 * Tick Processing
 *
 * Called from the SysTick ISR every tick. This is the scheduler's heartbeat.
 * It increments the tick counter and checks if any blocked tasks should wake.
 * ============================================================================ */

static void prvSwitchDelayedLists(void)
{
    List_t *pxTemp;
    pxTemp = pxDelayedTaskList;
    pxDelayedTaskList = pxOverflowDelayedTaskList;
    pxOverflowDelayedTaskList = pxTemp;
    xNumOfOverflows++;

    if (listLIST_IS_EMPTY(pxDelayedTaskList) != pdFALSE)
    {
        xNextTaskUnblockTime = portMAX_DELAY;
    }
    else
    {
        TCB_t *pxTCB = (TCB_t *)listGET_OWNER_OF_HEAD_ENTRY(pxDelayedTaskList);
        xNextTaskUnblockTime = listGET_LIST_ITEM_VALUE(&(pxTCB->xStateListItem));
    }
}

BaseType_t xTaskIncrementTick(void)
{
    TCB_t *pxTCB;
    TickType_t xItemValue;
    BaseType_t xSwitchRequired = pdFALSE;

    if (uxSchedulerSuspended == 0)
    {
        /* Increment tick count */
        const TickType_t xConstTickCount = xTickCount + 1;
        xTickCount = xConstTickCount;

        /* Handle tick overflow (swap delayed lists) */
        if (xConstTickCount == 0)
        {
            prvSwitchDelayedLists();
        }

        /* Check if any delayed tasks need to be unblocked */
        if (xConstTickCount >= xNextTaskUnblockTime)
        {
            for (;;)
            {
                if (listLIST_IS_EMPTY(pxDelayedTaskList) != pdFALSE)
                {
                    xNextTaskUnblockTime = portMAX_DELAY;
                    break;
                }

                pxTCB = (TCB_t *)listGET_OWNER_OF_HEAD_ENTRY(pxDelayedTaskList);
                xItemValue = listGET_LIST_ITEM_VALUE(&(pxTCB->xStateListItem));

                if (xConstTickCount < xItemValue)
                {
                    xNextTaskUnblockTime = xItemValue;
                    break;
                }

                /* Remove from delayed list and add to ready list */
                uxListRemove(&(pxTCB->xStateListItem));

                /* Remove from event list if waiting on one */
                if (listLIST_ITEM_CONTAINER(&(pxTCB->xEventListItem)) != NULL)
                {
                    uxListRemove(&(pxTCB->xEventListItem));
                }

                prvAddTaskToReadyList(pxTCB);

                /* If unblocked task has higher priority, request switch */
                if (pxTCB->uxPriority >= pxCurrentTCB->uxPriority)
                {
                    xSwitchRequired = pdTRUE;
                }
            }
        }

        /* Time slicing: if another task at the same priority is ready */
        #if (configUSE_TIME_SLICING == 1)
        {
            if (listCURRENT_LIST_LENGTH(
                    &(pxReadyTasksLists[pxCurrentTCB->uxPriority])) > 1)
            {
                xSwitchRequired = pdTRUE;
            }
        }
        #endif
    }

    return xSwitchRequired;
}

/* ============================================================================
 * Context Switch Selection
 *
 * Called by PendSV handler to determine which task should run next.
 * Updates pxCurrentTCB to point to the highest-priority ready task.
 * ============================================================================ */

void vTaskSwitchContext(void)
{
    if (uxSchedulerSuspended != 0)
    {
        xYieldPending = pdTRUE;
        return;
    }

    xYieldPending = pdFALSE;

    /* Check for stack overflow before switching away from current task */
    #if (configCHECK_FOR_STACK_OVERFLOW == 1)
    {
        if (pxCurrentTCB->pxTopOfStack <= pxCurrentTCB->pxStack)
        {
            vApplicationStackOverflowHook(
                (TaskHandle_t)pxCurrentTCB,
                pxCurrentTCB->pcTaskName);
        }
    }
    #elif (configCHECK_FOR_STACK_OVERFLOW == 2)
    {
        /* Check stack fill pattern at the bottom of the stack */
        const uint32_t * const pulStack = (uint32_t *)pxCurrentTCB->pxStack;
        const uint32_t ulCheckValue = (uint32_t)0xA5A5A5A5UL;

        if ((pulStack[0] != ulCheckValue) ||
            (pulStack[1] != ulCheckValue) ||
            (pulStack[2] != ulCheckValue) ||
            (pulStack[3] != ulCheckValue))
        {
            vApplicationStackOverflowHook(
                (TaskHandle_t)pxCurrentTCB,
                pxCurrentTCB->pcTaskName);
        }
    }
    #endif

    /* Select the highest priority ready task */
    taskSELECT_HIGHEST_PRIORITY_TASK();

    traceTASK_SWITCHED_IN();
}

/* ============================================================================
 * Scheduler Start
 * ============================================================================ */

/* Idle task function */
static portTASK_FUNCTION(prvIdleTask, pvParameters)
{
    (void)pvParameters;

    for (;;)
    {
        /* Clean up deleted tasks */
        if (uxDeletedTasksWaitingCleanUp > 0)
        {
            TCB_t *pxTCB;
            taskENTER_CRITICAL();
            {
                pxTCB = (TCB_t *)listGET_OWNER_OF_HEAD_ENTRY(&xTasksWaitingTermination);
                uxListRemove(&(pxTCB->xStateListItem));
                --uxCurrentNumberOfTasks;
                --uxDeletedTasksWaitingCleanUp;
            }
            taskEXIT_CRITICAL();

            vPortFree(pxTCB->pxStack);
            vPortFree(pxTCB);
        }

        #if (configUSE_IDLE_HOOK == 1)
        {
            vApplicationIdleHook();
        }
        #endif
    }
}

void vTaskStartScheduler(void)
{
    BaseType_t xReturn;

    /* Create the idle task at the lowest priority */
    xReturn = xTaskCreate(prvIdleTask,
                          "IDLE",
                          configMINIMAL_STACK_SIZE,
                          NULL,
                          0,  /* Priority 0 = lowest */
                          &xIdleTaskHandle);

    if (xReturn == pdPASS)
    {
        /* Disable interrupts before starting - the port layer will
         * re-enable them when the first task starts via SVC handler. */
        portDISABLE_INTERRUPTS();

        xSchedulerRunning = pdTRUE;
        xTickCount = 0;
        xNextTaskUnblockTime = portMAX_DELAY;

        /* Start the scheduler - this function does not return.
         * It configures SysTick, sets up priorities, and launches
         * the first task via SVC. */
        xPortStartScheduler();
    }

    /* Should never reach here */
    configASSERT(xReturn != pdFAIL);
}

/* ============================================================================
 * Task Query Functions
 * ============================================================================ */

TickType_t xTaskGetTickCount(void)
{
    return xTickCount;
}

TaskHandle_t xTaskGetCurrentTaskHandle(void)
{
    return (TaskHandle_t)pxCurrentTCB;
}

char *pcTaskGetName(TaskHandle_t xTaskToQuery)
{
    TCB_t *pxTCB = (xTaskToQuery == NULL) ? pxCurrentTCB : (TCB_t *)xTaskToQuery;
    return &(pxTCB->pcTaskName[0]);
}

BaseType_t xTaskGetSchedulerState(void)
{
    if (xSchedulerRunning == pdFALSE)
    {
        return taskSCHEDULER_NOT_STARTED;
    }
    if (uxSchedulerSuspended == 0)
    {
        return taskSCHEDULER_RUNNING;
    }
    return taskSCHEDULER_SUSPENDED;
}

UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t xTask)
{
    TCB_t *pxTCB = (xTask == NULL) ? pxCurrentTCB : (TCB_t *)xTask;
    uint8_t *pucStackByte = (uint8_t *)pxTCB->pxStack;
    UBaseType_t uxCount = 0;

    while (*pucStackByte == tskSTACK_FILL_BYTE)
    {
        pucStackByte++;
        uxCount++;
    }

    /* Return in stack-width words */
    return (UBaseType_t)(uxCount / sizeof(StackType_t));
}

void vTaskSuspend(TaskHandle_t xTaskToSuspend)
{
    TCB_t *pxTCB;

    taskENTER_CRITICAL();
    {
        pxTCB = (xTaskToSuspend == NULL) ? pxCurrentTCB : (TCB_t *)xTaskToSuspend;

        if (uxListRemove(&(pxTCB->xStateListItem)) == 0)
        {
            taskRESET_READY_PRIORITY(pxTCB->uxPriority);
        }

        if (listLIST_ITEM_CONTAINER(&(pxTCB->xEventListItem)) != NULL)
        {
            uxListRemove(&(pxTCB->xEventListItem));
        }

        vListInsertEnd(&xSuspendedTaskList, &(pxTCB->xStateListItem));
    }
    taskEXIT_CRITICAL();

    if (pxTCB == pxCurrentTCB)
    {
        portYIELD();
    }
}

void vTaskResume(TaskHandle_t xTaskToResume)
{
    TCB_t * const pxTCB = (TCB_t *)xTaskToResume;

    if (pxTCB != pxCurrentTCB && pxTCB != NULL)
    {
        taskENTER_CRITICAL();
        {
            if (listIS_CONTAINED_WITHIN(&xSuspendedTaskList,
                                        &(pxTCB->xStateListItem)) != pdFALSE)
            {
                uxListRemove(&(pxTCB->xStateListItem));
                prvAddTaskToReadyList(pxTCB);

                if (pxTCB->uxPriority >= pxCurrentTCB->uxPriority)
                {
                    taskYIELD();
                }
            }
        }
        taskEXIT_CRITICAL();
    }
}

void vTaskPrioritySet(TaskHandle_t xTask, UBaseType_t uxNewPriority)
{
    TCB_t *pxTCB;
    BaseType_t xYieldRequired = pdFALSE;

    if (uxNewPriority >= (UBaseType_t)configMAX_PRIORITIES)
    {
        uxNewPriority = (UBaseType_t)configMAX_PRIORITIES - 1;
    }

    taskENTER_CRITICAL();
    {
        pxTCB = (xTask == NULL) ? pxCurrentTCB : (TCB_t *)xTask;

        if (uxNewPriority != pxTCB->uxPriority)
        {
            if (uxNewPriority > pxCurrentTCB->uxPriority)
            {
                xYieldRequired = pdTRUE;
            }

            pxTCB->uxBasePriority = uxNewPriority;
            pxTCB->uxPriority = uxNewPriority;

            listSET_LIST_ITEM_VALUE(&(pxTCB->xEventListItem),
                                    (TickType_t)configMAX_PRIORITIES - (TickType_t)uxNewPriority);

            if (listIS_CONTAINED_WITHIN(&(pxReadyTasksLists[pxTCB->uxPriority]),
                                        &(pxTCB->xStateListItem)) != pdFALSE)
            {
                if (uxListRemove(&(pxTCB->xStateListItem)) == 0)
                {
                    taskRESET_READY_PRIORITY(pxTCB->uxPriority);
                }
                prvAddTaskToReadyList(pxTCB);
            }

            if (xYieldRequired != pdFALSE)
            {
                taskYIELD();
            }
        }
    }
    taskEXIT_CRITICAL();
}

UBaseType_t uxTaskPriorityGet(TaskHandle_t xTask)
{
    TCB_t *pxTCB;
    UBaseType_t uxReturn;

    taskENTER_CRITICAL();
    {
        pxTCB = (xTask == NULL) ? pxCurrentTCB : (TCB_t *)xTask;
        uxReturn = pxTCB->uxPriority;
    }
    taskEXIT_CRITICAL();

    return uxReturn;
}

void vTaskEndScheduler(void)
{
    portDISABLE_INTERRUPTS();
    xSchedulerRunning = pdFALSE;
    vPortEndScheduler();
}
