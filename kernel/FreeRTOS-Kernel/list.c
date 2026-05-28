/**
 * list.c - FreeRTOS Linked List Implementation
 *
 * Implements the circular doubly-linked list operations used throughout
 * the FreeRTOS kernel. These lists form the backbone of task scheduling:
 * each priority level has a ready list, and blocked tasks are placed in
 * a sorted delay list ordered by wake-up time.
 */

#include "FreeRTOS.h"
#include "list.h"

void vListInitialise(List_t * const pxList)
{
    /* The end item acts as a sentinel. Its value is set to maximum so that
     * it always remains at the end of a sorted insertion. */
    pxList->pxIndex = (ListItem_t *)&(pxList->xListEnd);

    pxList->xListEnd.xItemValue = portMAX_DELAY;

    /* Circular: end points to itself when list is empty */
    pxList->xListEnd.pxNext = (ListItem_t *)&(pxList->xListEnd);
    pxList->xListEnd.pxPrevious = (ListItem_t *)&(pxList->xListEnd);

    pxList->uxNumberOfItems = (UBaseType_t)0U;
}

void vListInitialiseItem(ListItem_t * const pxItem)
{
    /* Mark as not belonging to any list */
    pxItem->pvContainer = NULL;
}

void vListInsertEnd(List_t * const pxList, ListItem_t * const pxNewListItem)
{
    /* Insert before the current index position. For ready lists, this gives
     * FIFO ordering among equal-priority tasks (round-robin fairness). */
    ListItem_t * const pxIndex = pxList->pxIndex;

    pxNewListItem->pxNext = pxIndex;
    pxNewListItem->pxPrevious = pxIndex->pxPrevious;

    pxIndex->pxPrevious->pxNext = pxNewListItem;
    pxIndex->pxPrevious = pxNewListItem;

    pxNewListItem->pvContainer = (struct xLIST *)pxList;

    (pxList->uxNumberOfItems)++;
}

void vListInsert(List_t * const pxList, ListItem_t * const pxNewListItem)
{
    /* Find the correct sorted position (ascending by xItemValue).
     * Walk from the end sentinel forward until we find an item with
     * a value greater than ours, then insert before it. */
    ListItem_t *pxIterator;
    const TickType_t xValueOfInsertion = pxNewListItem->xItemValue;

    if (xValueOfInsertion == portMAX_DELAY)
    {
        /* Special case: max value goes just before the end sentinel */
        pxIterator = pxList->xListEnd.pxPrevious;
    }
    else
    {
        for (pxIterator = (ListItem_t *)&(pxList->xListEnd);
             pxIterator->pxNext->xItemValue <= xValueOfInsertion;
             pxIterator = pxIterator->pxNext)
        {
            /* Walk forward to find insertion point */
        }
    }

    /* Insert after pxIterator */
    pxNewListItem->pxNext = pxIterator->pxNext;
    pxNewListItem->pxNext->pxPrevious = pxNewListItem;
    pxNewListItem->pxPrevious = pxIterator;
    pxIterator->pxNext = pxNewListItem;

    pxNewListItem->pvContainer = (struct xLIST *)pxList;

    (pxList->uxNumberOfItems)++;
}

UBaseType_t uxListRemove(ListItem_t * const pxItemToRemove)
{
    List_t * const pxList = (List_t *)pxItemToRemove->pvContainer;

    /* Standard doubly-linked removal */
    pxItemToRemove->pxNext->pxPrevious = pxItemToRemove->pxPrevious;
    pxItemToRemove->pxPrevious->pxNext = pxItemToRemove->pxNext;

    /* If the list's index was pointing at the removed item, advance it */
    if (pxList->pxIndex == pxItemToRemove)
    {
        pxList->pxIndex = pxItemToRemove->pxPrevious;
    }

    pxItemToRemove->pvContainer = NULL;
    (pxList->uxNumberOfItems)--;

    return pxList->uxNumberOfItems;
}
