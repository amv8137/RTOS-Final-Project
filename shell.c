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
#include "shell.h"

// DONE: Add header files here for your strings functions, ...
#include "stringlite.h"
#include "terminal.h"
#include "uart0.h"

// Svc Calls and Kernel
#include "asm.h"
#include "kernel.h"

//===============================
// Commands
//===============================

static void handleReboot(USER_DATA *data)
{
    sysconSvcCall(REBOOT, 0);
}

static void handlePs(USER_DATA *data)
{
    uint8_t numTasks;
    uint8_t i;
    uint32_t kernVal = 0;
    uint32_t totalTaskPercent = 0;

    // Variables to convert data to string
    char pidStr[11];
    char tickStr[11];
    char prioStr[11];
    char wholeStr[11];
    char fractionStr[11];
    char kernWhole[11];
    char kernFraction[11];

    // Array of structs to hold ps data
    PS_DATA psData[MAX_TASKS];

    // Svc Call to get data
    numTasks = sysinfoSvcCall(PS, psData, 0);

    // Loop through to print data
    for(i = 0; i < numTasks; i++)
    {
        intToStr(psData[i].pid, pidStr);
        intToStr(psData[i].ticks, tickStr);
        intToStr(psData[i].currentPriority, prioStr);
        intToStr(psData[i].cpuTime / 100, wholeStr);
        intToStr(psData[i].cpuTime % 100, fractionStr);
        putsUart0("PID: ");
        putsUart0(pidStr);
        putsUart0("| Task Name: ");
        putsUart0(psData[i].name);
        putsUart0("| Sleep Time Remaining: ");
        putsUart0(tickStr);
        putsUart0(" ticks ");

        // Determine blocked resource
        if(psData[i].state == 5)
        {
            // There is only one mutex resource
            putsUart0("| Blocked Resource: Resource 0 ");
        }
        else if(psData[i].state == 4)
        {
            switch(psData[i].blockedResource)
            {
                case keyPressed:
                    putsUart0("| Blocked Resource: keyPressed ");
                break;
                case keyReleased:
                    putsUart0("| Blocked Resource: keyReleased ");
                break;
                case flashReq:
                    putsUart0("| Blocked Resource: flashReq ");
                break;
            }
        }

        putsUart0("| CPU % Time: ");
        putsUart0(wholeStr);
        putsUart0(".");
        putsUart0(fractionStr);

        // Determine state
        switch(psData[i].state)
        {
            case 1:
                putsUart0("| State: Ready ");
            break;
            case 3:
                putsUart0("| State: Delayed ");
            break;
            case 4:
                putsUart0("| State: Blocked by Semaphore ");
            break;
            case 5:
                putsUart0("| State: Blocked by Mutex ");
            break;
            case 6:
                putsUart0("| State: Killed ");
            break;
        }

        putsUart0("| Current Priority: ");
        putsUart0(prioStr);
        putsUart0("\r\n");
    }

    // Calculate kernel cpu % time, then convert it to string
    for(i = 0; i < numTasks; i++)
    {
        totalTaskPercent += psData[i].cpuTime;
    }

    // Subtract total task cpu % time from total percentage to calculate kernel cpu % time
    kernVal = 10000 - totalTaskPercent;

    intToStr(kernVal / 100, kernWhole);
    intToStr(kernVal % 100, kernFraction);

    putsUart0("Kernel CPU % Time: ");
    putsUart0(kernWhole);
    putsUart0(".");
    putsUart0(kernFraction);
    putsUart0("\r\n");
}

