#include "gx_spec_build.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the kinds: which uniform word each key word is, and the bits of it the shader takes as constants ---- */

static const uint32_t TEV_MASK[] = {
#include "gx_tev_spec_mask.inc"
};
static const struct { uint32_t word, mask; } XF_SPEC[] = {
#include "gx_xf_spec_mask.inc"
};
_Static_assert(sizeof TEV_MASK / sizeof TEV_MASK[0] == 96, "gx_tev_spec_mask.inc: 96 words");
_Static_assert(sizeof XF_SPEC / sizeof XF_SPEC[0] == 26, "gx_xf_spec_mask.inc: 26 pairs");

const char *fzgx_spec_kind_name(int kind) { return kind == FZGX_SPEC_TEV ? "tev" : "xf"; }
const char *fzgx_spec_kind_stage(int kind) { return kind == FZGX_SPEC_TEV ? "frag" : "vert"; }
uint32_t fzgx_spec_kind_words(int kind) { return kind == FZGX_SPEC_TEV ? 96 : 26; }

static uint32_t field_word(int kind, uint32_t k) { return kind == FZGX_SPEC_TEV ? k : XF_SPEC[k].word; }
static uint32_t field_mask(int kind, uint32_t k) { return kind == FZGX_SPEC_TEV ? TEV_MASK[k] : XF_SPEC[k].mask; }

/* ---- a growing string ---- */

typedef struct text {
    char *s;
    size_t n, cap;
    bool failed;
} text;

static void text_put(text *t, const char *s, size_t len)
{
    if (t->failed) return;
    if (t->n + len + 1 > t->cap) {
        size_t cap = t->cap ? t->cap : 65536;
        while (cap < t->n + len + 1) cap *= 2;
        char *grown = realloc(t->s, cap);
        if (!grown) {
            t->failed = true;
            return;
        }
        t->s = grown;
        t->cap = cap;
    }
    memcpy(t->s + t->n, s, len);
    t->n += len;
    t->s[t->n] = 0;
}

/* One line of the Python's "\n".join(out): every line but the first is preceded by a newline. */
static void line(text *t, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (len < 0 || (size_t)len >= sizeof buf) {
        t->failed = true;
        return;
    }
    if (t->n) text_put(t, "\n", 1);
    text_put(t, buf, (size_t)len);
}

static void raw_line(text *t, const char *s)
{
    if (t->n) text_put(t, "\n", 1);
    text_put(t, s, strlen(s));
}

/* "#define NAME call(0); call(1); ..." with count calls; fmt has one %u. */
static void unroll(text *t, const char *head, const char *fmt, uint32_t count)
{
    char buf[512];
    size_t n = (size_t)snprintf(buf, sizeof buf, "%s", head);
    for (uint32_t i = 0; i < count && n < sizeof buf; i++) {
        if (i) n += (size_t)snprintf(buf + n, sizeof buf - n, " ");
        if (n < sizeof buf) n += (size_t)snprintf(buf + n, sizeof buf - n, fmt, (unsigned)i);
    }
    if (n >= sizeof buf) {
        t->failed = true;
        return;
    }
    raw_line(t, buf);
}

/* The key's value for a uniform word (0 when the word is not in the key: the callers only ask for words that are). */
static uint32_t xf_value(const uint32_t *key, uint32_t word)
{
    for (uint32_t k = 0; k < 26; k++)
        if (XF_SPEC[k].word == word && XF_SPEC[k].mask) return key[k];
    return 0;
}

static uint32_t umin(uint32_t a, uint32_t b) { return a < b ? a : b; }

