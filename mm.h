// Student: Angel Vidal
// Memory manager functions
// J Losh

//-----------------------------------------------------------------------------
// Hardware Target
//-----------------------------------------------------------------------------

// Target uC:       TM4C123GH6PM
// System Clock:    40 MHz

#ifndef MM_H_
#define MM_H_
#include <stdbool.h>
//===================
// Defines
//===================

#define HEAP_BEGINS 0x20001000 // 1st address after the 4 KiB os space
#define NUM_BLOCKS 28 // 28 KiB / 1 KiB = 28 blocks
#define BLOCK_SIZE 1024 // Allocation Unit

// tm4c123gh6pm.h does not have defines for Access Permission but does for never execute
// we will make ours per table 3-5 from pg. 129 to fill in MPUATTR register bits 24-26
#define PRIV_RW_UNPRIV_NOACC 0x01000000 // Privileged has RW, unprivileged has no access (AP = 001)
#define FULL_ACCESS 0x03000000 // Full access, RW for both (AP = 011)

// Sizes we need, bits 5 : 1 pg. 192
#define SIZE_4G 0x0000003E // 2^32, background (N = 32 - 1 = 31)
#define SIZE_256K 0x00000022 // 2^18, flash (N = 18 - 1 = 17)
#define SIZE_8K 0x00000018 // 2^13, ea SRAM region (N =  13 - 1 = 12)

// Calculation to find correct size, using memory map from pgs. 92-94 and a hex calculator
// Peripheral addresses: 0x4000.0000 - 0x400f.ffff
// Bit-band addresses: 0x4200.0000 - 0x43ff.ffff
// 44000000 - 40000000 = 400.0000 = 4 * 16^6 =67,108,864/1,048,576 = 64MiB
#define SIZE_64M 0x00000032 // 2^26 perphs + bit band (N = 26 - 1 = 25)

// SRAM Mapping
#define SRAM_BASE 0x20000000
#define SRAM_BEGINNING 3 // The SRAM Regions are 3-6, and begin at 3
#define SRAM_REGIONS 4 // We have 4 SRAM Regions 32KiB/8KiB = 4
#define SUBREGION_SIZE 1024 // Ea subregion is 1KiB
#define SRAM_SUBREGIONS 32 // 32KiB/1KiB = 32 bits for the mask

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

extern HEAP_BLOCK allocTable[NUM_BLOCKS];

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

void * malloc_from_heap(uint32_t size_in_bytes);
void free_to_heap(void *address_from_malloc);
void initMemoryManager(void);
void initMpu(void);
void * malloc_from_local(uint32_t size_in_bytes, uint32_t pid);
void free_to_local(uint32_t pid);

// Added subroutines from Mini
uint64_t createNoSramAccessMask(void);
void addSramAccessWindow(uint64_t *srdBitMask, uint32_t *baseAdd, uint32_t size_in_bytes);
void setBackgroundRule(void);
void allowFlashAccess(void);
void allowPeripheralAccess(void);
void setupSramAccess(void);
void applySramAccessMask(uint64_t srdBitMask);
void enableMpu(void);
#endif
