// Student: Angel Vidal
// Kernel functions
// J Losh

//-----------------------------------------------------------------------------
// Hardware Target
//-----------------------------------------------------------------------------

// Target uC:       TM4C123GH6PM
// System Clock:    40 MHz

#ifndef KERNEL_H_
#define KERNEL_H_

//-----------------------------------------------------------------------------
// Device includes, defines, and assembler directives
//-----------------------------------------------------------------------------

#include <stdint.h>
#include <stdbool.h>

//-----------------------------------------------------------------------------
// RTOS Defines and Kernel Variables
//-----------------------------------------------------------------------------

// function pointer
typedef void (*_fn)();

// mutex
#define MAX_MUTEXES 1
#define MAX_MUTEX_QUEUE_SIZE 2
#define resource 0

// semaphore
#define MAX_SEMAPHORES 3
#define MAX_SEMAPHORE_QUEUE_SIZE 2
#define keyPressed 0
#define keyReleased 1
#define flashReq 2

// tasks
#define MAX_TASKS 12

// PS struct
typedef struct
{
    uint8_t state;
    uint32_t pid;
    uint8_t currentPriority;
    uint32_t ticks;
    char name[16];
    uint8_t blockedResource;
    uint32_t cpuTime;
} PS_DATA;

// IPCS Structs (Mutex/Semaphore)
typedef struct
{
    uint8_t mutex;
    bool lockedStatus;
    char lockedBy[16];
    char waiting[MAX_MUTEX_QUEUE_SIZE][16];
    uint8_t queueSize;
} MUTEX_INFO;

typedef struct
{
    uint8_t semaphore;
    uint8_t count;
    char waiting[MAX_SEMAPHORE_QUEUE_SIZE][16];
    uint8_t queueSize;
} SEMAPHORE_INFO;

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

bool initMutex(uint8_t mutex);
bool initSemaphore(uint8_t semaphore, uint8_t count);

void initRtos(void);
void startRtos(void);

bool createThread(_fn fn, const char name[], uint8_t priority, uint32_t stackBytes);
void killThread(_fn fn);
void restartThread(_fn fn);
void setThreadPriority(_fn fn, uint8_t priority);

void yield(void);
void sleep(uint32_t tick);
void wait(int8_t semaphore);
void post(int8_t semaphore);
void lock(int8_t mutex);
void unlock(int8_t mutex);

void systickIsr(void);
void pendSvIsr(void);
void svCallIsr(void);

// Returns current pid
uint32_t currentPid(void);

// Added this to kill a task when mpu fault happens
uint32_t killTask(uint32_t pid);

#endif
