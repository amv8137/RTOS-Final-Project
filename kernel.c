// Student: Angel Vidal
// Kernel functions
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
#include "kernel.h"
#include "faults.h"
#include "asm.h"
#include "uart0.h"

// Needed for pidof
#include "stringlite.h"

//-----------------------------------------------------------------------------
// RTOS Defines and Kernel Variables
//-----------------------------------------------------------------------------

// Cycles for Systick 1ms requirement
#define CYCLES 40000

// mutex
typedef struct _mutex
{
    bool lock;
    uint8_t queueSize;
    uint8_t processQueue[MAX_MUTEX_QUEUE_SIZE];
    uint8_t lockedBy;
} mutex;
mutex mutexes[MAX_MUTEXES];

// semaphore
typedef struct _semaphore
{
    uint8_t count;
    uint8_t queueSize;
    uint8_t processQueue[MAX_SEMAPHORE_QUEUE_SIZE];
} semaphore;
semaphore semaphores[MAX_SEMAPHORES];

// task states
#define STATE_INVALID           0 // no task
#define STATE_READY             1 // can start/resume at any time
#define STATE_DELAYED           3 // awaiting timeout
#define STATE_BLOCKED_SEMAPHORE 4 // blocked by semaphore
#define STATE_BLOCKED_MUTEX     5 // blocked by mutex
#define STATE_KILLED            6 // task has been killed (all memory freed) need to remember stack size so when you kill and bring it back to life

// task
uint8_t taskCurrent = 0;          // index of last dispatched task
uint8_t taskCount = 0;            // total number of valid tasks

// control
bool priorityScheduler = true;    // priority (true) or round-robin (false)
bool priorityInheritance = false; // priority inheritance for mutexes
bool preemption = true;           // preemption (true) or cooperative (false)

// Cpu time variables
uint32_t bufferA[MAX_TASKS] = {0};
uint32_t bufferB[MAX_TASKS] = {0};
uint32_t startTime = 0;
uint32_t timeElapsed = 0;
uint32_t millisecond = 0;
bool currBuff = 0; // 0 == write to bufferA read from bufferB, 1 == write to bufferB, read from bufferA

// tcb
#define NUM_PRIORITIES   8
struct _tcb
{
    uint8_t state;                 // see STATE_ values above
    void *pid;                     // used to uniquely identify thread (add of task fn)
    uint32_t stackSize;            // stack size requested with thread created
    void *sp;                      // current stack pointer
    uint8_t priority;              // 0=highest
    uint8_t currentPriority;       // 0=highest (needed for pi)
    uint32_t ticks;                // ticks until sleep complete
    uint64_t srd;                  // MPU subregion disable bits
    char name[16];                 // name of task used in ps command
    uint8_t mutex;                 // index of the mutex in use or blocking the thread
    uint8_t semaphore;             // index of the semaphore that is blocking the thread
} tcb[MAX_TASKS];

//-----------------------------------------------------------------------------
// Additional Subroutines
//-----------------------------------------------------------------------------

// Get time function
uint32_t getTime(void)
{
    // Calculate time stamp by turning our ms count into ticks, and finding the remaining ticks
    // then adding them together
    uint32_t msTicks = millisecond * CYCLES;
    uint32_t fractTicks = CYCLES - NVIC_ST_CURRENT_R;

    // Check if systick wrapped around but has not been serviced yet, adjust ms value to properly reflect that(pg. 160 bit 26)
    if (NVIC_INT_CTRL_R & NVIC_INT_CTRL_PENDSTSET)
    {
        msTicks += CYCLES; // Add 1 ms
        fractTicks = CYCLES - NVIC_ST_CURRENT_R; // Read current again to match the correct count
    }
    uint32_t timeStamp = msTicks + fractTicks;
    return timeStamp;
}

// Calculate Cpu percentage
uint32_t calcCpu(uint8_t index)
{
    uint32_t ratio = 0;

    // Use the current buffer to determine task usage, 10,000/40,000,000 reduces to 1/4000
    // if currBuff == 1, B is being written to, read from A
    // else currBuff == 0, A is being written to, read from B
    if(currBuff)
    {
        ratio = bufferA[index] / 4000;
    }
    else
    {
        ratio = bufferB[index] / 4000;
    }
    return ratio;
}

