/*
 * CodeWarrior runtime helpers and MSL functions the game calls by name or by address, outside
 * MWCC. The decomp's own runtime.c and MSL sources are PowerPC assembly or do not compile; these
 * are their documented behaviour on top of the C library (newlib), with the prototypes the game's
 * sources declare.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

uint32_t __cvt_fp2unsigned(double x);
int64_t __div2i(int64_t a, int64_t b);
uint64_t __shl2i(uint32_t hi, uint32_t lo, int32_t n);
double fn_80079D74(int64_t x);
int fn_8008077C(char *s, const char *format, va_list arg);
double fn_80083E84(const unsigned char *text);
int fn_8007F48C(void *dst, unsigned long size, unsigned long count, FILE *file);

/* Floating point to unsigned, saturating: negative and NaN give 0, 2^32 and above all ones. The
 * argument is a double, as the PowerPC passes every float argument (the decomp declares f64). */
uint32_t __cvt_fp2unsigned(double x)
{
    if (!(x > 0.0)) return 0;
    if (x >= 4294967296.0) return 0xFFFFFFFFu;
    return (uint32_t)x;
}

/* 64-bit signed division (truncating), as C does it. */
int64_t __div2i(int64_t a, int64_t b)
{
    if (b == 0) return 0; /* the PowerPC divide gives an undefined result; never trap */
    if (a == INT64_MIN && b == -1) return INT64_MIN;
    return a / b;
}

/* 64-bit shift left of hi:lo; shifts of 64 or more give 0. */
uint64_t __shl2i(uint32_t hi, uint32_t lo, int32_t n)
{
    uint64_t v = ((uint64_t)hi << 32) | lo;
    return (n < 0 || n >= 64) ? 0 : v << n;
}

/* __cvt_sll_dbl: signed 64-bit integer to double. */
double fn_80079D74(int64_t x)
{
    return (double)x;
}

/* vsprintf */
int fn_8008077C(char *s, const char *format, va_list arg)
{
    return vsprintf(s, format, arg);
}

/* atof */
double fn_80083E84(const unsigned char *text)
{
    return strtod((const char *)text, NULL);
}

/* fread, on a FILE the C library opened (the game's fopen is newlib's). */
int fn_8007F48C(void *dst, unsigned long size, unsigned long count, FILE *file)
{
    return (int)fread(dst, size, count, file);
}
