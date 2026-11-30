/*
 * stringlite.c
 *
 *  Created on: Aug 30, 2026
 *      Author: Angel Vidal
 */

#include "stringlite.h"

//===================
// Subroutines
//===================

// Helper function to make lowercase
static char lowerChar(char c)
{
    if (c >= 'A' && c <= 'Z')
    {
        return c + 32; // shift to lowercase
    }
    return c; // not uppercase
}

bool stringComp(const char *str1, const char *str2)
{
    uint8_t i = 0;

    while (str1[i] != '\0' && str2[i] != '\0')
        {
            // Go through strings until a difference is found
            if (lowerChar(str1[i]) != lowerChar(str2[i]))
            {
                return false;
            }
            i++;
        }

        // Final guard to see if both strings ended with same amount of chars
        return str1[i] == str2[i];
}

// Might need this later on, for nano I just used the null terminator to detect when to stop
uint32_t strlen_(const char *str)
{
    uint32_t length = 0;
    while (*str != '\0') // Iterate until the null terminator is found
    {
        length++;
        str++; // Move to the next character
    }
    return length;
}

// Numeric string -> Integer, our own stripped down a to i, just pulled the while loop
int32_t stringToInt(const char *str)
{
    int32_t result = 0;
    uint8_t i = 0;

    while (str[i] >= '0' && str[i] <= '9')
    {
        result = result * 10 + (str[i] - '0');
        i++;
    }

    return result;
}

// Integer to string, needed for displaying pid value on kill command, only need unsigned
// we'll use 11 bytes to hold a 32 bit value plus the null
// Reference: https://stackoverflow.com/questions/3982320/convert-integer-to-string-without-access-to-libraries
void intToStr(uint32_t val, char *buff)
{
    char num[11];
    uint8_t i = 0;
    uint8_t j = 0;

    // Handle 0 upfront
    if (val == 0)
    {
        buff[0] = '0';
        buff[1] = '\0';
        return;
    }

    // Since we are only doing unsigned ints, we can just get values greater than 0
    // we are filling in num backwards
    while (val > 0)
    {
        num[i++] = (val % 10) + '0';
        val /= 10;
    }

    // Write to buff in reverse to have correct order
    while (i > 0)
    {
        i--;
        buff[j++] = num[i];
    }

    buff[j] = '\0';
}

// Per mini-project we need to provide  value of the PSP, MSP,
// and all fault flags in hex
// Same lookup table method as https://nachtimwald.com/2017/09/24/hex-encode-and-decode-in-c/
void intToHex(uint32_t val, char *buff)
{
    const char hexVals[] = "0123456789ABCDEF";
    int8_t i;

    buff[0] = '0';
    buff[1] = 'x';

    // Filling in from the right a nibble at a time (yum)
    for (i = 7; i >= 0; i--)
    {
        buff[2 + i] = hexVals[val & 0xF]; // Lowest 4 bits
        val >>= 4; // Shift 4 bits down
    }

    buff[10] = '\0';
}