// Kill and Pid functions, I seperated these so that when pkill is called it can use these functions as well
// without doing additional service calls
uint32_t killTask(uint32_t pid)
{
    uint8_t i;
    uint8_t j;
    uint8_t m;
    uint32_t killed = 0; // If the user enters the pid of idle, or a bad pid, we can print that to terminal

    for(i = 0; i < MAX_TASKS; i++)
    {
        // Find PID in TCB as long as it isn't invalid, idle or already killed
        if(tcb[i].state != STATE_INVALID && tcb[i].state != STATE_KILLED && !(stringComp(tcb[i].name, "idle")) && (uint32_t)tcb[i].pid == pid)
        {
            // Check if blocked by a mutex
            if(tcb[i].state == STATE_BLOCKED_MUTEX)
            {
                // Remove from list, using tcb[i].mutex to find the correct resource we are blocked by
                for(j = 0; j < mutexes[tcb[i].mutex].queueSize; j++)
                {
                    // Does this match the tcb index of our task?
                    if(mutexes[tcb[i].mutex].processQueue[j] == i)
                    {
                        // Age list, this will remove the task from queue, we need to stop before end of list otherwise we go past our actual queue
                        for(m = j; m < mutexes[tcb[i].mutex].queueSize - 1; m++)
                        {
                            mutexes[tcb[i].mutex].processQueue[m] = mutexes[tcb[i].mutex].processQueue[m + 1];
                        }

                        // Decrement the queue size
                        mutexes[tcb[i].mutex].queueSize--;
                        break;
                    }
                }
            }

            // Check if blocked by a semaphore
            else if(tcb[i].state == STATE_BLOCKED_SEMAPHORE)
            {
                // Remove from list, using tcb[i].semaphore to find the correct resource we are blocked by
                for(j = 0; j < semaphores[tcb[i].semaphore].queueSize; j++)
                {
                    // Does this match the tcb index of our task?
                    if(semaphores[tcb[i].semaphore].processQueue[j] == i)
                    {
                        // Age list, this will remove the task from queue, we need to stop before end of list otherwise we go past our actual queue
                        for(m = j; m < semaphores[tcb[i].semaphore].queueSize - 1; m++)
                        {
                            semaphores[tcb[i].semaphore].processQueue[m] = semaphores[tcb[i].semaphore].processQueue[m + 1];
                        }

                        // Decrement the queue size
                        semaphores[tcb[i].semaphore].queueSize--;
                        break;
                    }
                }
            }

            tcb[i].state = STATE_KILLED; // Change State
            free_to_local((uint32_t)tcb[i].pid); // Free up allocated memory
            tcb[i].srd = createNoSramAccessMask(); // Set SRD bits to no access
            killed = 1; // Kill was successful
        }
    }
    return killed;
}

uint32_t getPid(uint32_t name)
{
    uint32_t pid = 0;
    uint8_t i;

    for(i = 0; i < MAX_TASKS; i++)
    {
        // Make sure we skip invalid tasks, and compare names
        if(!(tcb[i].state == STATE_INVALID) && stringComp( tcb[i].name,(char *)name))
        {
            pid = (uint32_t)tcb[i].pid; // Found it, return value
            break;
        }
    }
    return pid;
}

uint32_t rezTask(uint32_t pid)
{
    uint8_t i;
    uint32_t rezSuccessful = 0;

    // Search for matching pid
    for(i = 0; i < MAX_TASKS; i++)
    {
        if((uint32_t)tcb[i].pid == pid && tcb[i].state == STATE_KILLED)
        {
            // Attempt to malloc using stored tcb stack size, and pid
           void *bottomOfStack = malloc_from_local(tcb[i].stackSize, pid);

           // Check if malloc was succesful and bring task back to life
           if(bottomOfStack != 0)
           {
               tcb[i].state = STATE_READY;
               tcb[i].currentPriority = tcb[i].priority;

               // Calculate top of stack by adding rounded blocks in bytes to stackBase then cast to a pointer
               // we need the top of the stack so that we can right from the top down
               uint32_t *topOfStack = (uint32_t *)((uint32_t)bottomOfStack + (((tcb[i].stackSize + BLOCK_SIZE - 1) / BLOCK_SIZE) * BLOCK_SIZE));

               // Preload the 16 registers, order matters xPSR, PC, LR, R12, R3-0, R11-4
               topOfStack--;
               *topOfStack = 0x01000000; // xPSR, thumb bit enabled
               topOfStack--;
               *topOfStack = pid; // PC, cast function address as a uint32 to store address in PC

               // LR and R12 - R0, these are don't cares
               uint8_t j;
               for(j = 0; j < 14; j++)
               {
                   topOfStack--;
                   *topOfStack = 0x0;
               }
               tcb[i].sp = (void *) topOfStack; // Save current sp after preload

               tcb[i].srd = createNoSramAccessMask(); // Set SRD bits to no access, clearing old SRD bits

               // Set SRD bits based on Allocated space
               addSramAccessWindow(&tcb[i].srd, bottomOfStack, tcb[i].stackSize);

               // Restart was successful
               rezSuccessful = 1;
           }
        }
    }
    return rezSuccessful;
}

