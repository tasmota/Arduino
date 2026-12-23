/*
 core_esp8266_noniso.c - nonstandard (but usefull) conversion functions

 Copyright (c) 2014 Ivan Grokhotkov. All rights reserved.
 This file is part of the esp8266 core for Arduino environment.

 This library is free software; you can redistribute it and/or
 modify it under the terms of the GNU Lesser General Public
 License as published by the Free Software Foundation; either
 version 2.1 of the License, or (at your option) any later version.

 This library is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 Lesser General Public License for more details.

 You should have received a copy of the GNU Lesser General Public
 License along with this library; if not, write to the Free Software
 Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA

 Modified 03 April 2015 by Markus Sattler

 */

#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include "stdlib_noniso.h"

extern "C" {

char* ltoa(long value, char* result, int base) {
    return itoa((int)value, result, base);
}

char* ultoa(unsigned long value, char* result, int base) {
    return utoa((unsigned int)value, result, base);
}

// Formats the bits of the double with integer math only. This avoids the soft
// float library (compare, divide, multiply), which is slow and costs flash.
// Shifts by one bit on purpose, variable 64 bit shifts need libgcc code in IRAM.
char * dtostrf(double number, signed char width, unsigned char prec, char *s) {
    static constexpr uint64_t one = 1ULL << 60;  // 1.0 as 4.60 fixed point

    union {
        double d;
        uint64_t u;
        uint32_t w[2];
    } bits = { number };
    int exponent = (bits.w[1] >> 20) & 0x7ff;
    // negative numbers, but not -0.0
    bool negative = (bits.w[1] >> 31) && ((bits.w[1] << 1) | bits.w[0]);

    bits.w[1] &= 0xfffff;
    if (exponent == 0x7ff) {
        strcpy(s, bits.u ? "nan" : "inf");
        return s;
    }
    if (exponent) {
        bits.w[1] |= 0x100000;
    } else {
        exponent = 1;
    }

    // number = (integer + fraction) * 10^zeros
    // Add one ulp for the limited precision, 1.005 is stored as 1.00499999999999989
    // Not if it is more than half of the last decimal (10 bits for 3 decimals)
    uint64_t fraction = (bits.u + (exponent + prec * 10 / 3 < 1074)) << 7;
    uint64_t integer = 0;
    int zeros = 0;
    int decimals = prec;
    for (exponent -= 1022; exponent < 0; exponent++) {
        fraction >>= 1;
        // 60 bits are good for 17 decimals, scale small numbers if more are needed
        if ((decimals > 17) && (fraction < one / 10)) {
            fraction *= 10;
            decimals--;
        }
    }
    for (; exponent > 0; exponent--) {
        if (integer >> 63) {
            integer /= 5;  // does not fit in 64 bits, x * 2 = x / 5 * 10
            zeros++;
        } else {
            fraction <<= 1;
            integer = (integer << 1) | (uint32_t)(fraction >> 60);
            fraction &= one - 1;
        }
    }

    // Round half up, so that 1.999 with 2 decimals prints as "2.00"
    // With more than 17 decimals left the rounding is too small for 60 bits
    if (decimals <= 17) {
        uint64_t rounding = one / 2;
        for (int i = decimals; i > 0; i--) {
            rounding = rounding / 10 + 1;
        }
        fraction += rounding;
    }
    integer += (uint32_t)(fraction >> 60);

    char digits[20];
    int count = 0;
    do {
        uint64_t next = integer / 10;
        digits[count++] = '0' + ((uint32_t)integer - (uint32_t)next * 10);
        integer = next;
    } while (integer);

    // Pad unused cells with spaces
    char* out = s;
    for (int fill = width - count - zeros - negative - (prec ? prec + 1 : 0); fill > 0; fill--) {
        *out++ = ' ';
    }
    if (negative) *out++ = '-';
    while (count) *out++ = digits[--count];
    while (zeros--) *out++ = '0';
    if (prec) {
        *out++ = '.';
        for (int i = prec - decimals; i > 0; i--) {
            *out++ = '0';
        }
        do {
            fraction = (fraction & (one - 1)) * 10;
            *out++ = '0' + (uint32_t)(fraction >> 60);
        } while (--decimals);
    }
    *out = 0;
    return s;
}

};