char *fzgx_spec_source(int kind, const uint32_t *key, const char *pre, const char *core, const char *main_)
{
    bool tev = kind == FZGX_SPEC_TEV;
    uint32_t words = fzgx_spec_kind_words(kind);
    const char *word_fn = tev ? "tev_word" : "xf_word", *macro = tev ? "TEV_CFG" : "XF_W", *name = fzgx_spec_kind_name(kind);
    text t = { 0 };

    /* the #version line, the variant switches, then the rest of the head */
    const char *nl = strchr(pre, '\n');
    size_t version_len = nl ? (size_t)(nl - pre) : strlen(pre);
    text_put(&t, pre, version_len);
    if (tev && (((key[93] >> 2) & 3) == 1 || ((key[93] >> 2) & 3) == 2)) raw_line(&t, "#define TEV_ZTEX");
    raw_line(&t, nl ? nl + 1 : "");

    raw_line(&t, "// specialised: the key's words are constants, the others still come from the uniforms");
    line(&t, "#undef %s", macro);
    line(&t, "int %s_spec(int i)", name);
    raw_line(&t, "{");
    for (uint32_t k = 0; k < words; k++) {
        uint32_t w = field_word(kind, k), m = field_mask(kind, k);
        if (m == 0) continue;
        if (m == 0xFFFFFFFFu || m == 0x00FFFFFFu) line(&t, "    if (i == %u) return int(%uu);", (unsigned)w, (unsigned)key[k]);
        else if (!tev) line(&t, "    if (i == %u) return int(%uu);", (unsigned)w, (unsigned)(key[k] & m));
        else line(&t, "    if (i == %u) return int((%s(%u) & %uu) | %uu);", (unsigned)w, word_fn, (unsigned)w, (unsigned)~m, (unsigned)(key[k] & m));
    }
    line(&t, "    return int(%s(i));", word_fn);
    raw_line(&t, "}");
    line(&t, "#define %s(i) %s_spec(i)", macro, name);
    if (tev) {
        raw_line(&t, "int tev_key_spec(int i)");
        raw_line(&t, "{");
        for (uint32_t k = 0; k < words; k++) {
            uint32_t m = TEV_MASK[k];
            if (m != 0 && m != 0xFFFFFFFFu && m != 0x00FFFFFFu) line(&t, "    if (i == %u) return int(%uu);", (unsigned)k, (unsigned)(key[k] & m));
        }
        raw_line(&t, "    return int(tev_word(i));");
        raw_line(&t, "}");
        raw_line(&t, "#define TEV_STRUCT(i) tev_key_spec(i)");
        unroll(&t, "#define TEV_RUN_STAGES(n) ", "tev_stage(%u);", ((key[0] >> 10) & 15) + 1);
    } else {
        unroll(&t, "#define XF_RUN_CHANNELS(n) ", "xf_channel(%u);", umin(xf_value(key, 736 + 0x09) & 3, 2));
        unroll(&t, "#define XF_RUN_TEXGENS(n) ", "xf_texgen(%u);", umin(xf_value(key, 736 + 0x3F) & 15, 8));
        unroll(&t, "#define XF_LIGHTS_RGB(cc) ", "xf_light_rgb(cc, %u);", umin(xf_value(key, 825), 8));
        unroll(&t, "#define XF_LIGHTS_A(ac) ", "xf_light_a(ac, %u);", umin(xf_value(key, 825), 8));
    }
    raw_line(&t, core);
    raw_line(&t, main_);
    if (t.failed) {
        free(t.s);
        return NULL;
    }
    return t.s;
}

/* ---- the control-word rewrite (dksh_mesa_schedule.py) ---- */

#define DKSH_MAGIC 0x48534B44u
#define DKSH_COMPUTE 5u
#define DKSH_PROGRAM_HEADER 0x50u
#define DKSH_GROUP 32u   /* one control word and three instructions */

static uint64_t fix_control(uint64_t word)
{
    uint64_t out = word & ~((1ull << 63) - 1);   /* bit 63 is not part of the three entries */
    for (int i = 0; i < 3; i++) {
        uint64_t e = (word >> (21 * i)) & 0x1FFFFFu;
        uint64_t stall = e & 0xF, yld = (e >> 4) & 1, wr = (e >> 5) & 7, rd = (e >> 8) & 7;
        if (stall == 0) {
            stall = 1;
            yld = 0;
        }
        if ((wr != 7 || rd != 7) && stall < 2) stall = 2;
        out |= ((e & ~0x1Full) | stall | (yld << 4)) << (21 * i);
    }
    return out;
}

int fzgx_dksh_fix(uint8_t *data, size_t size, unsigned *visited, unsigned *changed, uint32_t *scratch)
{
    uint32_t hdr[6];
    unsigned seen = 0, fixed = 0;
    uint32_t most = 0;
    if (size < sizeof hdr) return -1;
    memcpy(hdr, data, sizeof hdr);
    uint64_t control_sz = hdr[2], code_sz = hdr[3], programs_off = hdr[4], count = hdr[5];
    if (hdr[0] != DKSH_MAGIC || control_sz + code_sz > size || programs_off + 24 * count > control_sz) return -1;
    for (uint64_t p = 0; p < count; p++) {
        uint32_t prog[6];   /* type, entry, registers, constant buffer offset and size, scratch */
        memcpy(prog, data + programs_off + 24 * p, sizeof prog);
        if (prog[5] > most) most = prog[5];
        uint64_t start = (uint64_t)prog[1] + (prog[0] == DKSH_COMPUTE ? 0 : DKSH_PROGRAM_HEADER), end = code_sz;
        if (prog[4] && start < prog[3] && prog[3] < end) end = prog[3];
        for (uint64_t pos = start; pos + DKSH_GROUP <= end; pos += DKSH_GROUP) {
            uint64_t word, fresh;
            memcpy(&word, data + control_sz + pos, sizeof word);
            fresh = fix_control(word);
            seen++;
            if (fresh != word) {
                memcpy(data + control_sz + pos, &fresh, sizeof fresh);
                fixed++;
            }
        }
    }
    if (visited) *visited = seen;
    if (changed) *changed = fixed;
    if (scratch) *scratch = most;
    return 0;
}