// I need this to pass the pid that caused a fault to the fault handler so offending task is marked to be killed
uint32_t currentPid(void)
{
    return (uint32_t)tcb[taskCurrent].pid;
}

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

bool initMutex(uint8_t mutex)
{
    bool ok = (mutex < MAX_MUTEXES);
    if (ok)
    {
        mutexes[mutex].lock = false;
        mutexes[mutex].lockedBy = 0;
    }
    return ok;
}

bool initSemaphore(uint8_t semaphore, uint8_t count)
{
    bool ok = (semaphore < MAX_SEMAPHORES);
    {
        semaphores[semaphore].count = count;
    }
    return ok;
}

// Done: initialize systick for 1ms system timer
void initRtos(void)
{
    uint8_t i;
    // no tasks running
    taskCount = 0;
    // clear out tcb records
    for (i = 0; i < MAX_TASKS; i++)
    {
        tcb[i].state = STATE_INVALID;
        tcb[i].pid = 0;
    }

    // Initialize systick (Pg. 123 + Embedded 1 lab 6)
    NVIC_ST_RELOAD_R = (CYCLES - 1);
    //Clear Current
    NVIC_ST_CURRENT_R = 0x0;
    // Set Control (Pg. 138)
    NVIC_ST_CTRL_R |= NVIC_ST_CTRL_ENABLE | NVIC_ST_CTRL_INTEN | NVIC_ST_CTRL_CLK_SRC;
}

// DONE: Implement prioritization to NUM_PRIORITIES
uint8_t rtosScheduler(void)
{
    // Check if we are set for priority scheduling
    if(priorityScheduler)
    {
        uint8_t i;
        uint8_t j;
        uint8_t highestPrio = 8; // Keep track of highest priority
        static uint8_t prioTask[NUM_PRIORITIES] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF}; // Array to keep track of tasks for round robin within the level

        // Find the highest priority
        for(i = 0; i < MAX_TASKS; i++)
        {
            // If the state is ready, and a higher priority set the new high priority
            if(tcb[i].state == STATE_READY && tcb[i].currentPriority < highestPrio)
            {
                highestPrio = tcb[i].currentPriority;
            }
        }

        // Round robin on this level
        for(j = 0; j < MAX_TASKS; j++)
        {
            // Keep track of which task we are on
            prioTask[highestPrio]++;

            // Keep prioTask in range
            if(prioTask[highestPrio] >= MAX_TASKS)
            {
               prioTask[highestPrio] = 0;
            }

            // Find the next ready task and return it
            if(tcb[prioTask[highestPrio]].state == STATE_READY && tcb[prioTask[highestPrio]].currentPriority == highestPrio)
            {
                return prioTask[highestPrio];
            }
        }
    }
    else
    {
        // Round Robin
        bool ok;
        static uint8_t task = 0xFF;
        ok = false;
        while (!ok)
        {
            task++;
            if (task >= MAX_TASKS)
                task = 0;
            ok = (tcb[task].state == STATE_READY);
        }
        return task;
    }
    return 0; // We should not get here, something went wrong
}

