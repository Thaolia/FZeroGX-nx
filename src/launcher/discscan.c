#include "discscan.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define BOOT_SIZE 0x440
#define DISC_MAGIC 0xC2339F3Du

static const char *const SUPPORTED[] = { "GFZE01", "GFZP01", "GFZJ01" };

int fzgx_parse_boot(const uint8_t *boot, size_t len, char game_id[7], uint8_t *revision)
{
    if (len < BOOT_SIZE) return 0;
    uint32_t magic = ((uint32_t)boot[0x1C] << 24) | ((uint32_t)boot[0x1D] << 16) |
                     ((uint32_t)boot[0x1E] << 8) | boot[0x1F];
    if (magic != DISC_MAGIC) return 0;
    for (size_t i = 0; i < sizeof SUPPORTED / sizeof SUPPORTED[0]; i++) {
        if (!memcmp(boot, SUPPORTED[i], 6)) {
            memcpy(game_id, boot, 6);
            game_id[6] = 0;
            *revision = boot[7];
            return 1;
        }
    }
    return 0;
}

const char *fzgx_region(const char *game_id)
{
    switch (game_id[3]) {
    case 'E': return "USA";
    case 'P': return "EUR";
    case 'J': return "JAP";
    default: return NULL;
    }
}

static int read_boot(const char *path, uint8_t *boot)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(boot, 1, BOOT_SIZE, f);
    fclose(f);
    return n == BOOT_SIZE;
}

static int file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int has_suffix(const char *name, const char *suffix)
{
    size_t n = strlen(name), s = strlen(suffix);
    return n > s && !strcasecmp(name + n - s, suffix);
}

static int add(fzgx_disc *out, int count, int max, fzgx_disc_kind kind, const char *path, const uint8_t *boot)
{
    if (count >= max) return count;
    fzgx_disc *d = &out[count];
    if (!fzgx_parse_boot(boot, BOOT_SIZE, d->game_id, &d->revision)) return count;
    if (strlen(path) >= sizeof d->path) return count;
    d->kind = kind;
    strcpy(d->path, path);
    d->has_le = 0;
    if (kind == FZGX_DISC_FOLDER) {
        char man[FZGX_PATH_MAX + 32];
        snprintf(man, sizeof man, "%s/le/manifest.json", path);
        d->has_le = file_exists(man);
    }
    return count + 1;
}

int fzgx_scan_discs(const char *root, fzgx_disc *out, int max)
{
    int count = 0;
    char path[FZGX_PATH_MAX], file[FZGX_PATH_MAX + 32];
    uint8_t boot[BOOT_SIZE];
    size_t len = strlen(root);
    const char *sep = len && root[len - 1] == '/' ? "" : "/";

    snprintf(path, sizeof path, "%s%sdisc", root, sep);
    DIR *dir = opendir(path);
    if (dir) {
        struct dirent *e;
        while ((e = readdir(dir)) != NULL && count < max) {
            if (e->d_name[0] == '.') continue;
            char folder[FZGX_PATH_MAX];
            if (snprintf(folder, sizeof folder, "%s/%s", path, e->d_name) >= (int)sizeof folder) continue;
            snprintf(file, sizeof file, "%s/sys/boot.bin", folder);
            if (read_boot(file, boot)) count = add(out, count, max, FZGX_DISC_FOLDER, folder, boot);
        }
        closedir(dir);
    }

    dir = opendir(root);
    if (dir) {
        struct dirent *e;
        while ((e = readdir(dir)) != NULL && count < max) {
            if (!has_suffix(e->d_name, ".iso") && !has_suffix(e->d_name, ".gcm")) continue;
            if (snprintf(file, sizeof file, "%s%s%s", root, sep, e->d_name) >= (int)sizeof file) continue;
            if (read_boot(file, boot)) count = add(out, count, max, FZGX_DISC_IMAGE, file, boot);
        }
        closedir(dir);
    }
    return count;
}

/* The SD card's names are case-insensitive, and a root folder ends in the slash the others do not have. */
static int same_dir(const char *a, const char *b)
{
    size_t n = strlen(a), m = strlen(b);
    while (n && a[n - 1] == '/') n--;
    while (m && b[m - 1] == '/') m--;
    return n == m && !strncasecmp(a, b, n);
}

int fzgx_scan_disc_dirs(const char *first, const char *second, fzgx_disc *out, int max)
{
    int count = fzgx_scan_discs(first, out, max);
    if (second && second[0] && !same_dir(first, second)) count += fzgx_scan_discs(second, out + count, max - count);
    return count;
}

int fzgx_program_dir(const char *path, char *dir, size_t size)
{
    const char *slash = path ? strrchr(path, '/') : NULL;
    if (!slash) return 0;
    size_t n = (size_t)(slash - path);
    if (n == 0 || path[n - 1] == ':') n++; /* a root keeps its slash: "sdmc:" alone is not a folder */
    if (n >= size) return 0;
    memcpy(dir, path, n);
    dir[n] = 0;
    return 1;
}
