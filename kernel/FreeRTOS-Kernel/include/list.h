/**
 * list.h - FreeRTOS Linked List Implementation
 *
 * FreeRTOS uses circular doubly-linked lists extensively for:
 * - Ready task lists (one per priority level)
 * - Delayed task lists (sorted by wake time)
 * - Event/semaphore wait lists
 *
 * Key design decisions:
 * - Items have an "item value" used for sorted insertion (e.g., wake time)
 * - Each list has a sentinel/end item with max value for efficient traversal
 * - Items store a back-pointer to their owning TCB (pvOwner)
 * - Items know which list they belong to (pvContainer)
 */

#ifndef INC_LIST_H
#define INC_LIST_H

#include <stddef.h>
#include <stdint.h>

/* list.h is always included after FreeRTOS.h which defines these types.
 * We use the portmacro types (TickType_t, BaseType_t, UBaseType_t) which
 * are guaranteed to be defined before this file is included. */
#ifndef portMAX_DELAY
    typedef uint32_t TickType_t;
    typedef int32_t BaseType_t;
    typedef uint32_t UBaseType_t;
    #define portMAX_DELAY ((TickType_t)0xFFFFFFFFUL)
#endif

/* Forward declaration */
struct xLIST;

/* ============================================================================
 * List Item - An element in a FreeRTOS list
 * ============================================================================ */
typedef struct xLIST_ITEM {
    TickType_t xItemValue;              /* Sort value (e.g., wake-up tick) */
    struct xLIST_ITEM * volatile pxNext;  /* Next item in the list */
    struct xLIST_ITEM * volatile pxPrevious; /* Previous item */
    void *pvOwner;                      /* Back-pointer to owning object (TCB) */
    struct xLIST * volatile pvContainer; /* Which list this item is in */
} ListItem_t;

/* Mini list item - used only as the list end marker (saves memory) */
typedef struct xMINI_LIST_ITEM {
    TickType_t xItemValue;
    struct xLIST_ITEM * volatile pxNext;
    struct xLIST_ITEM * volatile pxPrevious;
} MiniListItem_t;

/* ============================================================================
 * List - A circular doubly-linked list with sentinel
 * ============================================================================ */
typedef struct xLIST {
    volatile UBaseType_t uxNumberOfItems;  /* Number of items in the list */
    ListItem_t * volatile pxIndex;         /* Current traversal position */
    MiniListItem_t xListEnd;               /* Sentinel end marker */
} List_t;

/* ============================================================================
 * List Initialization
 * ============================================================================ */

/**
 * vListInitialise - Initialize a list to empty state
 * Sets up the sentinel end item with max value, pointing to itself.
 */
void vListInitialise(List_t * const pxList);

/**
 * vListInitialiseItem - Initialize a list item
 * Sets pvContainer to NULL (not in any list).
 */
void vListInitialiseItem(ListItem_t * const pxItem);

/* ============================================================================
 * List Operations
 * ============================================================================ */

/**
 * vListInsertEnd - Insert item at the current index position (FIFO order)
 * Used for ready lists where insertion order within a priority doesn't matter
 * for correctness, but FIFO gives fair round-robin behavior.
 */
void vListInsertEnd(List_t * const pxList, ListItem_t * const pxNewListItem);

/**
 * vListInsert - Insert item in sort order (ascending by xItemValue)
 * Used for delayed task lists where items must be sorted by wake time.
 */
void vListInsert(List_t * const pxList, ListItem_t * const pxNewListItem);

/**
 * uxListRemove - Remove an item from its list
 * Returns the number of items remaining in the list.
 */
UBaseType_t uxListRemove(ListItem_t * const pxItemToRemove);

/* ============================================================================
 * List Access Macros
 *
 * These are macros rather than functions for performance - list operations
 * are in the critical path of the scheduler.
 * ============================================================================ */

/* Get number of items in a list */
#define listCURRENT_LIST_LENGTH(pxList) ((pxList)->uxNumberOfItems)

/* Get the item value */
#define listGET_LIST_ITEM_VALUE(pxListItem) ((pxListItem)->xItemValue)

/* Set the item value */
#define listSET_LIST_ITEM_VALUE(pxListItem, xValue) \
    ((pxListItem)->xItemValue = (xValue))

/* Get the owner (TCB) of a list item */
#define listGET_LIST_ITEM_OWNER(pxListItem) ((pxListItem)->pvOwner)

/* Set the owner of a list item */
#define listSET_LIST_ITEM_OWNER(pxListItem, pxOwner) \
    ((pxListItem)->pvOwner = (void *)(pxOwner))

/* Get the list an item belongs to */
#define listLIST_ITEM_CONTAINER(pxListItem) ((pxListItem)->pvContainer)

/* Check if a list is empty */
#define listLIST_IS_EMPTY(pxList) \
    ((BaseType_t)((pxList)->uxNumberOfItems == (UBaseType_t)0))

/* Get the owner of the head entry (first item after end marker) */
#define listGET_OWNER_OF_HEAD_ENTRY(pxList) \
    ((&((pxList)->xListEnd))->pxNext->pvOwner)

/* Advance pxIndex to the next item (wrapping past end marker).
 * Used by the scheduler to round-robin through equal-priority tasks. */
#define listGET_OWNER_OF_NEXT_ENTRY(pxTCB, pxList) do { \
    List_t * const pxConstList = (pxList); \
    (pxConstList)->pxIndex = (pxConstList)->pxIndex->pxNext; \
    if ((void *)(pxConstList)->pxIndex == (void *)&((pxConstList)->xListEnd)) { \
        (pxConstList)->pxIndex = (pxConstList)->pxIndex->pxNext; \
    } \
    (pxTCB) = (pxConstList)->pxIndex->pvOwner; \
} while (0)

/* Check if a list item is within a list */
#define listIS_CONTAINED_WITHIN(pxList, pxListItem) \
    ((BaseType_t)((pxListItem)->pvContainer == (pxList)))

/* Get the value of the head item in the list (lowest value / earliest wake) */
#define listGET_ITEM_VALUE_OF_HEAD_ENTRY(pxList) \
    (((pxList)->xListEnd).pxNext->xItemValue)

#endif /* INC_LIST_H */
