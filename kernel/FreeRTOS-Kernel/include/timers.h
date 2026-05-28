/**
 * timers.h - FreeRTOS Software Timer API
 *
 * Software timers execute callback functions at specified intervals
 * without requiring a dedicated task per timer. All callbacks run in
 * the context of the timer service task (daemon task).
 */

#ifndef INC_TIMERS_H
#define INC_TIMERS_H

#include "FreeRTOS.h"
#include "task.h"

typedef void *TimerHandle_t;
typedef void (*TimerCallbackFunction_t)(TimerHandle_t xTimer);

/**
 * xTimerCreate - Create a software timer
 */
TimerHandle_t xTimerCreate(const char * const pcTimerName,
                           const TickType_t xTimerPeriodInTicks,
                           const UBaseType_t uxAutoReload,
                           void * const pvTimerID,
                           TimerCallbackFunction_t pxCallbackFunction);

/**
 * xTimerStart - Start a timer
 */
BaseType_t xTimerStart(TimerHandle_t xTimer, TickType_t xTicksToWait);

/**
 * xTimerStop - Stop a running timer
 */
BaseType_t xTimerStop(TimerHandle_t xTimer, TickType_t xTicksToWait);

/**
 * xTimerReset - Restart a timer (resets the period)
 */
BaseType_t xTimerReset(TimerHandle_t xTimer, TickType_t xTicksToWait);

/**
 * pvTimerGetTimerID - Get the timer's ID (user-defined pointer)
 */
void *pvTimerGetTimerID(TimerHandle_t xTimer);

#endif /* INC_TIMERS_H */
