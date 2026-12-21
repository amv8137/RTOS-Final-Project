// Student: Angel Vidal
// Shell functions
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
#include "faults.h"
#include "asm.h"
#include "stringlite.h"
#include "terminal.h"
#include "uart0.h"
#include "kernel.h"

//===================
// Helper Functions
//===================

// Print out for hex values of associated fault flag
static void helpMePrint(char *reg, uint32_t someVal)
{
    char str[11];

    intToHex(someVal, (char *)str);
    putsUart0(reg);
    putsUart0(str);
    putsUart0("\r\n");
}

// Helper function to print out stack dump
static void dumpStack(void)
{
    // Treat PSP value as a pointer, that way we can get the 8 registers the cpu dumped on the stack
    uint32_t *psp = (uint32_t *)getPsp();

    // Printing in order of mini pdf     (xPSR, PC, LR, R0-3, R12)
    // Pg 110, top to bottom array index    7    6   5     0-4
    helpMePrint("xPSR ", psp[7]);
    helpMePrint("PC ", psp[6]);
    helpMePrint("LR ", psp[5]);
    helpMePrint("R0 ", psp[0]);
    helpMePrint("R1 ", psp[1]);
    helpMePrint("R2 ", psp[2]);
    helpMePrint("R3 ", psp[3]);
    helpMePrint("R12 ", psp[4]);
}

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

// DONE: code this function
// DONE: add hooks to exception handlers in startup ccs file
void initFaultHandlers(void)
{
    // Enable usage, Bus and MPU faults pg. 173
    NVIC_SYS_HND_CTRL_R |= NVIC_SYS_HND_CTRL_USAGE | NVIC_SYS_HND_CTRL_BUS | NVIC_SYS_HND_CTRL_MEM;
    NVIC_CFG_CTRL_R |= NVIC_CFG_CTRL_DIV0; // For usage fault enable div by zero pg. 168
}

// DONE: If these were written in assembly
//           add a faults.s file, ADDED asm.s, asm.h

// DONE: code this function
void mpuFaultIsr(void)
{
    char str[11];
    uint32_t pid = currentPid();

    putsUart0("MPU fault in thread ");
    intToStr(pid, str);
    putsUart0(str);
    putsUart0("\r\n");

    helpMePrint("PSP ", getPsp());
    helpMePrint("MSP ", getMsp());
    helpMePrint("MFAULT Flags ", NVIC_FAULT_STAT_R & 0xFF); // MPU fault flags Pg 177 states Memory Management Fault Status (MFAULTSTAT), bits 7:0
    helpMePrint("Instruction Address ", ((uint32_t *)getPsp())[6]); // Use PC to point to the address of instruction (where fault occured), this will print twice because instructions asked for it(stackdump prints it too)

    // Data prints garbage if we get a fault on IERR, check that first then print based on check
    if (NVIC_FAULT_STAT_R & NVIC_FAULT_STAT_MMARV) // Read bit 7 to see if MMARV was set during an DERR
    {
        helpMePrint("Offending Data ", NVIC_MM_ADDR_R); // pg. 184 MMADDR
    }
    else
    {
        putsUart0("Offending Data: not valid (IERR fault)\r\n");
    }

    dumpStack();

    // Print indicator
    putsUart0("> ");

    killTask(pid);

    // Clear the MPU fault pending bit and trigger a pendsv ISR call
    NVIC_SYS_HND_CTRL_R &= ~NVIC_SYS_HND_CTRL_MEMP; // pg. 173 bit 13
    NVIC_INT_CTRL_R = NVIC_INT_CTRL_PEND_SV; // pg. 160 bit 28
}

// Done: code this function
void hardFaultIsr(void)
{
    char str[11];
    uint32_t pid = currentPid();

    putsUart0("Hard fault in thread ");
    intToStr(pid, str);
    putsUart0(str);
    putsUart0("\r\n");

    helpMePrint("PSP ", getPsp());
    helpMePrint("MSP ", getMsp());
    helpMePrint("FAULT Flags ", NVIC_FAULT_STAT_R); // We need all fault flags, which will be the whole register pg. 177
    helpMePrint("HFAULT Flags ", NVIC_HFAULT_STAT_R); // Hard fault flags pg. 183
    helpMePrint("Instruction Address ", ((uint32_t *)getPsp())[6]); // Use PC to point to the address of instruction (where fault occured), this will print twice because instructions asked for it(stackdump prints it too)

    dumpStack();

    while(1);
}

// Done: code this function
void busFaultIsr(void)
{
    char str[11];
    uint32_t pid = currentPid();

    putsUart0("Bus fault in thread ");
    intToStr(pid, str);
    putsUart0(str);
    putsUart0("\r\n");

    while(1);
}

// Done: code this function
void usageFaultIsr(void)
{
    char str[11];
    uint32_t pid = currentPid();

    putsUart0("Usage fault in thread ");
    intToStr(pid, str);
    putsUart0(str);
    putsUart0("\r\n");

    while (1);
}

