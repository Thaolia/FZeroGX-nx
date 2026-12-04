/*
 * CodeWarrior runtime helpers and MSL functions the game calls by name or by address, outside
 * MWCC. The decomp's own runtime.c and MSL sources are PowerPC assembly or do not compile; these
 * are their documented behaviour on top of the C library (newlib), with the prototypes the game's
 * sources declare.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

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

/* vsprintf, MSL flavour: a NULL %s prints nothing (newlib prints "(null)"). The game relies on it:
 * rob.c's part lookups return NULL for a missing part, then test that the formatted path is just
 * ".skl" or ".mta" to skip the open. Each conversion goes through the C library on its own, so
 * everything else formats as the C library does. */
#define SPEC_MAX 64

static int append_int(char *spec, size_t *n, int v)
{
    int w = snprintf(spec + *n, SPEC_MAX - *n, "%d", v);
    if (w < 0 || (size_t)w >= SPEC_MAX - *n) return 0;
    *n += (size_t)w;
    return 1;
}

int fn_8008077C(char *s, const char *format, va_list arg)
{
    char *out = s;
    const char *p = format;
    while (*p) {
        if (*p != '%') {
            *out++ = *p++;
            continue;
        }
        char spec[SPEC_MAX];
        size_t n = 0;
        spec[n++] = *p++;
        while (*p && strchr("-+ #0", *p) && n < SPEC_MAX - 8) spec[n++] = *p++;
        if (*p == '*') {
            p++;
            if (!append_int(spec, &n, va_arg(arg, int))) return -1;
        } else {
            while (*p >= '0' && *p <= '9' && n < SPEC_MAX - 8) spec[n++] = *p++;
        }
        if (*p == '.') {
            p++;
            if (*p == '*') {
                p++;
                int prec = va_arg(arg, int);
                if (prec >= 0) {
                    spec[n++] = '.';
                    if (!append_int(spec, &n, prec)) return -1;
                }
            } else {
                spec[n++] = '.';
                while (*p >= '0' && *p <= '9' && n < SPEC_MAX - 8) spec[n++] = *p++;
            }
        }
        int longs = 0, size_t_like = 0, is_ld = 0, is_max = 0;
        for (; *p && strchr("hlLjzt", *p) && n < SPEC_MAX - 8; p++) {
            if (*p == 'l') longs++;
            else if (*p == 'z' || *p == 't') size_t_like = 1;
            else if (*p == 'j') is_max = 1;
            else if (*p == 'L') is_ld = 1;
            spec[n++] = *p;
        }
        char conv = *p;
        if (!conv) return -1;
        p++;
        spec[n++] = conv;
        spec[n] = 0;
        int w;
        switch (conv) {
        case 'd': case 'i':
            if (longs >= 2) w = sprintf(out, spec, va_arg(arg, long long));
            else if (longs == 1) w = sprintf(out, spec, va_arg(arg, long));
            else if (size_t_like) w = sprintf(out, spec, va_arg(arg, ptrdiff_t));
            else if (is_max) w = sprintf(out, spec, va_arg(arg, intmax_t));
            else w = sprintf(out, spec, va_arg(arg, int));
            break;
        case 'u': case 'o': case 'x': case 'X':
            if (longs >= 2) w = sprintf(out, spec, va_arg(arg, unsigned long long));
            else if (longs == 1) w = sprintf(out, spec, va_arg(arg, unsigned long));
            else if (size_t_like) w = sprintf(out, spec, va_arg(arg, size_t));
            else if (is_max) w = sprintf(out, spec, va_arg(arg, uintmax_t));
            else w = sprintf(out, spec, va_arg(arg, unsigned int));
            break;
        case 'c':
            w = sprintf(out, spec, va_arg(arg, int));
            break;
        case 's': {
            const void *str = va_arg(arg, const void *);
            if (longs) w = sprintf(out, spec, str);
            else w = sprintf(out, spec, str ? (const char *)str : "");
            break;
        }
        case 'p':
            w = sprintf(out, spec, va_arg(arg, void *));
            break;
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A':
            if (is_ld) w = sprintf(out, spec, va_arg(arg, long double));
            else w = sprintf(out, spec, va_arg(arg, double));
            break;
        case 'n':
            *va_arg(arg, int *) = (int)(out - s);
            w = 0;
            break;
        case '%':
            *out = '%';
            w = 1;
            break;
        default:
            return -1;
        }
        if (w < 0) return -1;
        out += w;
    }
    *out = 0;
    return (int)(out - s);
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
