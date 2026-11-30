// Student: Angel Vidal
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
#include "tm4c123gh6pm.h"
#include "mm.h"
#include "asm.h"

//=======================
// Special Use Variables
//=======================

// extern so that kernel and mm can share alloc table
HEAP_BLOCK allocTable[NUM_BLOCKS];

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

// DONE: modify cmd file or add #pragma DATA_SECTION to allocate memory for stack
// I modified the cmd file (lie and cheat)

// DONE: add code to initialize the memory manager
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

// DONE: add your malloc code here and update the SRD bits for the current thread
// With one caveat, we will use other functions for the SRD bits
void * malloc_from_heap(uint32_t size_in_bytes)
{
    // Svc call to return the address we get when mallocing
    return memSvcCall(MALLOC, size_in_bytes);
}

// DONE: add your free code here and update the SRD bits for the current thread (this will not be used, free_to_local is used instead)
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

// Done: add your custom MPU functions here (eg to return the srd bits)
// Returns the values of the srdBits to allow no access to SRAM
uint64_t createNoSramAccessMask(void)
{
    return 0; // SRD 0 means the "lock" is enabled
}

// Adds access to the requested SRAM address range.
void addSramAccessWindow(uint64_t *srdBitMask, uint32_t *baseAdd, uint32_t size_in_bytes)
{
    uint32_t startAdd = (uint32_t) baseAdd;
    uint32_t startingBit;
    uint32_t endBit;

    // Address is outside of SRAM or does not exist
    if (size_in_bytes == 0 || startAdd < SRAM_BASE)
    {
        return;
    }

    startingBit = (startAdd - SRAM_BASE) / SUBREGION_SIZE; // The first bit for this window, divide by 1024 to get correct bit
    endBit = ((startAdd + size_in_bytes - 1) - SRAM_BASE) / SUBREGION_SIZE; // The last bit for this window, - 1, otherwise we are getting into the next chunk

    uint32_t i;
    for (i = startingBit; i <= endBit && i < SRAM_SUBREGIONS; i++)
    {
        *srdBitMask |= ((uint64_t)1 << i);
    }

}

// Table 3-6 pg. 130 recommended settings (use for MPUATTR Register)
// Flash: TEX = 000, S = 0, C = 1, B =0
// SRAM (internal): TEX = 000, S = 1, C = 1, B = 0
// Perph: TEX = 000, S = 1, C = 0, B = 1

// Region 0: 4Gib, RW for all, no X, this region covers every possible address
void setBackgroundRule(void)
{
    NVIC_MPU_NUMBER_R = 0; // Pg. 189, write before base
    NVIC_MPU_BASE_R = 0X00000000;
    NVIC_MPU_ATTR_R = NVIC_MPU_ATTR_XN | FULL_ACCESS | SIZE_4G | NVIC_MPU_ATTR_ENABLE;
}

// Region 1: 256Kib of flash, RWX, base address overlaps with region 0 because region 0 covers all
void allowFlashAccess(void)
{
    NVIC_MPU_NUMBER_R = 1;
    NVIC_MPU_BASE_R = 0X00000000; // Starts at the bottom
    NVIC_MPU_ATTR_R = FULL_ACCESS | NVIC_MPU_ATTR_CACHEABLE | SIZE_256K | NVIC_MPU_ATTR_ENABLE;
}

// Region 2: 64MiB of peripherals and bit banding, full access
void allowPeripheralAccess(void)
{
    NVIC_MPU_NUMBER_R = 2;
    NVIC_MPU_BASE_R = 0X40000000;
    NVIC_MPU_ATTR_R = NVIC_MPU_ATTR_XN | FULL_ACCESS | NVIC_MPU_ATTR_SHAREABLE | NVIC_MPU_ATTR_BUFFRABLE | SIZE_64M | NVIC_MPU_ATTR_ENABLE;
}