/* ---- modules and packs ---- */

#define PACK_MAGIC 0x53545A46u
#define PACK_VERSION 3u
#define PACK_HEADER 24u

bool fzgx_spec_modules_add(fzgx_spec_modules *s, uint64_t hash, const uint32_t *key, uint32_t words, uint8_t *dksh, uint32_t size)
{
    for (uint32_t i = 0; i < s->n; i++) {
        if (s->m[i].hash == hash) {
            free(dksh);
            return false;
        }
    }
    if (s->n == s->cap) {
        uint32_t cap = s->cap ? s->cap * 2 : 64;
        fzgx_spec_module *grown = realloc(s->m, (size_t)cap * sizeof *grown);
        if (!grown) {
            free(dksh);
            return false;
        }
        s->m = grown;
        s->cap = cap;
    }
    fzgx_spec_module *m = &s->m[s->n++];
    memset(m, 0, sizeof *m);
    m->hash = hash;
    memcpy(m->key, key, 4u * words);
    m->dksh = dksh;
    m->size = size;
    return true;
}

void fzgx_spec_modules_free(fzgx_spec_modules *s)
{
    for (uint32_t i = 0; i < s->n; i++) free(s->m[i].dksh);
    free(s->m);
    memset(s, 0, sizeof *s);
}

