/**
 * heap_4.c - FreeRTOS Heap Allocator (Scheme 4)
 *
 * Implements a first-fit allocator with free block coalescing.
 * This is the most commonly used FreeRTOS heap scheme because:
 * - It can allocate and free memory (unlike heap_1 which never frees)
 * - It coalesces adjacent free blocks (unlike heap_2 which fragments)
 * - It's deterministic enough for embedded use
 * - It doesn't require an external malloc (unlike heap_3)
 *
 * Memory Layout:
 * The heap is a static array (ucHeap). A linked list of BlockLink_t
 * structures tracks free regions. Allocated blocks have a BlockLink_t
 * header but are removed from the free list.
 *
 * ┌──────────────────────────────────────────────────────────────┐
 * │ ucHeap array                                                  │
 * ├──────┬──────────┬──────┬──────────┬──────┬───────────────────┤
 * │ hdr  │ ALLOC'D  │ hdr  │  FREE    │ hdr  │  ALLOC'D          │
 * │(used)│  BLOCK   │(free)│  BLOCK   │(used)│  BLOCK            │
 * └──────┴──────────┴──────┴──────────┴──────┴───────────────────┘
 *
 * Free list: xStart -> [free block] -> [free block] -> xEnd
 * xEnd has size 0 and serves as list terminator (sorted by address).
 */

#include <string.h>
#include "FreeRTOS.h"
#include "task.h"

/* Block link structure - prepended to every allocation.
 * Stored in the heap itself to minimize external metadata overhead. */
typedef struct A_BLOCK_LINK {
    struct A_BLOCK_LINK *pxNextFreeBlock;  /* Next free block (or NULL if allocated) */
    size_t xBlockSize;                     /* Total size including this header */
} BlockLink_t;

/* Minimum block size: header + at least enough for alignment */
static const size_t xHeapStructSize =
    (sizeof(BlockLink_t) + ((size_t)(portBYTE_ALIGNMENT - 1))) &
    ~((size_t)(portBYTE_ALIGNMENT - 1));

/* The heap itself - a static array sized by FreeRTOSConfig.h */
static uint8_t ucHeap[configTOTAL_HEAP_SIZE] __attribute__((aligned(8)));

/* Free list bookkeeping */
static BlockLink_t xStart;  /* List head (size 0, points to first free block) */
static BlockLink_t *pxEnd = NULL;  /* List tail marker (at end of heap) */

/* Statistics */
static size_t xFreeBytesRemaining = 0;
static size_t xMinimumEverFreeBytesRemaining = 0;
static size_t xBlockAllocatedBit = 0;  /* Bit set in xBlockSize when allocated */

/* Byte alignment mask */
static const size_t xAlignmentMask = portBYTE_ALIGNMENT - 1;

/**
 * prvInsertBlockIntoFreeList - Insert a free block in address order
 *
 * Maintains free list sorted by address to enable coalescing.
 * After insertion, checks if the new block can be merged with
 * its neighbors (both previous and next).
 */
static void prvInsertBlockIntoFreeList(BlockLink_t *pxBlockToInsert)
{
    BlockLink_t *pxIterator;
    uint8_t *puc;

    /* Walk the free list to find the correct position (sorted by address) */
    for (pxIterator = &xStart;
         pxIterator->pxNextFreeBlock < pxBlockToInsert;
         pxIterator = pxIterator->pxNextFreeBlock)
    {
        /* Iterate until we find where this block fits */
    }

    /* Check if we can merge with the PREVIOUS free block */
    puc = (uint8_t *)pxIterator;
    if ((puc + pxIterator->xBlockSize) == (uint8_t *)pxBlockToInsert)
    {
        /* Previous block is adjacent - absorb the new block into it */
        pxIterator->xBlockSize += pxBlockToInsert->xBlockSize;
        pxBlockToInsert = pxIterator;
    }

    /* Check if we can merge with the NEXT free block */
    puc = (uint8_t *)pxBlockToInsert;
    if ((puc + pxBlockToInsert->xBlockSize) ==
        (uint8_t *)pxIterator->pxNextFreeBlock)
    {
        if (pxIterator->pxNextFreeBlock != pxEnd)
        {
            /* Next block is adjacent - absorb it */
            pxBlockToInsert->xBlockSize +=
                pxIterator->pxNextFreeBlock->xBlockSize;
            pxBlockToInsert->pxNextFreeBlock =
                pxIterator->pxNextFreeBlock->pxNextFreeBlock;
        }
        else
        {
            pxBlockToInsert->pxNextFreeBlock = pxEnd;
        }
    }
    else
    {
        pxBlockToInsert->pxNextFreeBlock = pxIterator->pxNextFreeBlock;
    }

    if (pxIterator != pxBlockToInsert)
    {
        pxIterator->pxNextFreeBlock = pxBlockToInsert;
    }
}

/**
 * prvHeapInit - Initialize the heap on first allocation
 *
 * Creates a single free block spanning the entire heap.
 * Aligns the start address and places the end marker at the end.
 */
