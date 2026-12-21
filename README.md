
# Custom Real-Time Operating System (RTOS)

## Overview

This project was developed as part of my Real-Time Operating
Systems course at the University of Texas at Arlington during
the Fall 2026 semester.

The purpose of this project was to develop an RTOS from the
ground up using C and ARM assembly on a TI TM4C123
microcontroller.

## Hardware and Development Environment

- TI Tiva C TM4C123GH6PM
- ARM Cortex-M4
- 40 MHz system clock
- Code Composer Studio (CCS)
- C and ARM Assembly
- Custom break-out board utilizing 7 push-buttons and 4 different colored LEDs
<img src="image0.jpg" alt="Custom RTOS breakout board" width="500">

## Features

- Preemptive and cooperative multitasking
- Priority-based and round-robin scheduling
- Thread creation and management
- Mutexes and semaphores
- Dynamic memory allocation
- Memory Protection Unit (MPU)
- ARM assembly context switching
- Supervisor Call (SVC) handling
- Fault handling
- UART command-line interface

## Scheduler

The RTOS supports both priority-based and round-robin
scheduling. Threads of equal priority are scheduled in a
round-robin manner.

## Memory Management

Dynamic memory allocation is handled through a custom heap
manager. Memory is allocated in 1 KiB blocks and tracked
using an allocation table.

The RTOS uses the Memory Protection Unit to control SRAM
access for individual threads.

## Building the Project

Import the project into Code Composer Studio, build it,
and flash it onto the TM4C123 development board.

## Author

Angel Vidal
University of Texas at Arlington
B.S. in Computer Engineering, December 2026

## Acknowledgments

Special thanks to Dr. Jason Losh at the University of
Texas at Arlington for providing the project framework,
starter code, and instruction that helped make this
project possible.
