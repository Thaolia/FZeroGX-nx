#define _POSIX_C_SOURCE 200809L
#include "gx_fifo.h"

/* The decomp's declarations of the same functions: a mismatch with gx_fifo.h fails the build. */
#include <dolphin/gx_wgpipe.h>

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define INITIAL_CAPACITY (256u * 1024u)

static uint8_t *g_buf;
static size_t g_len, g_cap;
static int g_overflow;
static uint8_t *g_list;
static size_t g_list_len, g_list_cap;
static int g_list_overflow;

static uint8_t *reserve(size_t n)
{
    if (g_list) {
        if (n > g_list_cap - g_list_len) {
            g_list_overflow = 1;
            return NULL;
        }
        uint8_t *p = g_list + g_list_len;
        g_list_len += n;
        return p;
    }
    if (g_len + n > g_cap) {
        size_t cap = g_cap ? g_cap : INITIAL_CAPACITY;
        while (cap < g_len + n) cap *= 2;
        uint8_t *grown = realloc(g_buf, cap);
        if (!grown) {
            g_overflow = 1;
            return NULL;
        }
        g_buf = grown;
        g_cap = cap;
    }
    uint8_t *p = g_buf + g_len;
    g_len += n;
    return p;
}

/* The recogniser of a display list call (see gx_fifo.h): a 0x40 byte was written, then an address mapped, then the same address written,
 * and the next word is the size. Any other write, in between or after, drops it. */
#define DL_INLINE_MAX 16384u
#define DL_COPY_ALL_MAX (1u << 20)
static size_t g_inline_max = DL_INLINE_MAX;

void fzgx_gx_fifo_copy_all(int on) { g_inline_max = on ? DL_COPY_ALL_MAX : DL_INLINE_MAX; }

/* The records of the lists left as calls, written by the game thread and read by the decoder in the same order. */
#define DL_REF_RING 64u
#define DL_REF_BLOCKS 64u
#define DL_REF_MAX (1u << 20)
#define DL_REPORTS 8u
typedef struct dl_ref {
    uint32_t address, size, block;       /* block: the bytes each hash covers */
    unsigned nblocks;
    double t_ms;                         /* when the game made the call */
    uint64_t h[DL_REF_BLOCKS];
} dl_ref;
static dl_ref g_refs[DL_REF_RING];
static unsigned g_ref_head, g_ref_tail;  /* head: next record the game writes; tail: next the decoder may match */
static fzgx_gx_fifo_resolver g_resolver;
static unsigned g_chk_checked, g_chk_changed, g_chk_unmatched, g_chk_dropped;
static pthread_mutex_t g_report_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_reports[DL_REPORTS][240];
static unsigned g_nreports;

void fzgx_gx_fifo_set_resolver(fzgx_gx_fifo_resolver resolver) { g_resolver = resolver; }

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

static uint32_t block_bytes(uint32_t size)
{
    uint32_t b = (size + DL_REF_BLOCKS - 1) / DL_REF_BLOCKS;
    if (b < 1024) b = 1024;
    return (b + 7u) & ~7u;
}

