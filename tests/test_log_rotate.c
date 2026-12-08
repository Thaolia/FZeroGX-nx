#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "log_rotate.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

static char g_dir[256], g_log[300];

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f) { fputs(text, f); fclose(f); }
}

static int read_first(const char *path, char *out, size_t size)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(out, 1, size - 1, f);
    out[n] = 0;
    fclose(f);
    return 1;
}

static void numbered(char *out, int n) { snprintf(out, 320, "%s.%d", g_log, n); }

static void clean(void)
{
    char p[320];
    remove(g_log);
    for (int n = 1; n <= 12; n++) { numbered(p, n); remove(p); }
}

static void test_basic(void)
{
    clean();
    CHECK(fzgx_log_rotate(g_log, 5, 0) == 0);              /* no file */
    put(g_log, "run A");
    CHECK(fzgx_log_rotate(g_log, 5, 0) == 1);
    put(g_log, "run B");
    CHECK(fzgx_log_rotate(g_log, 5, 0) == 2);
    put(g_log, "run C");
    CHECK(fzgx_log_rotate(g_log, 5, 0) == 3);
    char p[320], text[32];
    CHECK(access(g_log, F_OK) != 0);                       /* the log itself is free for the next run */
    numbered(p, 1); CHECK(read_first(p, text, sizeof text) && !strcmp(text, "run A"));
    numbered(p, 3); CHECK(read_first(p, text, sizeof text) && !strcmp(text, "run C"));
}

static void test_small_and_gap(void)
{
    clean();
    put(g_log, "tiny");
    CHECK(fzgx_log_rotate(g_log, 5, 100) == 0);            /* under min_bytes: left to be overwritten */
    CHECK(access(g_log, F_OK) == 0);
    char p[320];
    numbered(p, 1); put(p, "one");
    numbered(p, 3); put(p, "three");                       /* a hole at 2: the lowest free number is taken */
    put(g_log, "a log that is long enough");
    CHECK(fzgx_log_rotate(g_log, 5, 10) == 2);
}

static void test_full(void)
{
    clean();
    char p[320], text[32], name[16];
    for (int n = 1; n <= 3; n++) { snprintf(name, sizeof name, "old %d", n); numbered(p, n); put(p, name); }
    put(g_log, "newest");
    CHECK(fzgx_log_rotate(g_log, 3, 0) == 3);              /* full: old 1 goes, old 2 and 3 move down, the log is .3 */
    numbered(p, 1); CHECK(read_first(p, text, sizeof text) && !strcmp(text, "old 2"));
    numbered(p, 2); CHECK(read_first(p, text, sizeof text) && !strcmp(text, "old 3"));
    numbered(p, 3); CHECK(read_first(p, text, sizeof text) && !strcmp(text, "newest"));
    numbered(p, 4); CHECK(access(p, F_OK) != 0);
}

int main(void)
{
    snprintf(g_dir, sizeof g_dir, "/tmp/fzgx_logrot_XXXXXX");
    if (!mkdtemp(g_dir)) { puts("mkdtemp failed"); return 1; }
    snprintf(g_log, sizeof g_log, "%s/fzerogx.log", g_dir);
    test_basic();
    test_small_and_gap();
    test_full();
    clean();
    rmdir(g_dir);
    if (g_fail) return 1;
    puts("test_log_rotate: OK");
    return 0;
}