// Region 3-6: 4x 8KiB = 32 KiB of SRAM, Privileged RW, unprivileged no access, no X
void setupSramAccess(void)
{
    NVIC_MPU_NUMBER_R = 3;
    NVIC_MPU_BASE_R = SRAM_BASE;
    NVIC_MPU_ATTR_R = NVIC_MPU_ATTR_XN | PRIV_RW_UNPRIV_NOACC | NVIC_MPU_ATTR_SHAREABLE | NVIC_MPU_ATTR_CACHEABLE | NVIC_MPU_ATTR_SRD_M | SIZE_8K | NVIC_MPU_ATTR_ENABLE;

    NVIC_MPU_NUMBER_R = 4;
    NVIC_MPU_BASE_R = SRAM_BASE + 0x2000;
    NVIC_MPU_ATTR_R = NVIC_MPU_ATTR_XN | PRIV_RW_UNPRIV_NOACC | NVIC_MPU_ATTR_SHAREABLE | NVIC_MPU_ATTR_CACHEABLE | NVIC_MPU_ATTR_SRD_M | SIZE_8K | NVIC_MPU_ATTR_ENABLE;

    NVIC_MPU_NUMBER_R = 5;
    NVIC_MPU_BASE_R = SRAM_BASE + 0x4000;
    NVIC_MPU_ATTR_R = NVIC_MPU_ATTR_XN | PRIV_RW_UNPRIV_NOACC | NVIC_MPU_ATTR_SHAREABLE | NVIC_MPU_ATTR_CACHEABLE | NVIC_MPU_ATTR_SRD_M | SIZE_8K | NVIC_MPU_ATTR_ENABLE;

    NVIC_MPU_NUMBER_R = 6;
    NVIC_MPU_BASE_R = SRAM_BASE + 0x6000;
    NVIC_MPU_ATTR_R = NVIC_MPU_ATTR_XN | PRIV_RW_UNPRIV_NOACC | NVIC_MPU_ATTR_SHAREABLE | NVIC_MPU_ATTR_CACHEABLE | NVIC_MPU_ATTR_SRD_M | SIZE_8K | NVIC_MPU_ATTR_ENABLE;
 }

// Applies the SRD bits to the MPU regions. This function will only be called in privileged mode.
void applySramAccessMask(uint64_t srdBitMask)
{
    uint8_t i;
    uint32_t srd;

    // Step through srdBitMask shifting it to get through all regions and allow access to Region 0 rules
    for (i = 0; i < SRAM_REGIONS; i++)
    {
        // Shift current region's 8 bits down and keep only the lowest 8 bits
        srd = (srdBitMask >> (i * 8)) & 0xFF;
        NVIC_MPU_NUMBER_R =  SRAM_BEGINNING + i;
        // Clear SRD and shift SRD bits to correct spot, bits 15:8
        NVIC_MPU_ATTR_R = (NVIC_MPU_ATTR_R & ~NVIC_MPU_ATTR_SRD_M) | (srd << 8);
    }

    // We might be making changes after the MPU is enabled, lets put a barrier
    mpuBarrier();
}

// Enable the mpu and run the barrier suggested on pg. 127
void enableMpu(void)
{
    NVIC_MPU_CTRL_R = NVIC_MPU_CTRL_ENABLE;
    mpuBarrier();
}

// Malloc logic to be used by createThread during startup, and to be called by a svc call during runtime
void * malloc_from_local(uint32_t size_in_bytes, uint32_t pid)
{
    uint8_t i;
    uint8_t j;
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

    // Not enough space
    return 0;
}

void free_to_local(uint32_t pid)
{
    uint8_t i;

    // Search for blocks with pid as owner
    for(i = 0; i < NUM_BLOCKS; i++)
    {
        if(allocTable[i].pid == pid)
        {
            allocTable[i].isUsed = false;
            allocTable[i].blockLen = 0;
            allocTable[i].pid = 0;
        }
    }
}

// Done: initialize MPU here
void initMpu(void)
{
    // MPU Setup, background, flash, peripherals, SRAM regions then enable MPU
    setBackgroundRule();
    allowFlashAccess();
    allowPeripheralAccess();
    setupSramAccess();
    enableMpu();
}

