// Memory manager functions
// J Losh

//-----------------------------------------------------------------------------
// Hardware Target
//-----------------------------------------------------------------------------

// Target uC:       TM4C123GH6PM
// System Clock:    40 MHz

//-----------------------------------------------------------------------------
// Device includes, defines, and assembler directives
//-----------------------------------------------------------------------------

#include <stdint.h>
#include <stdbool.h>
#include "tm4c123gh6pm.h"
#include "mm.h"

//===================
// Defines
//===================

#define HEAP_BEGINS 0x20001000 // 1st address after the 4 KiB os space
#define NUM_BLOCKS 28 // 28 KiB / 1 KiB = 28 blocks
#define BLOCK_SIZE 1024 // Allocation Unit

//===================
// Table
//===================

// Memory allocation table
typedef struct
{
    bool isUsed;
    uint8_t blockLen;
    uint32_t pid; // Owner of block
} HEAP_BLOCK;

//=======================
// Special Use Variables
//=======================

static HEAP_BLOCK allocTable[NUM_BLOCKS];

extern uint32_t pid; // ****Fake pid for mini project NEED TO ADJUST LATER****

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

// DONE: modify cmd file or add #pragma DATA_SECTION to allocate memory for stack
// I modified the cmd file (lie and cheat)

// Done: add code to initialize the memory manager
// Zero every block
void initMemoryManager(void)
{
    int i;

    for(i = 0; i < NUM_BLOCKS; i++)
    {
        allocTable[i].isUsed = false;
        allocTable[i].blockLen = 0;
        allocTable[i].pid = 0;
    }
}

// Done: add your malloc code here and update the SRD bits for the current thread
// With one caveat, we will use other functions for the SRD bits
void * malloc_from_heap(uint32_t size_in_bytes)
{
    uint8_t blocks; // How many blocks do we need
    uint8_t count = 0; // Useful for finding contiguous blocks
    uint8_t startingPnt; // First block

    // Does it fit?
    if (size_in_bytes == 0 || size_in_bytes > (NUM_BLOCKS * BLOCK_SIZE))
    {
        return 0;
    }

    // Needed blocks rounded up to required size of 1 KiB
    // by adding 1023 we push any partial block over to the next whole one
    blocks = (size_in_bytes + BLOCK_SIZE - 1) / BLOCK_SIZE;

    // Find free blocks in a row
    uint8_t i;
    uint8_t j;
    for (i = 0; i < NUM_BLOCKS; i++)
    {
        if (allocTable[i].isUsed)
        {
            count = 0; // Any used block breaks count, needs to be contiguous
        }
        else
        {
            count++;
            if (count == blocks)
            {
                // Example: If we need 3 blocks and find 3 empty spots ending on allocTable[7],
                // then our math should be 7 - 3 = 4, but to align we add 1 and get 5
                // We would use allocTable[5-7] and allocTable[5] would be our first block
                startingPnt = (i - blocks) + 1;
                for (j = startingPnt; j <= i; j++)
                {
                    allocTable[j].isUsed = true;
                    allocTable[j].blockLen = 0; // For contiguous, leave other block lengths clear
                    allocTable[j].pid = pid;
                }
                allocTable[startingPnt].blockLen = blocks; // Save total block length on first block

                return (void *)(HEAP_BEGINS + (startingPnt * BLOCK_SIZE)); // From class notes: add to the base address the size of block
            }
        }
    }

    // No space large enough
    return 0;
}

// REQUIRED: add your free code here and update the SRD bits for the current thread
void free_to_heap(void *address_from_malloc)
{
    uint32_t freeAddress = (uint32_t)address_from_malloc;
    uint8_t indx;
    uint8_t len;

    // Null pointer, nothing to free, Dr. Losh suggested this to avoid MPU faulting
    if (address_from_malloc == 0)
    {
        return;
    }

    // Is the address valid
    if (HEAP_BEGINS > freeAddress || freeAddress > 0x20007FFF)
    {
        return;
    }

    // Is the address in the aligned
    if ((freeAddress % BLOCK_SIZE) != 0)
    {
        return;
    }

    // Reverse address calculation from malloc from heap to find correct table index (starting block)
    indx = ((freeAddress - HEAP_BEGINS) / BLOCK_SIZE);

    // Check if its the first block
    // !isUsed = already free, blockLen == 0 could be in the middle of an allocation
    if (!allocTable[indx].isUsed || allocTable[indx].blockLen == 0)
    {
        return;
    }

    // FREEDOM, free every block in this allocation
    len = allocTable[indx].blockLen;
    uint8_t i;
    for (i = indx; i < (indx + len); i++)
    {
        allocTable[i].isUsed = false;
        allocTable[i].blockLen = 0;
        allocTable[i].pid = 0;
    }
}

// REQUIRED: add your custom MPU functions here (eg to return the srd bits)

// REQUIRED: initialize MPU here
void initMpu(void)
{
    // REQUIRED: call your MPU functions here
}

