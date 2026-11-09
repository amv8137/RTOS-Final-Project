// Tasks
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
#include <stdbool.h>
#include "tm4c123gh6pm.h"
#include "gpio.h"
#include "wait.h"
#include "kernel.h"
#include "tasks.h"
#include "mm.h"

// Done: Change ports as needed below for your LEDs
#define BLUE_LED   PORTF,2 // on-board blue LED
#define RED_LED    PORTC,5 // off-board red LED
#define ORANGE_LED PORTC,6 // off-board orange LED
#define YELLOW_LED PORTC,7 // off-board yellow LED
#define GREEN_LED  PORTC,4 // off-board green LED

//-----------------------------------------------------------------------------
// Subroutines
//-----------------------------------------------------------------------------

// Initialize Hardware
// REQUIRED: Add initialization for blue, orange, red, green, and yellow LEDs
//           Add initialization for 6 pushbuttons
void initHw(void)
{
    // Setup LEDs and pushbuttons

    // Enable ports
    enablePort(PORTA);
    enablePort(PORTB);
    enablePort(PORTC);
    enablePort(PORTD);
    enablePort(PORTE);
    enablePort(PORTF);

    // Set up PBs as inputs
    selectPinDigitalInput(PORTA, 2);
    selectPinDigitalInput(PORTA, 6);
    selectPinDigitalInput(PORTA, 7);
    selectPinDigitalInput(PORTB, 3);
    selectPinDigitalInput(PORTD, 2);
    selectPinDigitalInput(PORTD, 6);
    selectPinDigitalInput(PORTE, 3);

    // Set up pullup resistors for PBs
    enablePinPullup(PORTA, 2); // PB5
    enablePinPullup(PORTA, 6); // PB6
    enablePinPullup(PORTA, 7); // PB0
    enablePinPullup(PORTB, 3); // PB3
    enablePinPullup(PORTD, 2); // PB2
    enablePinPullup(PORTD, 6); // PB4
    enablePinPullup(PORTE, 3); // PB1

    // Set up LEDs
    selectPinPushPullOutput(GREEN_LED); // Green Led
    selectPinPushPullOutput(RED_LED); // Red Led
    selectPinPushPullOutput(ORANGE_LED); // Orange Led
    selectPinPushPullOutput(YELLOW_LED); // Yellow Led
    selectPinPushPullOutput(PORTF, 1); // Red Led (on board)
    selectPinPushPullOutput(BLUE_LED); // Blue Led (on board)

    // Power-up flash
    setPinValue(GREEN_LED, 1);
    waitMicrosecond(250000);
    setPinValue(GREEN_LED, 0);
    waitMicrosecond(250000);
}

// REQUIRED: add code to return a value from 0-127 indicating which of 7 PBs are pressed
uint8_t readPbs(void)
{
    // No button pressed by default
    uint8_t whosPressed = 0;

    // Each button corresponds with a bit (n bit = n button)
    if (!(getPinValue(PORTA, 7))) whosPressed |= 0x01; // 0000 0001
    if (!(getPinValue(PORTE, 3))) whosPressed |= 0x02; // 0000 0010
    if (!(getPinValue(PORTD, 2))) whosPressed |= 0x04; // 0000 0100
    if (!(getPinValue(PORTB, 3))) whosPressed |= 0x08; // 0000 1000
    if (!(getPinValue(PORTD, 6))) whosPressed |= 0x10; // 0001 0000
    if (!(getPinValue(PORTA, 2))) whosPressed |= 0x20; // 0010 0000
    if (!(getPinValue(PORTA, 6))) whosPressed |= 0x40; // 0100 0000
    return whosPressed;
}

// one task must be ready at all times or the scheduler will fail
// the idle task is implemented for this purpose
void idle(void)
{
    while(true)
    {
        setPinValue(ORANGE_LED, 1);
        waitMicrosecond(1000);
        setPinValue(ORANGE_LED, 0);
        yield();
    }
}

void flash4Hz(void)
{
    while(true)
    {
        setPinValue(GREEN_LED, !getPinValue(GREEN_LED));
        sleep(125);
    }
}

void oneshot(void)
{
    while(true)
    {
        wait(flashReq);
        setPinValue(YELLOW_LED, 1);
        sleep(1000);
        setPinValue(YELLOW_LED, 0);
    }
}

void partOfLengthyFn(void)
{
    // represent some lengthy operation
    waitMicrosecond(990);
    // give another process a chance to run
    yield();
}

void lengthyFn(void)
{
    uint16_t i;
    uint8_t *mem;
    mem = malloc_from_heap(5000 * sizeof(uint8_t));
    while(true)
    {
        lock(resource);
        for (i = 0; i < 5000; i++)
        {
            partOfLengthyFn();
            mem[i] = i % 256;
        }
        setPinValue(RED_LED, !getPinValue(RED_LED));
        unlock(resource);
    }
}

void readKeys(void)
{
    uint8_t buttons;
    while(true)
    {
        wait(keyReleased);
        buttons = 0;
        while (buttons == 0)
        {
            buttons = readPbs();
            yield();
        }
        post(keyPressed);
        if ((buttons & 1) != 0)
        {
            setPinValue(YELLOW_LED, !getPinValue(YELLOW_LED));
            setPinValue(RED_LED, 1);
        }
        if ((buttons & 2) != 0)
        {
            post(flashReq);
            setPinValue(RED_LED, 0);
        }
        if ((buttons & 4) != 0)
        {
            restartThread(flash4Hz);
        }
        if ((buttons & 8) != 0)
        {
            killThread(flash4Hz);
        }
        if ((buttons & 16) != 0)
        {
            setThreadPriority(lengthyFn, 4);
        }
        yield();
    }
}

void debounce(void)
{
    uint8_t count;
    while(true)
    {
        wait(keyPressed);
        count = 10;
        while (count != 0)
        {
            sleep(10);
            if (readPbs() == 0)
                count--;
            else
                count = 10;
        }
        post(keyReleased);
    }
}

void uncooperative(void)
{
    while(true)
    {
        while (readPbs() == 64)
        {
        }
        yield();
    }
}

void errant(void)
{
    uint32_t* p = (uint32_t*)0x20000000;
    while(true)
    {
        while (readPbs() == 32)
        {
            *p = 0;
        }
        yield();
    }
}

void important(void)
{
    while(true)
    {
        lock(resource);
        setPinValue(BLUE_LED, 1);
        sleep(1000);
        setPinValue(BLUE_LED, 0);
        unlock(resource);
    }
}

// STEP 8 Test
void idle2(void)
{
    while(true)
    {
        setPinValue(YELLOW_LED, 1);
        waitMicrosecond(1000);
        setPinValue(YELLOW_LED, 0);
        yield();
    }
}