// DONE: modify this function to start the operating system
// by calling scheduler, set srd bits, setting PSP, ASP bit, call fn with fn add in R0
// fn set TMPL bit, and PC <= fn
// said in class that we need void initFaultHandlers(void); here
void startRtos(void)
{
    initFaultHandlers(); // Enable faults
    taskCurrent = rtosScheduler(); // Pick next task
    startTime = getTime(); // Start initial time
    applySramAccessMask(tcb[taskCurrent].srd); // Apply srd bits for current task before we go into unprivileged
    setPsp((uint32_t)tcb[taskCurrent].sp); // Set psp based on current tasks stack pointer
    setAsp(); // Use psp in thread mode
    loadTask((uint32_t)tcb[taskCurrent].pid); // Load function address into R0 and branch to it
}

// DONE:
// add task if room in task list (Done)
// store the thread name (Done)
// allocate stack space and store top of stack in sp (Done)
// pre-load the stack so make it appear that the task has run before (including xPSR) (Done)
// set the srd bits based on the memory allocation (Done)
bool createThread(_fn fn, const char name[], uint8_t priority, uint32_t stackBytes)
{
    bool ok = false;
    uint8_t i = 0;
    bool found = false;

    if (taskCount < MAX_TASKS)
    {
        // make sure fn not already in list (prevent reentrancy)
        while (!found && (i < MAX_TASKS))
        {
            found = (tcb[i++].pid ==  fn);
        }
        if (!found)
        {
            // Attempt to allocate space for task
            void *bottomOfStack = malloc_from_local(stackBytes, (uint32_t)fn);

            // Could we malloc?
            if (bottomOfStack != 0)
            {
                // find first available tcb record
                i = 0;
                while (tcb[i].state != STATE_INVALID) {i++;}
                tcb[i].state = STATE_READY;
                tcb[i].stackSize = stackBytes;
                tcb[i].pid = fn;
                tcb[i].priority = priority; // record base priority, and current if we use pi
                tcb[i].srd = 0; // will not be the case, will adjust with srd functions

                // Fill in thread name
                uint8_t n = 0;
                while(name[n] != '\0' && n < 15) // 15 characters + '\0'
                {
                    tcb[i].name[n] = name[n];
                    n++;
                }
                tcb[i].name[n] = '\0';

                // Recording current priority for pi(inheritance)
                tcb[i].currentPriority = priority;

                // Calculate top of stack by adding rounded blocks in bytes to stackBase then cast to a pointer
                // we need the top of the stack so that we can right from the top down
                uint32_t *topOfStack = (uint32_t *)((uint32_t)bottomOfStack + (((stackBytes + BLOCK_SIZE - 1) / BLOCK_SIZE) * BLOCK_SIZE));

                // Preload the 16 registers, order matters xPSR, PC, LR, R12, R3-0, R11-4
                topOfStack--;
                *topOfStack = 0x01000000; // xPSR, thumb bit enabled
                topOfStack--;
                *topOfStack = (uint32_t)fn; // PC, cast function address as a uint32 to store address in PC

                // LR and R12 - R0, these are don't cares
                uint8_t j;
                for(j = 0; j < 14; j++)
                {
                    topOfStack--;
                    *topOfStack = 0x0;
                }
                tcb[i].sp = (void *) topOfStack; // Save current sp after preload

                // Set SRD bits based on Allocated space
                addSramAccessWindow(&tcb[i].srd, bottomOfStack, stackBytes);

                // increment task count
                taskCount++;
                ok = true;
            }
        }
    }

    return ok;
}

// DONE: modify this function to kill a thread
// DONE: free memory, remove any pending semaphore waiting,
//           unlock any mutexes(<-IGNORE PER PROFESSOR), mark state as killed
void killThread(_fn fn)
{
    // Svc call to kill thread
    taskmanSvcCall(KILL,(uint32_t)fn, 0); // svc #7
}

// DONE: modify this function to restart a thread, including creating a stack
void restartThread(_fn fn)
{
    // Svc call to restart a thread, turn the fn into the pid value by casting it as a uint32_t
    taskmanSvcCall(BACKGROUND, (uint32_t)fn, 0); // svc #7
}

// DONE: modify this function to set a thread priority
void setThreadPriority(_fn fn, uint8_t priority)
{
    // Svc call to set thread priority
    setPrioSvcCall((uint32_t) fn, priority); // svc #10
}

// DONE: modify this function to yield execution back to scheduler using pendsv
void yield(void)
{
    yieldSvcCall(); // svc #0
}

