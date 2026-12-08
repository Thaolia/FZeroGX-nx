#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <switch.h>

static FILE *g_file;
static Mutex g_lock;
static volatile unsigned g_count;

unsigned fzgx_log_count(void)
{
    return g_count;
}

void fzgx_log_open(const char *path)
{
    mutexLock(&g_lock);
    if (!g_file) g_file = fopen(path, "w");
    mutexUnlock(&g_lock);
}

void fzgx_log_close(void)
{
    mutexLock(&g_lock);
    if (g_file) {
        fclose(g_file);
        g_file = NULL;
    }
    mutexUnlock(&g_lock);
}

void fzgx_log(const char *fmt, ...)
{
    char line[1024];   /* the vi line is about 700 characters: at 512 its tail (the flush-block counter) was cut */
    u64 ms = armTicksToNs(armGetSystemTick()) / 1000000u;
    int n = snprintf(line, sizeof line, "[%6llu.%03llu] ", (unsigned long long)(ms / 1000),
                     (unsigned long long)(ms % 1000));
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line + n, sizeof line - (size_t)n - 1, fmt, ap);
    va_end(ap);
    size_t len = strlen(line);
    if (len == 0 || line[len - 1] != '\n') {
        line[len++] = '\n';
        line[len] = 0;
    }
    __atomic_add_fetch(&g_count, 1, __ATOMIC_RELAXED);
    svcOutputDebugString(line, len);
    mutexLock(&g_lock);
    if (g_file) {
        fputs(line, g_file);
        fflush(g_file);
    }
    mutexUnlock(&g_lock);
}