static uint64_t hash_bytes(const uint8_t *p, size_t n)
{
    uint64_t h = 1469598103934665603ull;
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        uint64_t w;
        memcpy(&w, p + i, sizeof w);
        h = (h ^ w) * 1099511628211ull;
        h ^= h >> 29;
    }
    for (; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

static unsigned fingerprint(uint64_t *h, uint32_t block, const uint8_t *p, uint32_t size)
{
    unsigned n = 0;
    for (uint32_t off = 0; off < size; off += block) {
        uint32_t len = size - off < block ? size - off : block;
        h[n++] = hash_bytes(p + off, len);
    }
    return n;
}

/* Game thread: a list left as a call whose memory the resolver gives is fingerprinted. */
static void record_ref(uint32_t address, uint32_t size)
{
    if (!g_resolver || !size || size > DL_REF_MAX) return;
    const uint8_t *p = g_resolver(address, size);
    if (!p) return;
    unsigned head = __atomic_load_n(&g_ref_head, __ATOMIC_RELAXED);
    if (head - __atomic_load_n(&g_ref_tail, __ATOMIC_ACQUIRE) >= DL_REF_RING) {
        __atomic_add_fetch(&g_chk_dropped, 1, __ATOMIC_RELAXED);
        return;
    }
    dl_ref *r = &g_refs[head % DL_REF_RING];
    r->address = address;
    r->size = size;
    r->block = block_bytes(size);
    r->t_ms = now_ms();
    r->nblocks = fingerprint(r->h, r->block, p, size);
    __atomic_store_n(&g_ref_head, head + 1, __ATOMIC_RELEASE);
}

/* The decoder's thread: the call the decoder reached is the oldest record with its address and size; the records before it belong to calls
 * that were never decoded and are dropped. */
void fzgx_gx_dl_check(void *user, uint32_t address, uint32_t size, const uint8_t *list)
{
    (void)user;
    unsigned tail = __atomic_load_n(&g_ref_tail, __ATOMIC_RELAXED);
    unsigned head = __atomic_load_n(&g_ref_head, __ATOMIC_ACQUIRE);
    unsigned at = tail;
    while (at != head && !(g_refs[at % DL_REF_RING].address == address && g_refs[at % DL_REF_RING].size == size)) at++;
    if (at == head || !list) {
        __atomic_add_fetch(&g_chk_unmatched, 1, __ATOMIC_RELAXED);
        return;
    }
    const dl_ref *r = &g_refs[at % DL_REF_RING];
    uint64_t now_h[DL_REF_BLOCKS];
    unsigned n = fingerprint(now_h, r->block, list, size);
    unsigned changed = 0, first = 0, last = 0;
    for (unsigned i = 0; i < n && i < r->nblocks; i++) {
        if (now_h[i] != r->h[i]) {
            if (!changed) first = i;
            last = i;
            changed++;
        }
    }
    double age = now_ms() - r->t_ms;
    uint32_t blk = r->block;
    __atomic_add_fetch(&g_chk_checked, 1, __ATOMIC_RELAXED);
    __atomic_store_n(&g_ref_tail, at + 1, __ATOMIC_RELEASE);   /* the record is not read after this */
    if (changed) {
        __atomic_add_fetch(&g_chk_changed, 1, __ATOMIC_RELAXED);
        pthread_mutex_lock(&g_report_lock);
        if (g_nreports < DL_REPORTS)
            snprintf(g_reports[g_nreports++], sizeof g_reports[0],
                     "gx display list 0x%x (%u bytes) changed between its call and its decoding, %.1f ms later: %u of %u blocks of %u bytes "
                     "differ, the first %u, the last %u", (unsigned)address, (unsigned)size, age, changed, n, (unsigned)blk, first, last);
        pthread_mutex_unlock(&g_report_lock);
    }
}

void fzgx_gx_dl_take_check_stats(unsigned *checked, unsigned *changed, unsigned *unmatched, unsigned *dropped)
{
    *checked = __atomic_exchange_n(&g_chk_checked, 0, __ATOMIC_RELAXED);
    *changed = __atomic_exchange_n(&g_chk_changed, 0, __ATOMIC_RELAXED);
    *unmatched = __atomic_exchange_n(&g_chk_unmatched, 0, __ATOMIC_RELAXED);
    *dropped = __atomic_exchange_n(&g_chk_dropped, 0, __ATOMIC_RELAXED);
}

unsigned fzgx_gx_dl_take_reports(char (*lines)[240], unsigned max)
{
    pthread_mutex_lock(&g_report_lock);
    unsigned n = g_nreports < max ? g_nreports : max;
    for (unsigned i = 0; i < n; i++) memcpy(lines[i], g_reports[i], sizeof g_reports[i]);
    g_nreports = 0;
    pthread_mutex_unlock(&g_report_lock);
    return n;
}
enum { CL_NONE, CL_OPCODE, CL_MAPPED, CL_ADDRESS };
static int g_cl_state;
static const void *g_cl_ptr;
static uint32_t g_cl_address;
static size_t g_cl_start;                 /* the offset of the 0x40 byte in the stream */
static unsigned g_dl_copied_calls, g_dl_ref_calls;
static size_t g_dl_copied_bytes, g_dl_ref_bytes;

void fzgx_gx_dl_take_stats(unsigned *copied_calls, size_t *copied_bytes, unsigned *ref_calls, size_t *ref_bytes)
{
    *copied_calls = __atomic_exchange_n(&g_dl_copied_calls, 0, __ATOMIC_RELAXED);
    *copied_bytes = __atomic_exchange_n(&g_dl_copied_bytes, 0, __ATOMIC_RELAXED);
    *ref_calls = __atomic_exchange_n(&g_dl_ref_calls, 0, __ATOMIC_RELAXED);
    *ref_bytes = __atomic_exchange_n(&g_dl_ref_bytes, 0, __ATOMIC_RELAXED);
}

void fzgx_gx_fifo_note_address(const void *p, uint32_t gx_address)
{
    if (g_cl_state != CL_OPCODE) return;
    g_cl_ptr = p;
    g_cl_address = gx_address;
    g_cl_state = CL_MAPPED;
}

void fzgx_platform_gx_write_u8(uint8_t v)
{
    uint8_t *p = reserve(1);
    g_cl_state = CL_NONE;
    if (!p) return;
    p[0] = v;
    if (v == 0x40 && !g_list) {
        g_cl_state = CL_OPCODE;
        g_cl_start = g_len - 1;
    }
}

void fzgx_platform_gx_write_u16(uint16_t v)
{
    uint8_t *p = reserve(2);
    g_cl_state = CL_NONE;
    if (p) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
}

void fzgx_platform_gx_write_u32(uint32_t v)
{
    if (g_cl_state == CL_ADDRESS && !g_list) {
        /* The size of the call whose 0x40 byte and address are the last five bytes of the stream. */
        g_cl_state = CL_NONE;
        if (g_len == g_cl_start + 5 && v && v <= g_inline_max) {
            size_t keep = g_len;
            g_len = g_cl_start;                       /* drop the 0x40 byte and the address ... */
            uint8_t *d = reserve(v);                  /* ... and put the list's commands there */
            if (d) {
                memcpy(d, g_cl_ptr, v);
                __atomic_add_fetch(&g_dl_copied_calls, 1, __ATOMIC_RELAXED);
                __atomic_add_fetch(&g_dl_copied_bytes, v, __ATOMIC_RELAXED);
                return;
            }
            g_len = keep;                             /* no memory: the call stays a call */
        }
        __atomic_add_fetch(&g_dl_ref_calls, 1, __ATOMIC_RELAXED);
        __atomic_add_fetch(&g_dl_ref_bytes, v, __ATOMIC_RELAXED);
        if (g_len == g_cl_start + 5) record_ref(g_cl_address, v);
    }
    int address_word = g_cl_state == CL_MAPPED && v == g_cl_address;
    g_cl_state = CL_NONE;
    uint8_t *p = reserve(4);
    if (p) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
    if (p && address_word) g_cl_state = CL_ADDRESS;
}

void fzgx_platform_gx_write_f32(float v)
{
    uint32_t u;
    memcpy(&u, &v, sizeof u);
    fzgx_platform_gx_write_u32(u);
}

const uint8_t *fzgx_gx_fifo_data(size_t *len)
{
    *len = g_len;
    return g_buf;
}

void fzgx_gx_fifo_consume(size_t n)
{
    if (n > g_len) n = g_len;
    memmove(g_buf, g_buf + n, g_len - n);
    g_len -= n;
    g_overflow = 0;
}

int fzgx_gx_fifo_overflowed(void) { return g_overflow; }

void fzgx_gx_fifo_begin_list(void *buf, size_t size)
{
    g_list = buf;
    g_list_len = 0;
    g_list_cap = size;
    g_list_overflow = 0;
}

size_t fzgx_gx_fifo_end_list(void)
{
    if (!g_list) return 0;
    size_t len = g_list_len;
    size_t padded = (len + 31) & ~(size_t)31;
    if (padded > g_list_cap) padded = g_list_cap;
    memset(g_list + len, 0, padded - len);
    int overflow = g_list_overflow;
    g_list = NULL;
    return overflow ? 0 : padded;
}
