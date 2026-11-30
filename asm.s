; asm.s
; Author: Angel Vidal

	.thumb
	.text

; Export so linker can connect to calls from other files
	.def getPsp
	.def getMsp
	.def setPsp
	.def setAsp
	.def setTmpl
	.def mpuBarrier
	.def loadTask
	.def yieldSvcCall
	.def sleepSvcCall
	.def lockSvcCall
	.def unlockSvcCall
	.def waitSvcCall
	.def postSvcCall
	.def sysconSvcCall
	.def taskmanSvcCall
	.def sysinfoSvcCall
	.def memSvcCall
	.def setPrioSvcCall
	.def swPush
	.def swPop

; uint32_t getPsp(void)
getPsp:
	MRS R0, PSP
	BX	LR

; uint32_t getMsp(void)
getMsp:
	MRS R0, MSP
	BX	LR

; void setPsp(uint32_t address), set address in R0
setPsp:
	MSR PSP, R0
	BX	LR

; void setAsp(void), here thread mode uses PSP
setAsp:
	MRS R0, CONTROL
	ORR	R0, R0, #2	; ASP = bit 1
	MSR	CONTROL, R0
	ISB				; flush pipeline
	BX LR

; void setTmpl(void), drop to unprivileged (can't be undone from thread mode)
setTmpl:
	MRS R0, CONTROL
	ORR R0, R0, #1	; TMPL = bit 0
	MSR CONTROL, R0
	ISB
	BX	LR

; void mpuBarrier(void), let MPU changes take effect found on pg 127: A DSB is
; required after changing MPU settings, such as at the end of context switch
mpuBarrier:
	DSB
	ISB
	BX	LR

; void loadTask(uint32_t address), set address for R0, set the tmpl bit and branch to R0, which will set the PC to fn add
loadTask:
	MRS R1, CONTROL
	ORR R1, R1, #1
	MSR CONTROL, R1
	ISB
	BX R0

	; void yieldSvcCall(void), called from yield, doorway context switching
yieldSvcCall:
	SVC #0
	BX LR

	; void sleepSvcCall(uint32_t tick), called from sleep, we need to pass a time
sleepSvcCall:
	SVC #1
	BX LR

	; void lockSvcCall(int8_t mutex), called from lock, we need to lock a resource
lockSvcCall:
	SVC # 2
	BX LR

	; void unlockSvcCall(int8_t mutex), called from unlock, we need to unlock a resource
unlockSvcCall:
	SVC # 3
	BX LR

	; void waitSvcCall(int8_t semaphore), called from wait, we need to decrement the semaphore count and handle blocked tasks
waitSvcCall:
	SVC # 4
	BX LR

	; void postSvcCall(int8_t semaphore), called from post, we need to increment the semaphore count and handle blocked tasks by decrementing if
	; queue is greater than 0(someones waiting)
postSvcCall:
	SVC # 5
	BX LR

	; void sysconSvcCall(int8_t subcommand, bool on), svc call for system control/config
sysconSvcCall:
	SVC #6
	BX LR

	; uint32_t taskmanSvcCall(int8_t subcommand, uint32_t pid, char *name), svc call for task management
taskmanSvcCall:
	SVC #7
	BX LR

	; uint8_t sysinfoSvcCall(int8_t subcommand, void *struct1Add, void *struct2Add), svc call to copy data from the tcb to be printed, added second struct for when ipcs is called
	; (struct1: mutex or ps, struct2: semaphore)
sysinfoSvcCall:
	SVC #8
	BX LR

	; void * memSvcCall(int8_t subcommand, uint32_t size_in_bytes), used for free and malloc
memSvcCall:
	SVC #9
	BX LR

	; void setPrioSvcCall(uint32_t pid, uint8_t prio), svc call for changing thread priority, only used in pb4
setPrioSvcCall:
	SVC #10
	BX LR

	; void *swPush(void), store R4-11 to top of psp stack of current task
swPush:
	MRS R0, PSP ; We need to get the current psp address
	SUB R0, R0, #4 ; Go down the stack 4 bytes ( Registers are 4 bytes ea)
	STR R4, [R0] ; Store R4 at current address, repeat until all 8 regsiters are saved
	SUB R0, R0, #4
	STR R5, [R0]
	SUB R0, R0, #4
	STR R6, [R0]
	SUB R0, R0, #4
	STR R7, [R0]
	SUB R0, R0, #4
	STR R8, [R0]
	SUB R0, R0, #4
	STR R9, [R0]
	SUB R0, R0, #4
	STR R10, [R0]
	SUB R0, R0, #4
	STR R11, [R0]
	BX LR

	; void swPop(void *), pop R11-R4 from top of stack restoring the PSP
swPop:
	LDR R11, [R0] ; Pop the register
	ADD R0, R0, #4 ; We popped, move up, repeat until all registers have been popped (restored)
	LDR R10, [R0]
	ADD R0, R0, #4
	LDR R9, [R0]
	ADD R0, R0, #4
	LDR R8, [R0]
	ADD R0, R0, #4
	LDR R7, [R0]
	ADD R0, R0, #4
	LDR R6, [R0]
	ADD R0, R0, #4
	LDR R5, [R0]
	ADD R0, R0, #4
	LDR R4, [R0]
	ADD R0, R0, #4
	MSR PSP, R0 ; Set psp
	BX LR

	.end
