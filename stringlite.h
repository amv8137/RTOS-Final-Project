/*
 * stringlite.h
 *
 *  Created on: Aug 30, 2026
 *      Author: Angel Vidal
 */

#ifndef STRINGLITE_H_
#define STRINGLITE_H_

#include <stdint.h>
#include <stdbool.h>

//===================
// Subroutines
//===================

// Case insensitve string compare
bool stringComp(const char *str1, const char *str2);

// String length
uint32_t strlen_(const char *str);

// String into integer
int32_t stringToInt(const char *str);

// Integer into string
void intToStr(uint32_t val, char *buff);

// Integer into hex
void intToHex(uint32_t val, char *buff);

#endif /* STRINGLITE_H_ */