static void prvHeapInit(void)
{
    BlockLink_t *pxFirstFreeBlock;
    uint8_t *pucAlignedHeap;
    size_t uxAddress;

    /* Align the start of the heap */
    uxAddress = (size_t)ucHeap;
    if ((uxAddress & xAlignmentMask) != 0)
    {
        uxAddress += (portBYTE_ALIGNMENT - 1);
        uxAddress &= ~xAlignmentMask;
    }
    pucAlignedHeap = (uint8_t *)uxAddress;

    /* xStart: head of the free list, size 0 */
    xStart.pxNextFreeBlock = (BlockLink_t *)pucAlignedHeap;
    xStart.xBlockSize = 0;

    /* pxEnd: tail marker at the end of usable heap space */
    uxAddress = ((size_t)pucAlignedHeap) + configTOTAL_HEAP_SIZE;
    uxAddress -= xHeapStructSize;
    uxAddress &= ~xAlignmentMask;
    pxEnd = (BlockLink_t *)uxAddress;
    pxEnd->xBlockSize = 0;
    pxEnd->pxNextFreeBlock = NULL;

    /* Single free block covers the entire heap between start and end */
    pxFirstFreeBlock = (BlockLink_t *)pucAlignedHeap;
    pxFirstFreeBlock->xBlockSize = uxAddress - (size_t)pxFirstFreeBlock;
    pxFirstFreeBlock->pxNextFreeBlock = pxEnd;

    xFreeBytesRemaining = pxFirstFreeBlock->xBlockSize;
    xMinimumEverFreeBytesRemaining = pxFirstFreeBlock->xBlockSize;

    /* The MSB of xBlockSize is used as an "allocated" flag */
    xBlockAllocatedBit = ((size_t)1) << ((sizeof(size_t) * 8) - 1);
}

/* ============================================================================
 * Public API
 * ============================================================================ */

void *pvPortMalloc(size_t xWantedSize)
{
    BlockLink_t *pxBlock, *pxPreviousBlock, *pxNewBlockLink;
    void *pvReturn = NULL;

    /* Initialize heap on first call */
    if (pxEnd == NULL)
    {
        prvHeapInit();
    }

    /* The requested size must not use the MSB (reserved for allocated flag) */
    if ((xWantedSize & xBlockAllocatedBit) == 0)
    {
        if (xWantedSize > 0)
        {
            /* Add header size */
            xWantedSize += xHeapStructSize;

            /* Align up */
            if ((xWantedSize & xAlignmentMask) != 0)
            {
                xWantedSize += (portBYTE_ALIGNMENT -
                               (xWantedSize & xAlignmentMask));
            }
        }

        if (xWantedSize > 0 && xWantedSize <= xFreeBytesRemaining)
        {
            /* First-fit: walk the free list for a block large enough */
            pxPreviousBlock = &xStart;
            pxBlock = xStart.pxNextFreeBlock;

            while ((pxBlock->xBlockSize < xWantedSize) &&
                   (pxBlock->pxNextFreeBlock != NULL))
            {
                pxPreviousBlock = pxBlock;
                pxBlock = pxBlock->pxNextFreeBlock;
            }

            if (pxBlock != pxEnd)
            {
                /* Found a suitable block - return pointer past the header */
                pvReturn = (void *)(((uint8_t *)pxPreviousBlock->pxNextFreeBlock) +
                                    xHeapStructSize);

                /* Remove this block from the free list */
                pxPreviousBlock->pxNextFreeBlock = pxBlock->pxNextFreeBlock;

                /* Split the block if it's significantly larger than needed */
                if ((pxBlock->xBlockSize - xWantedSize) > (xHeapStructSize << 1))
                {
                    /* Create a new free block from the remainder */
                    pxNewBlockLink = (BlockLink_t *)(((uint8_t *)pxBlock) +
                                                     xWantedSize);
                    pxNewBlockLink->xBlockSize = pxBlock->xBlockSize - xWantedSize;

                    pxBlock->xBlockSize = xWantedSize;

                    /* Insert the remainder back into the free list */
                    prvInsertBlockIntoFreeList(pxNewBlockLink);
                }

                xFreeBytesRemaining -= pxBlock->xBlockSize;

                if (xFreeBytesRemaining < xMinimumEverFreeBytesRemaining)
                {
                    xMinimumEverFreeBytesRemaining = xFreeBytesRemaining;
                }

                /* Mark as allocated (set MSB of size field) */
                pxBlock->xBlockSize |= xBlockAllocatedBit;
                pxBlock->pxNextFreeBlock = NULL;
            }
        }
    }

    #if (configUSE_MALLOC_FAILED_HOOK == 1)
    {
        if (pvReturn == NULL)
        {
            vApplicationMallocFailedHook();
        }
    }
    #endif

    return pvReturn;
}

void vPortFree(void *pv)
{
    uint8_t *puc = (uint8_t *)pv;
    BlockLink_t *pxLink;

    if (pv != NULL)
    {
        /* Step back to the BlockLink_t header */
        puc -= xHeapStructSize;
        pxLink = (BlockLink_t *)puc;

        /* Verify this block is actually allocated */
        configASSERT((pxLink->xBlockSize & xBlockAllocatedBit) != 0);
        configASSERT(pxLink->pxNextFreeBlock == NULL);

        if ((pxLink->xBlockSize & xBlockAllocatedBit) != 0)
        {
            if (pxLink->pxNextFreeBlock == NULL)
            {
                /* Clear the allocated flag */
                pxLink->xBlockSize &= ~xBlockAllocatedBit;

                /* Add freed block back to free list (with coalescing) */
                xFreeBytesRemaining += pxLink->xBlockSize;
                prvInsertBlockIntoFreeList(pxLink);
            }
        }
    }
}

size_t xPortGetFreeHeapSize(void)
{
    return xFreeBytesRemaining;
}

size_t xPortGetMinimumEverFreeHeapSize(void)
{
    return xMinimumEverFreeBytesRemaining;
}

void vPortInitialiseBlocks(void)
{
    /* Nothing to do - heap is static */
}