static void handleIpcs(USER_DATA *data)
{
    uint8_t i;
    uint8_t j;
    char cntStr[11];

    // Declarations for ipcs structs
    MUTEX_INFO mutexInfo[MAX_MUTEXES];
    SEMAPHORE_INFO semaphoreInfo[MAX_SEMAPHORES];

    // Svc call to get data
    sysinfoSvcCall(IPCS, mutexInfo, semaphoreInfo);

    // Print out MUTEX data
    for(i = 0; i < MAX_MUTEXES; i++)
    {
        // Resource Name
        switch(mutexInfo[i].mutex)
        {
            // More cases can be added if someone wants to add more resources
            case 0: // recource
                putsUart0("Mutex: resource ");
                break;
        }

        // Locked status, lockedBy and waiting tasks
        if(mutexInfo[i].lockedStatus)
        {
            putsUart0("| Resource LOCKED by: ");
            putsUart0(mutexInfo[i].lockedBy);
            putsUart0("| Waiting tasks: ");

            // Print out waiting tasks
            for(j = 0; j < mutexInfo[i].queueSize; j++)
            {
                putsUart0(mutexInfo[i].waiting[j]);
                putsUart0(" ");
            }
        }
        else
        {
            putsUart0("| Resource UNLOCKED ");
        }

        putsUart0("\r\n");
    }

    // Print out SEMAPHORE data
    for(i = 0; i < MAX_SEMAPHORES; i++)
    {
        // Count conversion
        intToStr(semaphoreInfo[i].count, cntStr);

        // Resource name
        switch(semaphoreInfo[i].semaphore)
        {
            // More cases can be added if someone wants to add more resources
            case 0: // keyPressed
                putsUart0("Semaphore: keyPressed ");
                break;
            case 1: // keyReleased
                putsUart0("Semaphore: keyReleased ");
                break;
            case 2: // flashReq
                putsUart0("Semaphore: flashReq ");
                break;
        }

        putsUart0("| Count: ");
        putsUart0(cntStr);

        // If we have someone waiting, print whose waiting
        if(semaphoreInfo[i].queueSize)
        {
            putsUart0("| Waiting tasks: ");

            // Print out waiting tasks
            for(j = 0; j < semaphoreInfo[i].queueSize; j++)
            {
                putsUart0(semaphoreInfo[i].waiting[j]);
                putsUart0(" ");
            }
        }

        putsUart0("\r\n");
    }
}

static void handleKill(USER_DATA *data)
{
    char pidVal[11]; // Store pid as a string to print
    uint32_t pid = (uint32_t) getFieldInteger(data, 1);
    uint32_t wasKilled = taskmanSvcCall(KILL, pid, 0);

    if(wasKilled)
    {
        intToStr(pid, pidVal);
        putsUart0(pidVal);
        putsUart0(" killed\r\n");
    }
    else
    {
        putsUart0("Error:Invalid pid, task is already killed or user attempted to kill idle\r\n");
    }

}

static void handlePkill(USER_DATA *data)
{
    char *name = getFieldString(data,1);
    uint32_t taskKilled = taskmanSvcCall(PKILL, 0, name); // Store if tasked was killed from svc call return

    if(!stringComp(name, "idle"))
    {
        if(taskKilled)
        {
            putsUart0(name);
            putsUart0(" killed\r\n");
        }
        else
        {
            putsUart0("Task Name not found or task has already been killed\r\n");
        }
    }
    else
    {
        putsUart0("WARNING: idle cannot be killed\r\n");
    }
}

static void handlePi(USER_DATA *data)
{
    char *arg = getFieldString(data, 1);

    // Check if user requested on or off, send correct arguments
        if(stringComp(arg, "ON"))
        {
            sysconSvcCall(PI, 1);
            putsUart0("pi on\r\n");
        }
        else if(stringComp(arg, "OFF"))
        {
            sysconSvcCall(PI, 0);
            putsUart0("pi off\r\n");
        }
}

static void handlePreempt(USER_DATA *data)
{
    char *arg = getFieldString(data, 1);

    // Check if user requested on or off, send correct arguments
    if(stringComp(arg, "ON"))
    {
        sysconSvcCall(PREEMPT, 1);
        putsUart0("preempt on\r\n");
    }
    else if(stringComp(arg, "OFF"))
    {
        sysconSvcCall(PREEMPT, 0);
        putsUart0("preempt off\r\n");
    }
}

static void handleSched(USER_DATA *data)
{
    char *arg = getFieldString(data, 1);

    // Check if user requested prio or rr, send correct arguments
    if(stringComp(arg, "PRIO"))
    {
        sysconSvcCall(SCHED, 1);
        putsUart0("sched prio\r\n");
    }
    else if(stringComp(arg, "RR"))
    {
        sysconSvcCall(SCHED, 0);
        putsUart0("sched rr\r\n");
    }
}

