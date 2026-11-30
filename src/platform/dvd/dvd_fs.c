#include "dvd_fs.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "dvd_port.h"

#define DISC_MAGIC 0xC2339F3Du
#define BOOT_SIZE 0x440u
#define BI2_OFFSET 0x440u
#define APPLOADER_OFFSET 0x2440u
#define FST_MAX (64u << 20)
#define FILE_CACHE 8

dvd_disc g_disc;

/* Folder backend: disc ranges mapped to files, sorted by offset. */
typedef struct region {
    uint64_t off, len;
    char *path;
} region;

static char g_root[512];
static region *g_regions;
static uint32_t g_nregions;
static FILE *g_image; /* image backend */

static struct {
    const char *path;
    FILE *f;
    unsigned stamp;
} g_cache[FILE_CACHE];
static unsigned g_stamp;

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int read_file(const char *path, uint8_t **out, long *size, long max)
{
    FILE *f = fopen(path, "rb");
    if (!f) return FZGX_DVD_E_IO;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return FZGX_DVD_E_IO; }
    long n = ftell(f);
    if (n < 0 || n > max) { fclose(f); return FZGX_DVD_E_FORMAT; }
    rewind(f);
    uint8_t *buf = malloc(n ? (size_t)n : 1);
    if (!buf) { fclose(f); return FZGX_DVD_E_NOMEM; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) { free(buf); return FZGX_DVD_E_IO; }
    *out = buf;
    *size = n;
    return 0;
}

static long file_size(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (long)st.st_size : -1;
}

/* Validates the FST (untrusted disc data) and builds g_disc.entries. */
static int parse_fst(const uint8_t *fst, uint32_t size, uint64_t disc_size)
{
    if (size < 12 || fst[0] != 1) return FZGX_DVD_E_FORMAT;
    uint32_t count = be32(fst + 8);
    if (count == 0 || (uint64_t)count * 12 > size) return FZGX_DVD_E_FORMAT;
    uint32_t strings_off = count * 12;
    g_disc.strings = malloc(size - strings_off + 1);
    g_disc.entries = calloc(count, sizeof *g_disc.entries);
    if (!g_disc.strings || !g_disc.entries) return FZGX_DVD_E_NOMEM;
    memcpy(g_disc.strings, fst + strings_off, size - strings_off);
    g_disc.strings[size - strings_off] = 0;
    uint32_t strings_len = size - strings_off;

    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *e = fst + i * 12;
        fst_entry *d = &g_disc.entries[i];
        d->is_dir = e[0];
        d->a = be32(e + 4);
        d->b = be32(e + 8);
        if (d->is_dir > 1) return FZGX_DVD_E_FORMAT;
        if (i == 0) {
            d->name = "";
            continue;
        }
        uint32_t name_off = be32(e) & 0xFFFFFFu;
        if (name_off >= strings_len) return FZGX_DVD_E_FORMAT;
        d->name = g_disc.strings + name_off;
        if (!d->name[0] || strchr(d->name, '/') || !strcmp(d->name, ".") || !strcmp(d->name, "..")) return FZGX_DVD_E_FORMAT;
        if (d->is_dir) {
            if (d->a >= i || d->b <= i || d->b > count) return FZGX_DVD_E_FORMAT;
        } else if (disc_size && (uint64_t)d->a + d->b > disc_size) {
            return FZGX_DVD_E_FORMAT;
        }
    }
    if (g_disc.entries[0].b != count) return FZGX_DVD_E_FORMAT;
    g_disc.nentries = count;
    return 0;
}

static int check_boot(void)
{
    if (be32(g_disc.boot + 0x1C) != DISC_MAGIC) return FZGX_DVD_E_FORMAT;
    return 0;
}

static int add_region(uint64_t off, uint64_t len, const char *rel)
{
    if (len == 0) return 0;
    region *r = realloc(g_regions, (g_nregions + 1) * sizeof *g_regions);
    if (!r) return FZGX_DVD_E_NOMEM;
    g_regions = r;
    size_t n = strlen(g_root) + 1 + strlen(rel) + 1;
    char *p = malloc(n);
    if (!p) return FZGX_DVD_E_NOMEM;
    snprintf(p, n, "%s/%s", g_root, rel);
    g_regions[g_nregions].off = off;
    g_regions[g_nregions].len = len;
    g_regions[g_nregions].path = p;
    g_nregions++;
    return 0;
}

