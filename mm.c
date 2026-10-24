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

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

// REQUIRED: modify cmd file or add #pragma DATA_SECTION to allocate memory for stack
// I modified the cmd file (lie and cheat)

// REQUIRED: add code to initialize the memory manager
void initMemoryManager(void)
{

}

// REQUIRED: add your malloc code here and update the SRD bits for the current thread
void * malloc_from_heap(uint32_t size_in_bytes)
{
    return 0;
}

// REQUIRED: add your free code here and update the SRD bits for the current thread
void free_to_heap(void *address_from_malloc)
{

}

// REQUIRED: add your custom MPU functions here (eg to return the srd bits)

// REQUIRED: initialize MPU here
void initMpu(void)
{
    // REQUIRED: call your MPU functions here
}

