/*
 * asm.h
 *
 *  Created on: Sep 24, 2026
 *      Author: Angel Vidal
 */

#ifndef ASM_H_
#define ASM_H_

#include <stdint.h>
#include <stdbool.h>

// Subcommands, used by shell and kernel
// Svc #6
#define REBOOT 0
#define SCHED 1
#define PI 2
#define PREEMPT 3

// Svc #7
#define KILL 0
#define PIDOF 1
#define PKILL 2
#define BACKGROUND 3

// Svc #8
#define PS 0
#define IPCS 1

// Svc# 9 (memory)
#define MALLOC 0
#define FREE 1

// Stack Pointer Access
uint32_t getPsp(void);
uint32_t getMsp(void);
void setPsp(uint32_t address);

// CONTROL reg
void setAsp(void); // this thread mode uses PSP
void setTmpl(void); // this thread mode is unprivileged

// Barrier required by ARM after changing MPU Settings
void mpuBarrier(void);

// Tasks
void loadTask(uint32_t address);

// Service Calls
void yieldSvcCall(void);
void sleepSvcCall(uint32_t tick);
void lockSvcCall(int8_t mutex);
void unlockSvcCall(int8_t mutex);
void waitSvcCall(int8_t semaphore);
void postSvcCall(int8_t semaphore);
void sysconSvcCall(int8_t subcommand, bool on); // Sub commands are: reboot, sched, pi, preempt
uint32_t taskmanSvcCall(int8_t subcommand, uint32_t pid, char *name); // Sub commands are: kill, pidof, pkill, run in background
uint8_t sysinfoSvcCall(int8_t subcommand, void *struct1Add, void *struct2Add); // Sub commands are: ps, ipcs (returns how many tasks we recorded for ps)
void * memSvcCall(int8_t subcommand, uint32_t size_in_bytes); // Subcommands are: malloc and free
void setPrioSvcCall(uint32_t pid, uint8_t prio); // Handle changing a tasks priority (currently only used with pb4)

// pendSv assembly functions
void *swPush(void); // Push R4-R11 (store)
void swPop(void *); // Pop R4-R11 (restore)
#endif /* ASM_H_ */