// DONE: modify this function to support 1ms system timer
// execution yielded back to scheduler until time elapses using pendsv
void sleep(uint32_t tick)
{
    sleepSvcCall(tick); // svc #1, pass ticks to be stored in R0 which can be retrieved later from the psp stack
}

// DONE: modify this function to wait a semaphore using pendsv
void wait(int8_t semaphore)
{
    waitSvcCall(semaphore); // svc #4, pass semaphore to R0
}

// DONE: modify this function to signal a semaphore is available using pendsv
void post(int8_t semaphore)
{
    postSvcCall(semaphore); // svc #5
}

// DONE: modify this function to lock a mutex using pendsv
void lock(int8_t mutex)
{
    lockSvcCall(mutex); // svc #2, pass mutex value to R0
}

// DONE: modify this function to unlock a mutex using pendsv
void unlock(int8_t mutex)
{
    unlockSvcCall(mutex); // svc #3, pass mutex value to R0
}

// DONE: modify this function to add support for the system timer
// DONE: in preemptive code, add code to request task switch
void systickIsr(void)
{
    // Traverse the tcb looking for delayed states
    uint8_t i;

    // Increment the millisecond counter
    millisecond++;

    // Flip buffer when 1 second window hit
    if(!(millisecond % 1000))
    {
        // Update elapsed time
        timeElapsed = getTime() - startTime;

        // Record time for current task running before switching buffer
        if(currBuff)
        {
            bufferB[taskCurrent] += timeElapsed;
        }
        else
        {
            bufferA[taskCurrent] += timeElapsed;
        }

        // Toggle buffer switch
        currBuff = !currBuff;

        // Clear buffer from previous window
        for(i = 0; i < MAX_TASKS; i++)
        {
            if(currBuff)
            {
                bufferB[i] = 0;
            }
            else
            {
                bufferA[i] = 0;
            }
        }

        // Get new start time
        startTime = getTime();
    }

    // Update delayed threads tick counter, and wake up when ticks reach 0
    for(i = 0; i < MAX_TASKS; i++)
    {
        if((tcb[i].state == STATE_DELAYED) && (tcb[i].ticks > 0))
        {
            tcb[i].ticks = tcb[i].ticks - 1;
            if (tcb[i].ticks == 0)
            {
                tcb[i].state = STATE_READY;
            }
        }
    }

    // If preempt is on, request a pendsv
    if (preemption)
    {
        // PendSV pending, exception for context switching
        NVIC_INT_CTRL_R = NVIC_INT_CTRL_PEND_SV; // pg. 160 bit 28
    }
}

// DONE: in coop and preemptive, modify this function to add support for task switching
void pendSvIsr(void)
{
    // We need to store current tasks elapsed time here
    timeElapsed = getTime() - startTime;

    // Record time into correct buffer
    if(currBuff)
    {
        bufferB[taskCurrent] += timeElapsed;
    }
    else
    {
        bufferA[taskCurrent] += timeElapsed;
    }

    // Hardware will store exception frame, we need to push R4-R11, and store psp into the tcb
    // the address will be decremented by 32 bytes(8 registers x 4 bytes) in the assembly function
    tcb[taskCurrent].sp = swPush();

    // Call the Scheduler
    taskCurrent = rtosScheduler();

    // Restore SRD bits
    applySramAccessMask(tcb[taskCurrent].srd);

    // Restore PSP, and then pop registers
    swPop(tcb[taskCurrent].sp);

    // Get new start time
    startTime = getTime();
}

