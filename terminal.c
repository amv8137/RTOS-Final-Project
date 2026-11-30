/*
 * terminal.c
 *
 *  Created on: Aug 28, 2026
 *      Author: Angel Vidal
 */

#include "terminal.h"
#include "uart0.h"
#include "kernel.h"
#include "stringlite.h"

//===================
// Subroutines
//===================

// Read a string of text from uart0 into buffer, poll kbhitUart0() and call yield per project desc
void getsUart0(USER_DATA *data)
{
    uint8_t count = 0;
    char c;

    while(1)
    {
        while (!kbhitUart0())
        {
            yield();
        }

        c = getcUart0();

        // Backspace or delete, we need to remove last character
        if ((c == 8 || c == 127) && count > 0)
        {
            count--;
            continue;
        }

        // Line feed or Carriage Return entered, terminate string
        if (c == 10 || c == 13)
        {
            data->buffer[count] = '\0';
            return;
        }

        // What we are looking for (printable characters)
        if (c>=32)
        {
            data->buffer[count] = c;
            count++;
            if (count == MAX_CHARS)
            {
                data->buffer[count] = '\0';
                return;
            }
        }
    }
}

// Revised parsing from embedded I lab, now we create a bool before hand to determine if char is alpha or numeric
static bool isAlpha(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <='Z');
}

static bool isNum(char c)
{
    return (c >= '0' && c <= '9') || c == '.';
}

// Revised my previous parseFields logic to simplify, shrunk alpha/numeric to one check
void parseFields(USER_DATA *data)
{
    uint8_t i = 0;
    bool beforeBuff = true; // Char before buffer[0] is treated as a delimiter
    data->fieldCount = 0;

    while (data->buffer[i] != '\0')
    {
        char c = data->buffer[i];
        // is it alpha or num?
        bool alpha = isAlpha(c);
        bool num = isNum(c);

        if(beforeBuff && (alpha || num))
        {
            if (data->fieldCount < MAX_FIELDS)
            {
                data->fieldPosition[data->fieldCount] = i;
                if (alpha)
                {
                    data ->fieldType[data->fieldCount] = 'a';
                }
                else
                {
                    data ->fieldType[data->fieldCount] =  'n';
                }
                data->fieldCount++;
            }
        }

        if (alpha || num)
        {
            // Don't treat next char like it follows a delimiter
            beforeBuff = false;
        }
        else
        {
            data->buffer[i] = '\0'; // convert delimiter to null
            beforeBuff = true;
        }

        i++;
    }
}

// In these function revisions I checked against if it was out of range, or if it wasn't a number for the integer case and returned 0, otherwise return string
char* getFieldString(USER_DATA *data, uint8_t fieldNumber)
{
    if (fieldNumber >= data->fieldCount)
    {
        return 0;
    }

    return &data->buffer[data->fieldPosition[fieldNumber]];
}

int32_t getFieldInteger(USER_DATA *data, uint8_t fieldNumber)
{
    if (fieldNumber >= data->fieldCount || data->fieldType[fieldNumber] != 'n')
    {
     return 0;
    }

    return stringToInt(&data->buffer[data->fieldPosition[fieldNumber]]);
}

// Revised my isCommand to account for case insensitivity with new string command in stringlite and underflow bug
bool isCommand(USER_DATA *data, const char strCommand[], uint8_t minArguments)
{
    // No fields
    if (data->fieldCount == 0)
    {
        return false;
    }

    // Command not found
    if (!stringComp(&data->buffer[data->fieldPosition[0]], strCommand))
    {
        return false;
    }

    // Not enough arguments to be considered a command
    if ((data->fieldCount - 1) < minArguments)
    {
        return false;
    }

    return true;
}