static int cmp_region(const void *a, const void *b)
{
    const region *x = a, *y = b;
    return x->off < y->off ? -1 : x->off > y->off;
}

/* Sorted list of the files converted to little-endian (le/files.txt, one "files/..." per line). */
static char **g_le;
static char *g_le_text;
static uint32_t g_nle;

static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void load_le_list(void)
{
    char path[600];
    snprintf(path, sizeof path, "%s/le/files.txt", g_root);
    uint8_t *text;
    long size;
    if (read_file(path, &text, &size, 16L << 20) != 0) return;
    g_le_text = realloc(text, (size_t)size + 1);
    if (!g_le_text) {
        free(text);
        return;
    }
    g_le_text[size] = 0;
    for (char *line = strtok(g_le_text, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char **grown = realloc(g_le, (g_nle + 1) * sizeof *g_le);
        if (!grown) break;
        g_le = grown;
        g_le[g_nle++] = line;
    }
    if (g_nle) qsort(g_le, g_nle, sizeof *g_le, cmp_str);
}

static int is_le(const char *rel)
{
    return g_nle && bsearch(&rel, g_le, g_nle, sizeof *g_le, cmp_str) != NULL;
}

/* One region per file, from its full path in the FST. */
static int add_file_regions(void)
{
    char path[1024];
    uint32_t stack_end[64];
    size_t stack_len[64];
    int depth = 0;
    strcpy(path, "files");
    size_t len = strlen(path);
    for (uint32_t i = 1; i < g_disc.nentries; i++) {
        while (depth > 0 && i >= stack_end[depth - 1]) len = stack_len[--depth];
        const fst_entry *e = &g_disc.entries[i];
        size_t nlen = strlen(e->name);
        if (len + 1 + nlen + 1 > sizeof path) return FZGX_DVD_E_FORMAT;
        path[len] = '/';
        memcpy(path + len + 1, e->name, nlen + 1);
        if (e->is_dir) {
            if (depth == 64) return FZGX_DVD_E_FORMAT;
            stack_end[depth] = e->b;
            stack_len[depth++] = len;
            len += 1 + nlen;
            continue;
        }
        int rc;
        if (is_le(path)) {
            char le_rel[1100];
            snprintf(le_rel, sizeof le_rel, "le/%s", path);
            char full[1700];
            snprintf(full, sizeof full, "%s/%s", g_root, le_rel);
            /* A converted file replaces the disc's only if its size is the same: offsets into
             * it come from the FST. */
            if (file_size(full) == (long)e->b) {
                rc = add_region(e->a, e->b, le_rel);
                g_disc.le_count++;
            } else {
                rc = add_region(e->a, e->b, path);
            }
        } else {
            rc = add_region(e->a, e->b, path);
        }
        if (rc) return rc;
        path[len] = 0;
    }
    return 0;
}

static int mount_folder(const char *root)
{
    snprintf(g_root, sizeof g_root, "%s", root);
    char path[600];
    uint8_t *buf;
    long size;
    snprintf(path, sizeof path, "%s/sys/boot.bin", root);
    int rc = read_file(path, &buf, &size, 1 << 20);
    if (rc) return rc;
    if (size < (long)BOOT_SIZE) { free(buf); return FZGX_DVD_E_FORMAT; }
    memcpy(g_disc.boot, buf, BOOT_SIZE);
    free(buf);
    if ((rc = check_boot()) != 0) return rc;

    snprintf(path, sizeof path, "%s/sys/fst.bin", root);
    if ((rc = read_file(path, &buf, &size, FST_MAX)) != 0) return rc;
    rc = parse_fst(buf, (uint32_t)size, 0);
    free(buf);
    if (rc) return rc;

    uint32_t dol_off = be32(g_disc.boot + 0x420), fst_off = be32(g_disc.boot + 0x424);
    struct { uint64_t off; const char *rel; } sys[] = {
        { 0, "sys/boot.bin" }, { BI2_OFFSET, "sys/bi2.bin" }, { APPLOADER_OFFSET, "sys/apploader.img" },
        { dol_off, "sys/main.dol" }, { fst_off, "sys/fst.bin" },
    };
    for (size_t i = 0; i < sizeof sys / sizeof sys[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", root, sys[i].rel);
        long n = file_size(path);
        if (n > 0 && (rc = add_region(sys[i].off, (uint64_t)n, sys[i].rel)) != 0) return rc;
    }
    load_le_list();
    if ((rc = add_file_regions()) != 0) return rc;
    qsort(g_regions, g_nregions, sizeof *g_regions, cmp_region);
    for (uint32_t i = 1; i < g_nregions; i++)
        if (g_regions[i - 1].off + g_regions[i - 1].len > g_regions[i].off) return FZGX_DVD_E_FORMAT;
    return 0;
}

static int mount_image(const char *path)
{
    g_image = fopen(path, "rb");
    if (!g_image) return FZGX_DVD_E_IO;
    if (fseeko(g_image, 0, SEEK_END) != 0) return FZGX_DVD_E_IO;
    uint64_t disc_size = (uint64_t)ftello(g_image);
    if (fseeko(g_image, 0, SEEK_SET) != 0 || fread(g_disc.boot, 1, BOOT_SIZE, g_image) != BOOT_SIZE) return FZGX_DVD_E_FORMAT;
    int rc = check_boot();
    if (rc) return rc;
    uint32_t fst_off = be32(g_disc.boot + 0x424), fst_size = be32(g_disc.boot + 0x428);
    if (fst_size == 0 || fst_size > FST_MAX || (uint64_t)fst_off + fst_size > disc_size) return FZGX_DVD_E_FORMAT;
    uint8_t *fst = malloc(fst_size);
    if (!fst) return FZGX_DVD_E_NOMEM;
    if (fseeko(g_image, fst_off, SEEK_SET) != 0 || fread(fst, 1, fst_size, g_image) != fst_size) {
        free(fst);
        return FZGX_DVD_E_IO;
    }
    rc = parse_fst(fst, fst_size, disc_size);
    free(fst);
    return rc;
}

int dvdfs_mount(const char *path)
{
    dvdfs_unmount();
    struct stat st;
    if (!path || stat(path, &st) != 0) return FZGX_DVD_E_IO;
    int rc = S_ISDIR(st.st_mode) ? mount_folder(path) : mount_image(path);
    if (rc) dvdfs_unmount();
    return rc;
}

void dvdfs_unmount(void)
{
    for (int i = 0; i < FILE_CACHE; i++) {
        if (g_cache[i].f) fclose(g_cache[i].f);
        g_cache[i].f = NULL;
        g_cache[i].path = NULL;
    }
    for (uint32_t i = 0; i < g_nregions; i++) free(g_regions[i].path);
    free(g_regions);
    g_regions = NULL;
    g_nregions = 0;
    free(g_le);
    free(g_le_text);
    g_le = NULL;
    g_le_text = NULL;
    g_nle = 0;
    if (g_image) fclose(g_image);
    g_image = NULL;
    free(g_disc.entries);
    free(g_disc.strings);
    memset(&g_disc, 0, sizeof g_disc);
}

/* --- paths ---------------------------------------------------------------------------------- */

static int name_eq(const char *a, size_t alen, const char *b)
{
    size_t i = 0;
    for (; i < alen && b[i]; i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return 0;
    return i == alen && b[i] == 0;
}

int32_t dvdfs_lookup(const char *path, int32_t cwd)
{
    if (!g_disc.nentries || !path) return -1;
    uint32_t dir = (cwd >= 0 && (uint32_t)cwd < g_disc.nentries && g_disc.entries[cwd].is_dir) ? (uint32_t)cwd : 0;
    if (*path == '/') {
        dir = 0;
        while (*path == '/') path++;
    }
    uint32_t cur = dir;
    while (*path) {
        const char *end = strchr(path, '/');
        size_t len = end ? (size_t)(end - path) : strlen(path);
        if (!g_disc.entries[cur].is_dir) return -1; /* a file used as a directory */
        if (len == 0 || (len == 1 && path[0] == '.')) {
            /* stays */
        } else if (len == 2 && path[0] == '.' && path[1] == '.') {
            cur = cur == 0 ? 0 : g_disc.entries[cur].a;
        } else {
            uint32_t i = cur + 1, found = 0;
            while (i < g_disc.entries[cur].b) {
                const fst_entry *e = &g_disc.entries[i];
                if (name_eq(path, len, e->name)) {
                    found = i;
                    break;
                }
                i = e->is_dir ? e->b : i + 1;
            }
            if (!found) return -1;
            cur = found;
        }
        path += len;
        while (*path == '/') path++;
    }
    return (int32_t)cur;
}

static uint32_t parent_of(uint32_t entry)
{
    if (g_disc.entries[entry].is_dir) return g_disc.entries[entry].a;
    for (uint32_t i = entry; i-- > 0;)
        if (g_disc.entries[i].is_dir && g_disc.entries[i].b > entry) return i;
    return 0;
}

int dvdfs_path_of(int32_t entry, char *out, uint32_t maxlen)
{
    if (entry < 0 || (uint32_t)entry >= g_disc.nentries || !out || maxlen == 0) return 0;
    uint32_t chain[64];
    int n = 0;
    for (uint32_t e = (uint32_t)entry; e != 0; e = parent_of(e)) {
        if (n == 64) return 0;
        chain[n++] = e;
    }
    size_t len = 0;
    if (n == 0) {
        if (maxlen < 2) return 0;
        strcpy(out, "/");
        return 1;
    }
    while (n-- > 0) {
        const char *name = g_disc.entries[chain[n]].name;
        size_t nl = strlen(name);
        if (len + 1 + nl + 1 > maxlen) return 0;
        out[len++] = '/';
        memcpy(out + len, name, nl);
        len += nl;
    }
    out[len] = 0;
    return 1;
}

/* --- reads ---------------------------------------------------------------------------------- */

/* A few open files, least recently used closed first: on the console every open is an IPC. */
static FILE *cached_open(const char *path)
{
    int slot = 0;
    for (int i = 0; i < FILE_CACHE; i++) {
        if (g_cache[i].f && g_cache[i].path == path) {
            g_cache[i].stamp = ++g_stamp;
            return g_cache[i].f;
        }
        if (!g_cache[i].f) {
            if (g_cache[slot].f) slot = i;
        } else if (g_cache[slot].f && g_cache[i].stamp < g_cache[slot].stamp) {
            slot = i;
        }
    }
    if (g_cache[slot].f) fclose(g_cache[slot].f);
    g_cache[slot].f = fopen(path, "rb");
    g_cache[slot].path = g_cache[slot].f ? path : NULL;
    g_cache[slot].stamp = ++g_stamp;
    return g_cache[slot].f;
}

static int read_folder(uint64_t off, uint8_t *dst, uint32_t len)
{
    while (len > 0) {
        /* First region ending after off. */
        uint32_t lo = 0, hi = g_nregions;
        while (lo < hi) {
            uint32_t mid = (lo + hi) / 2;
            if (g_regions[mid].off + g_regions[mid].len <= off) lo = mid + 1;
            else hi = mid;
        }
        if (lo == g_nregions || g_regions[lo].off > off) {
            uint64_t gap = lo == g_nregions ? len : g_regions[lo].off - off;
            uint32_t n = gap < len ? (uint32_t)gap : len;
            memset(dst, 0, n);
            dst += n;
            off += n;
            len -= n;
            continue;
        }
        const region *r = &g_regions[lo];
        uint64_t avail = r->off + r->len - off;
        uint32_t n = avail < len ? (uint32_t)avail : len;
        FILE *f = cached_open(r->path);
        if (!f || fseeko(f, (off_t)(off - r->off), SEEK_SET) != 0 || fread(dst, 1, n, f) != n) return -1;
        dst += n;
        off += n;
        len -= n;
    }
    return 0;
}

int dvdfs_read(uint64_t off, void *dst, uint32_t len)
{
    if (g_image) {
        if (fseeko(g_image, (off_t)off, SEEK_SET) != 0) return -1;
        size_t got = fread(dst, 1, len, g_image);
        if (got < len) {
            if (ferror(g_image)) return -1;
            memset((uint8_t *)dst + got, 0, len - got); /* past the end of the image */
        }
        return 0;
    }
    if (!g_nregions) return -1;
    return read_folder(off, dst, len);
}