// DONE: modify this function to add support for the service call
// DONE: in preemptive code, add code to handle synchronization primitives (mutex/semaphores)
void svCallIsr(void)
{
    // Get PSP (cast as pointer)
    uint32_t *currStack = (uint32_t *)getPsp();

    // We need to grab the SVC #, we can find it by first locating the PC, the 6th index of currStack
    uint32_t svcAdd = currStack[6] - 2; // Get the saved PC value, and go back by 2 bytes to find the SVC instruction
    uint16_t svcNum = *(uint16_t *)svcAdd & 0xff; // Dereference svcAdd and get svc number from the last byte

    // Stores which mutex we are trying to unlock
    uint8_t unlockMe;
    uint8_t i;
    uint8_t j;
    uint8_t n;

    // Store which semaphore we are using
    uint8_t currSema;

    // Store subcommand
    uint8_t subcommand;

    // Pointer to write to our structs that pass data from the tcb (PS and IPCS)
    PS_DATA *psStruct;
    MUTEX_INFO *mutexStruct;
    SEMAPHORE_INFO *semaStruct;

    // Malloc and free variable(s)
    uint32_t pidOrSize;
    void *bottomOfStack; // Address that malloc returns

    // Pkill variable to help see if a pid was found before killing it
    uint32_t pidFound;

    // Set Priority Variables
    uint32_t pid;
    uint8_t prio;

    // Case statement to distinguish which service call was requested
    switch (svcNum)
    {
        case 0: // Yield
            // PendSV pending, exception for context switching
            NVIC_INT_CTRL_R = NVIC_INT_CTRL_PEND_SV; // pg. 160 bit 28
            break;
        case 1: // Sleep
            // Store ticks
            tcb[taskCurrent].ticks = currStack[0]; // R0 contains ticks passed from svc call
            tcb[taskCurrent].state = STATE_DELAYED; // Set state to delayed

            // PendSV pending, exception for context switching
            NVIC_INT_CTRL_R = NVIC_INT_CTRL_PEND_SV; // pg. 160 bit 28
            break;
        case 2: // Lock
            // Store Mutex in TCB
            tcb[taskCurrent].mutex = currStack[0]; // R0 contains mutex

            // Check if mutex is locked, lock it if it isn't or block the task if it is
            if(!mutexes[tcb[taskCurrent].mutex].lock)
            {
                mutexes[tcb[taskCurrent].mutex].lock = true;
                mutexes[tcb[taskCurrent].mutex].lockedBy = taskCurrent;
            }
            else
            {
                // Set state to blocked, add process to queue, increment queue
                tcb[taskCurrent].state = STATE_BLOCKED_MUTEX;
                mutexes[tcb[taskCurrent].mutex].processQueue[mutexes[tcb[taskCurrent].mutex].queueSize] = taskCurrent;
                mutexes[tcb[taskCurrent].mutex].queueSize++;

                // PendSV pending, exception for context switching
                NVIC_INT_CTRL_R = NVIC_INT_CTRL_PEND_SV; // pg. 160 bit 28
            }
            break;
        case 3: // Unlock
            // Grab mutex from stack
            unlockMe = currStack[0]; // R0 contains mutex

            // Check if mutex is locked, and if we are the ones who locked it
            if((mutexes[unlockMe].lock) && (mutexes[unlockMe].lockedBy == taskCurrent))
            {
                // Is there anyone waiting to lock this resource?
               if(mutexes[unlockMe].queueSize > 0)
               {
                   // Change state of next task in the queue, and set the lock to it
                  tcb[mutexes[unlockMe].processQueue[0]].state = STATE_READY;
                  mutexes[unlockMe].lockedBy =  mutexes[unlockMe].processQueue[0];

                  mutexes[unlockMe].queueSize--; // Decrement queueSize to reflect correct queue index

                  // Shift process queue down 1 (age the list)
                 for(i = 0; i < mutexes[unlockMe].queueSize; i++)
                 {
                     mutexes[unlockMe].processQueue[i] = mutexes[unlockMe].processQueue[i + 1];
                 }

                 // PendSV pending, exception for context switching
                 NVIC_INT_CTRL_R = NVIC_INT_CTRL_PEND_SV; // pg. 160 bit 28
               }
               else
               {
                   mutexes[unlockMe].lock = false; // Unlock, no one is waiting
               }
            }
            break;
        case 4: // Wait
            // Store semaphore
            currSema = currStack[0];

            if(semaphores[currSema].count > 0)
            {
                semaphores[currSema].count--; // consume a resource
            }
            else
            {
                // Change state to blocked and record blocking semaphore
                tcb[taskCurrent].state = STATE_BLOCKED_SEMAPHORE;
                tcb[taskCurrent].semaphore = currSema;

                // Add task to queue and increment queue size
                semaphores[currSema].processQueue[semaphores[currSema].queueSize] = taskCurrent;
                semaphores[currSema].queueSize++;

                // PendSV pending, exception for context switching
                NVIC_INT_CTRL_R = NVIC_INT_CTRL_PEND_SV; // pg. 160 bit 28
            }
            break;
        case 5: // Post
            // Store semaphore
            currSema = currStack[0];

            semaphores[currSema].count++; // Produce a resource

            // Is there anyone waiting in queue?
            if(semaphores[currSema].queueSize > 0)
            {
               // Set the state of the next task in Queue to ready
               tcb[semaphores[currSema].processQueue[0]].state = STATE_READY;

               semaphores[currSema].queueSize--; // Decrement queueSize to reflect correct queue index

               // Shift process queue down 1 (age the list)
               for(i = 0; i < semaphores[currSema].queueSize; i++)
               {
                   semaphores[currSema].processQueue[i] = semaphores[currSema].processQueue[i + 1];
               }

               semaphores[currSema].count--; // Consume a resource

               // PendSV pending, exception for context switching
               NVIC_INT_CTRL_R = NVIC_INT_CTRL_PEND_SV; // pg. 160 bit 28
            }
            break;
        case 6: // System control/config
            // Store subcommand value
            subcommand = currStack[0];

            switch(subcommand)
            {
                case REBOOT:
                    NVIC_APINT_R = NVIC_APINT_VECTKEY | NVIC_APINT_SYSRESETREQ; // System reset request
                    break;
                case SCHED:
                    // Check if user requested round robin or priority, adjust accordingly
                    if(currStack[1])
                    {
                        priorityScheduler = true;
                    }
                    else
                    {
                        priorityScheduler = false;
                    }
                    break;
                case  PI:
                    // Turn PI on or off
                    if(currStack[1])
                    {
                        priorityInheritance = true;
                    }
                    else
                    {
                        priorityInheritance = false;
                    }
                    break;
                case PREEMPT:
                    // Turn preemption on or off
                    if(currStack[1])
                    {
                        preemption = true;
                    }
                    else
                    {
                        preemption = false;
                    }
                    break;
            }
            break;
        case 7: // Task Management
            // Store subcommand value
            subcommand = currStack[0];

            switch(subcommand)
            {
                case KILL:
                    // Call kill function by passing pid
                    currStack[0] = killTask(currStack[1]);
                    break;
                case PIDOF:
                    // Set currStack to 0, if no task by the given name was found
                    currStack[0] = getPid(currStack[2]);
                    break;
                case PKILL:
                    // Find pid and kill it, will return 0 if not found
                    pidFound = getPid(currStack[2]);

                    // Returns back 0 if pid was not found
                    currStack[0] = pidFound;

                    // Check if pid is good and returns if task was killed properly
                    if(pidFound)
                    {
                        currStack[0] = killTask(pidFound);
                    }
                    break;
                case BACKGROUND:
                    // A task restart was requested from a pid value being sent (pb pathway)
                    if(currStack[1])
                    {
                        rezTask(currStack[1]);
                    }
                    else // A run in background was requested from shell, this uses a passed name
                    {
                        // Find the pid value
                        pidFound = getPid(currStack[2]);

                        // Returns back 0 if pid was not found
                        currStack[0] = pidFound;

                        // Check if pid is good and returns a non-zero if task was restarted properly
                        if(pidFound)
                        {
                            currStack[0] = rezTask(pidFound);
                        }
                    }
                    break;
            }
            break;
            case 8: // System Info
                // Store subcommand value
                subcommand = currStack[0];

                switch(subcommand)
                {
                    case PS:
                        // Set pointer to struct address passed in
                        psStruct = (void *)currStack[1];
                        j = 0;

                        // Loop through tcb ignoring invalid states
                        for(i = 0; i < MAX_TASKS; i++)
                        {
                            if(tcb[i].state != STATE_INVALID)
                            {
                                // Record Details of task
                                psStruct[j].state = tcb[i].state;
                                psStruct[j].pid = (uint32_t)tcb[i].pid;
                                psStruct[j].currentPriority = tcb[i].currentPriority;
                                psStruct[j].ticks = tcb[i].ticks;

                                // Fill in thread name
                                n = 0;
                                while(tcb[i].name[n] != '\0' && n < 15) // 15 characters + '\0'
                                {
                                    psStruct[j].name[n] = tcb[i].name[n];
                                    n++;
                                }
                                psStruct[j].name[n] = '\0';

                                // Check if blocking resource is a mutex or a semaphore
                                if(tcb[i].state == STATE_BLOCKED_MUTEX)
                                {
                                    psStruct[j].blockedResource = tcb[i].mutex;
                                }
                                else if(tcb[i].state == STATE_BLOCKED_SEMAPHORE)
                                {
                                    psStruct[j].blockedResource = tcb[i].semaphore;
                                }
                                psStruct[j].cpuTime = calcCpu(i); // Pass current index value from the tcb, so that it aligns with the buffer

                                // Keep track of how many tasks are in the array, this prevents gaps when recording tasks
                                j++;
                            }
                        }

                        // Return number of tasks recorded for bookkeeping
                        currStack[0]= j;

                        break;
                    case IPCS:
                        // Set pointers to passed structs, one for mutex one for semaphore
                        mutexStruct = (void *) currStack[1];
                        semaStruct = (void *) currStack[2];

                        // Fill in MUTEX info
                        for(i = 0; i < MAX_MUTEXES; i++)
                        {
                            mutexStruct[i].mutex = i; // I'll use the index value to print the correct mutex name
                            mutexStruct[i].lockedStatus = mutexes[i].lock;

                            if(mutexStruct[i].lockedStatus)
                            {
                                // Fill in lockedBy's thread name
                                n = 0;
                                while(tcb[mutexes[i].lockedBy].name[n] != '\0' && n < 15) // 15 characters + '\0'
                                {
                                    mutexStruct[i].lockedBy[n] = tcb[mutexes[i].lockedBy].name[n];
                                    n++;
                                }

                                mutexStruct[i].lockedBy[n] = '\0';
                            }

                            // Fill queue names that are waiting, if queue size is 0 nothing is printed
                            for(j = 0; j < mutexes[i].queueSize; j++)
                            {
                                // Fill in thread names found in the queue
                                n = 0;
                                while(tcb[mutexes[i].processQueue[j]].name[n] != '\0' && n < 15) // 15 characters + '\0'
                                {
                                    mutexStruct[i].waiting[j][n] = tcb[mutexes[i].processQueue[j]].name[n];
                                    n++;
                                }

                                mutexStruct[i].waiting[j][n] = '\0';
                            }

                            mutexStruct[i].queueSize = mutexes[i].queueSize; // Helps with printing right amount for who is waiting
                        }

                        // Fill in SEMAPHORE info
                        for(i = 0; i < MAX_SEMAPHORES; i++)
                        {
                            semaStruct[i].semaphore = i; // Same as mutex, we'll record the index value here to print correct name
                            semaStruct[i].count = semaphores[i].count;

                            // Fill queue names of waiting tasks, if queue size is 0 nothing is printed
                            for(j = 0; j < semaphores[i].queueSize; j++)
                            {
                                // Fill in thread names found in the queue
                                n = 0;
                                while(tcb[semaphores[i].processQueue[j]].name[n] != '\0' && n < 15) // 15 characters + '\0'
                                {
                                    semaStruct[i].waiting[j][n] = tcb[semaphores[i].processQueue[j]].name[n];
                                    n++;
                                }

                                semaStruct[i].waiting[j][n] = '\0';
                            }

                            semaStruct[i].queueSize = semaphores[i].queueSize; // Helps with printing right amount for who is waiting
                        }
                        break;
                }
                break;
            case 9: // Malloc and Free
                // Store subcommand value
                subcommand = currStack[0];
                pidOrSize = currStack[1];

                switch(subcommand)
                {
                    case MALLOC:
                        // Get address from malloc
                        bottomOfStack = malloc_from_local(pidOrSize, (uint32_t)tcb[taskCurrent].pid);

                        // If address is valid, set access window and apply mask
                        if(bottomOfStack != 0)
                        {
                            addSramAccessWindow(&tcb[taskCurrent].srd, bottomOfStack, pidOrSize);
                            applySramAccessMask(tcb[taskCurrent].srd);
                        }

                        currStack[0] = (uint32_t)bottomOfStack;
                        break;
                    case FREE:
                        free_to_local(pidOrSize);

                        break;
                }
                break;
            case 10: // Set priority
                pid = currStack[0];
                prio = currStack[1];

                for(i = 0; i < MAX_TASKS; i++)
                {
                    if((uint32_t)tcb[i].pid == pid)
                    {
                        tcb[i].currentPriority = prio;
                        break;
                    }
                }
                break;
    }

}