static FILE *open_pack(const char *path, uint32_t words, uint64_t *stamp, uint32_t *count, long *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint32_t hdr[4];
    uint64_t st;
    if (fread(hdr, 1, sizeof hdr, f) != sizeof hdr || fread(&st, 1, sizeof st, f) != sizeof st || hdr[0] != PACK_MAGIC ||
        hdr[1] != PACK_VERSION || hdr[3] != words || fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long total = ftell(f);
    uint64_t stride = 16 + 4ull * words;
    if (total < 0 || PACK_HEADER + (uint64_t)hdr[2] * stride > (uint64_t)total) {
        fclose(f);
        return NULL;
    }
    *stamp = st;
    *count = hdr[2];
    if (size) *size = total;
    return f;
}

bool fzgx_spec_pack_header(const char *path, uint32_t words, uint64_t *stamp, uint32_t *count)
{
    FILE *f = open_pack(path, words, stamp, count, NULL);
    if (!f) return false;
    fclose(f);
    return true;
}

bool fzgx_spec_pack_has(const char *path, uint32_t words, uint64_t hash)
{
    uint64_t stamp, h;
    uint32_t count;
    FILE *f = open_pack(path, words, &stamp, &count, NULL);
    if (!f) return false;
    long stride = 16 + 4l * (long)words;
    uint32_t lo = 0, hi = count;
    bool found = false;
    while (lo < hi) {   /* the entries are sorted by hash: a handful of seeks */
        uint32_t mid = lo + (hi - lo) / 2;
        if (fseek(f, (long)PACK_HEADER + (long)mid * stride, SEEK_SET) != 0 || fread(&h, 1, sizeof h, f) != sizeof h) break;
        if (h == hash) {
            found = true;
            break;
        }
        if (h < hash) lo = mid + 1;
        else hi = mid;
    }
    fclose(f);
    return found;
}

uint32_t fzgx_spec_pack_load(const char *path, uint32_t words, uint64_t stamp, fzgx_spec_modules *s)
{
    uint64_t st;
    uint32_t count, added = 0;
    long total;
    FILE *f = open_pack(path, words, &st, &count, &total);
    if (!f) return 0;
    size_t stride = 16 + 4u * (size_t)words;
    uint8_t *table = st == stamp ? malloc(count ? count * stride : 1) : NULL;
    bool whole = table && fseek(f, PACK_HEADER, SEEK_SET) == 0 && fread(table, 1, count * stride, f) == count * stride;
    /* a pack with one module out of the file was cut short while it was written or copied: none of it is trusted */
    for (uint32_t i = 0; whole && i < count; i++) {
        uint32_t loc[2];
        memcpy(loc, table + i * stride + 8, sizeof loc);
        whole = (uint64_t)loc[0] + loc[1] <= (uint64_t)total && loc[1] >= 24;
    }
    if (whole) {
        for (uint32_t i = 0; i < count; i++) {
            uint64_t hash;
            uint32_t loc[2], key[FZGX_SPEC_MAX_WORDS];
            memcpy(&hash, table + i * stride, sizeof hash);
            memcpy(loc, table + i * stride + 8, sizeof loc);
            memcpy(key, table + i * stride + 16, 4u * words);
            uint8_t *dksh = malloc(loc[1]);
            if (!dksh) break;
            if (fseek(f, (long)loc[0], SEEK_SET) != 0 || fread(dksh, 1, loc[1], f) != loc[1]) {
                free(dksh);
                continue;
            }
            if (fzgx_spec_modules_add(s, hash, key, words, dksh, loc[1])) added++;
        }
    }
    free(table);
    fclose(f);
    return added;
}

static int by_hash(const void *a, const void *b)
{
    uint64_t x = ((const fzgx_spec_module *)a)->hash, y = ((const fzgx_spec_module *)b)->hash;
    return x < y ? -1 : x > y;
}

int fzgx_spec_pack_write(const char *path, uint32_t words, uint64_t stamp, fzgx_spec_modules *s)
{
    char tmp[256];
    if ((size_t)snprintf(tmp, sizeof tmp, "%s.tmp", path) >= sizeof tmp) return -1;
    if (s->n) qsort(s->m, s->n, sizeof *s->m, by_hash);
    FILE *f = fopen(tmp, "wb");
    if (!f) return -1;
    uint32_t hdr[4] = { PACK_MAGIC, PACK_VERSION, s->n, words };
    bool ok = fwrite(hdr, 1, sizeof hdr, f) == sizeof hdr && fwrite(&stamp, 1, sizeof stamp, f) == sizeof stamp;
    uint64_t off = PACK_HEADER + (uint64_t)s->n * (16 + 4ull * words);
    for (uint32_t i = 0; ok && i < s->n; i++) {
        uint32_t loc[2] = { (uint32_t)off, s->m[i].size };
        ok = off <= 0xFFFFFFFFu && fwrite(&s->m[i].hash, 1, 8, f) == 8 && fwrite(loc, 1, sizeof loc, f) == sizeof loc &&
             fwrite(s->m[i].key, 4, words, f) == words;
        off += s->m[i].size;
    }
    for (uint32_t i = 0; ok && i < s->n; i++) ok = fwrite(s->m[i].dksh, 1, s->m[i].size, f) == s->m[i].size;
    ok = fclose(f) == 0 && ok;
    if (!ok) {
        remove(tmp);
        return -1;
    }
    remove(path);   /* a rename onto an existing file fails on the console's FAT */
    return rename(tmp, path) == 0 ? 0 : -1;
}

/* ---- keys files ---- */

uint32_t fzgx_spec_keys_read(const char *path, uint32_t words, uint64_t **hashes, uint32_t **keys)
{
    *hashes = NULL;
    *keys = NULL;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t size = 16 + 9 * (size_t)words + 8;
    char *text_line = malloc(size);
    uint32_t n = 0, cap = 0;
    while (text_line && fgets(text_line, (int)size, f)) {
        bool whole = strchr(text_line, '\n') != NULL || feof(f);
        if (!whole) {   /* longer than any key: skip the rest of it */
            while (fgets(text_line, (int)size, f) && !strchr(text_line, '\n')) {}
            continue;
        }
        uint32_t key[FZGX_SPEC_MAX_WORDS];
        char *p = text_line, *end;
        bool good = strspn(p, "0123456789abcdef") == 16 && p[16] == ' ';
        uint64_t hash = good ? strtoull(p, &end, 16) : 0;
        p += 16;
        uint32_t got = 0;
        while (good && *p == ' ') {
            p++;
            size_t digits = strspn(p, "0123456789abcdef");
            if (digits < 1 || digits > 8 || got == words) {
                good = false;
                break;
            }
            key[got++] = (uint32_t)strtoul(p, &end, 16);
            p += digits;
        }
        if (!good || got != words || (*p != '\n' && *p != '\r' && *p != 0)) continue;
        bool dup = false;
        for (uint32_t i = 0; i < n && !dup; i++) dup = (*hashes)[i] == hash;
        if (dup) continue;
        if (n == cap) {
            uint32_t grown = cap ? cap * 2 : 64;
            uint64_t *h = realloc(*hashes, (size_t)grown * sizeof *h);
            if (h) *hashes = h;
            uint32_t *k = realloc(*keys, (size_t)grown * words * sizeof *k);
            if (k) *keys = k;
            if (!h || !k) break;
            cap = grown;
        }
        (*hashes)[n] = hash;
        memcpy(*keys + (size_t)n * words, key, 4u * words);
        n++;
    }
    free(text_line);
    fclose(f);
    return n;
}
