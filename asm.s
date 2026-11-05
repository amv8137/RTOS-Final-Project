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
	.def svcCall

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

; void loadReg(uint32_t address), set address for R0, set the tmpl bit and branch to R0, which will set the PC to fn add
loadTask
	MRS R1, CONTROL
	ORR R1, R1, #1
	MSR CONTROL, R1
	ISB
	BX R0

	; void svcCall(void), called from yield, doorway context switching
svcCall:
	SVC #0; ; Number does not matter right now
	BX LR;

	.end
