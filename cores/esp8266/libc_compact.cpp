/*
 libc_compact.cpp - size optimized replacements for some newlib functions

 newlib carries two separate copies of the number parser (strtol, strtoul) and
 sets up a FILE structure in each of sprintf, snprintf and vsprintf. The
 versions below share one parser and forward to vsnprintf, which is always
 part of the firmware.

 All public functions are weak. If a sketch uses one of the newlib internal
 variants (e.g. _sprintf_r), the linker takes the newlib object instead of
 reporting multiple definitions.

 This library is free software; you can redistribute it and/or
 modify it under the terms of the GNU Lesser General Public
 License as published by the Free Software Foundation; either
 version 2.1 of the License, or (at your option) any later version.
*/

#include <errno.h>
#include <limits.h>
#include <reent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#define COMPACT_WEAK __attribute__((weak))

// Same semantics as newlib, including "0x" without digits being "no conversion"
static unsigned long parse_number(struct _reent *r, const char *nptr, char **endptr, int base, bool is_signed) {
    const unsigned char *s = (const unsigned char *)nptr;
    unsigned long acc = 0;
    bool any = false;
    bool overflow = false;
    bool neg = false;
    unsigned c;

    if ((unsigned)base > 36 || base == 1) {
        r->_errno = EINVAL;
        return 0;
    }

    do {
        c = *s++;
    } while (c == ' ' || (c >= '\t' && c <= '\r'));

    if (c == '-' || c == '+') {
        neg = (c == '-');
        c = *s++;
    }
    if ((base == 0 || base == 16) && c == '0' && (*s | 0x20) == 'x') {
        c = s[1];
        s += 2;
        base = 16;
    }
    if (base == 0) {
        base = (c == '0') ? 8 : 10;
    }

    unsigned long limit = is_signed ? (unsigned long)LONG_MAX + neg : ULONG_MAX;
    unsigned long cutoff = limit / (unsigned)base;
    unsigned cutlim = limit % (unsigned)base;

    for (;; c = *s++) {
        unsigned digit = c - '0';
        if (digit > 9) {
            digit = (c | 0x20) - 'a';
            if (digit > 25) break;
            digit += 10;
        }
        if (digit >= (unsigned)base) break;
        any = true;
        if (acc > cutoff || (acc == cutoff && digit > cutlim)) {
            overflow = true;
        }
        if (!overflow) {
            acc = acc * base + digit;
        }
    }

    if (endptr) {
        *endptr = (char *)(any ? (const char *)s - 1 : nptr);
    }
    if (overflow) {
        r->_errno = ERANGE;
        return limit;
    }
    return neg ? -acc : acc;
}

extern "C" {

COMPACT_WEAK long _strtol_r(struct _reent *r, const char *__restrict nptr, char **__restrict endptr, int base) {
    return (long)parse_number(r, nptr, endptr, base, true);
}

COMPACT_WEAK long strtol(const char *__restrict nptr, char **__restrict endptr, int base) {
    return (long)parse_number(_REENT, nptr, endptr, base, true);
}

COMPACT_WEAK unsigned long _strtoul_r(struct _reent *r, const char *__restrict nptr, char **__restrict endptr, int base) {
    return parse_number(r, nptr, endptr, base, false);
}

COMPACT_WEAK unsigned long strtoul(const char *__restrict nptr, char **__restrict endptr, int base) {
    return parse_number(_REENT, nptr, endptr, base, false);
}

COMPACT_WEAK int vsprintf(char *__restrict str, const char *__restrict format, va_list ap) {
    return vsnprintf(str, INT_MAX, format, ap);
}

COMPACT_WEAK int sprintf(char *__restrict str, const char *__restrict format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vsnprintf(str, INT_MAX, format, ap);
    va_end(ap);
    return ret;
}

COMPACT_WEAK int snprintf(char *__restrict str, size_t size, const char *__restrict format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vsnprintf(str, size, format, ap);
    va_end(ap);
    return ret;
}

// newlib uses the integer only variants internally (asctime_r, strftime).
// In newlib-nano they are the same functions.
int vsiprintf(char *__restrict, const char *__restrict, va_list) __attribute__((weak, alias("vsprintf")));
int siprintf(char *__restrict, const char *__restrict, ...) __attribute__((weak, alias("sprintf")));
int sniprintf(char *__restrict, size_t, const char *__restrict, ...) __attribute__((weak, alias("snprintf")));

}
