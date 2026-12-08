#include "log_rotate.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static void numbered(char *out, size_t size, const char *path, int n) { snprintf(out, size, "%s.%d", path, n); }

static int exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

int fzgx_log_rotate(const char *path, int max_keep, size_t min_bytes)
{
    struct stat st;
    if (stat(path, &st) != 0 || (size_t)st.st_size < min_bytes || max_keep < 1) return 0;
    char from[512], to[512];
    int n = 1;
    while (n <= max_keep) {
        numbered(to, sizeof to, path, n);
        if (!exists(to)) break;
        n++;
    }
    if (n > max_keep) {   /* full: drop the oldest, number the others down, the newest takes the last number */
        numbered(to, sizeof to, path, 1);
        remove(to);
        for (int k = 2; k <= max_keep; k++) {
            numbered(from, sizeof from, path, k);
            numbered(to, sizeof to, path, k - 1);
            if (rename(from, to) != 0) return 0;
        }
        n = max_keep;
    }
    numbered(to, sizeof to, path, n);
    return rename(path, to) == 0 ? n : 0;
}