static void handlePidof(USER_DATA *data)
{
    char pidVal[11]; // Store pid as a string to print
    char *name = getFieldString(data,1);
    uint32_t pid = taskmanSvcCall(PIDOF, 0, name); // Store pid from svc call return

    if(pid)
    {
        intToStr(pid, pidVal);
        putsUart0("PID: ");
        putsUart0(pidVal);
        putsUart0("\r\n");
    }
    else
    {
        putsUart0("Task Name not found\r\n");
    }
}

// Helper function to print out valid commands
static void handleHelp(USER_DATA *data)
{
    putsUart0("List of commands:\r\n");
    putsUart0("ps                       - task data\r\n");
    putsUart0("ipcs                     - semaphore and mutex usage\r\n");
    putsUart0("kill <PID>               - kill task by pid\r\n");
    putsUart0("pkill <Process_Name>     - kill task by name\r\n");
    putsUart0("reboot                   - restart the processor\r\n");
    putsUart0("pidof <Process_Name>     - return PID of a task\r\n");
    putsUart0("<Process_Name> &         - start task running in the background if not already running\r\n");
    putsUart0("preempt ON|OFF           - turns preemption on or off, default: preemption on\r\n");
    putsUart0("sched PRIO|RR            - selects priority or round-robin scheduling, default: priority scheduling\r\n");
}

static void handleBackground(char *name)
{
    // Use service call to send by name
    uint32_t rezzed = taskmanSvcCall(BACKGROUND, 0, name);

    // Check if task was restarted, wrong name, non killed or non existing tasks will return a 0
    if(rezzed)
    {
        putsUart0(name);
        putsUart0(" running in background\r\n");
    }
    else
    {
        putsUart0(name);
        putsUart0(" could not be restarted\r\n");
    }
}

//===================
// Dispatch Table
//===================


typedef struct
{
    const char *name;
    uint8_t minArguments;
    void (*handler)(USER_DATA *data);
} COMMAND;

// For table we will use static and const, that way it cannot be changed while the program runs
// and remains local to shell

static const COMMAND commandTable[] =
{
     {"reboot", 0, handleReboot},
     {"ps", 0, handlePs},
     {"ipcs", 0, handleIpcs},
     {"kill", 1, handleKill},
     {"pkill", 1, handlePkill},
     {"pi", 1, handlePi},
     {"preempt", 1, handlePreempt},
     {"sched", 1, handleSched},
     {"pidof", 1, handlePidof},
     {"help", 0, handleHelp},
     // add commands here

};

// Auto update amount of command entries for shell to know when to stop looping
#define NUM_COMMANDS (sizeof(commandTable) / sizeof(COMMAND))

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

// DONE: add processing for the shell commands through the UART here
void shell(void)
{
    USER_DATA data;

    while(1)
    {
        putsUart0("> "); // mimic shell style of clean entries on uart
        getsUart0(&data);

        // If '&' detected we strip it and turn a flag on for running in the background
        bool background = false;
        uint8_t i = 0;
        while (data.buffer[i] != '\0')
        {
            if (data.buffer[i] == '&')
            {
                background = true;
                data.buffer[i] = '\0';
                break;
            }
            i++;
        }

        parseFields(&data);

        bool valid = false;

        // Check background flag for '&' pathway from proc name, and make sure that the user entered more than just '&'
        if(background && data.fieldCount >= 1)
        {
            handleBackground(getFieldString(&data,0));
            valid = true;
        }
        else
        {
            uint8_t j;
            // use isCommand to verify that it is and then go into the table to handle said command
            for (j = 0; j < NUM_COMMANDS; j++)
            {
                if (isCommand(&data, commandTable[j].name, commandTable[j].minArguments))
                {
                    commandTable[j].handler(&data);
                    valid = true;
                    break;
                }
            }
        }

        if (!valid)
        {
            putsUart0("Invalid Command \r\n");
        }
    }
}
