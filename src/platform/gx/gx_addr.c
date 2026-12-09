#include "gx_addr.h"
#include "gx_fifo.h"

#include <pthread.h>
#include <string.h>

#define MAX_REGIONS 256
#define GX_FIRST 0x00100000u /* without an arena, nothing at the low addresses */
#define GX_LIMIT 0x20000000u
#define GX_ALIGN 0x10000u
#define AUTO_SPAN ((uintptr_t)1 << 20)

typedef struct region {
    uintptr_t host;
    uint32_t gx, size;
} region;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
/* Created in increasing GX order, so this array is sorted by GX base; the arena, if any, is 0. */
static region g_regions[MAX_REGIONS];
/* Indices into g_regions sorted by host start. */
static uint16_t g_by_host[MAX_REGIONS];
static unsigned g_count;
static uint32_t g_next = GX_FIRST;
static unsigned g_failures;
static int g_has_arena;

static uintptr_t align_down(uintptr_t v, uintptr_t a) { return v & ~(a - 1); }

static const region *host_at(unsigned pos) { return &g_regions[g_by_host[pos]]; }

static uintptr_t host_end(const region *r) { return r->host + r->size; }

/* Position in g_by_host of the last region starting at or below p, -1 if none. */
static int host_slot(uintptr_t p)
{
    int lo = 0, hi = (int)g_count - 1, best = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (host_at((unsigned)mid)->host <= p) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return best;
}

/* Adds [host, host + size) at GX base gx, after host slot pos; NULL when it does not fit. */
static const region *insert_at(uintptr_t host, uintptr_t size, int pos, uint32_t gx)
{
    if (g_count == MAX_REGIONS || gx >= GX_LIMIT || size > GX_LIMIT - gx) return NULL;
    region *r = &g_regions[g_count];
    r->host = host;
    r->gx = gx;
    r->size = (uint32_t)size;
    unsigned at = (unsigned)(pos + 1);
    memmove(&g_by_host[at + 1], &g_by_host[at], (g_count - at) * sizeof g_by_host[0]);
    g_by_host[at] = (uint16_t)g_count;
    g_count++;
    g_next = gx + (uint32_t)size + GX_ALIGN; /* the gap: running past a region resolves to nothing */
    return r;
}

static const region *insert(uintptr_t host, uintptr_t size, int pos)
{
    return insert_at(host, size, pos, (g_next + GX_ALIGN - 1) & ~(GX_ALIGN - 1));
}

int fzgx_gx_addr_set_arena(const void *base, size_t size)
{
    uintptr_t b = (uintptr_t)base;
    if (!base || (b & 31) || size == 0 || size > GX_LIMIT - GX_ALIGN || b + size < b) return -1;
    int rc = -1;
    pthread_mutex_lock(&g_lock);
    if (g_count == 0 && insert_at(b, align_down(size + 31, 32), -1, 0)) {
        g_has_arena = 1;
        rc = 0;
    }
    pthread_mutex_unlock(&g_lock);
    return rc;
}

int fzgx_gx_addr_arena_offset(const void *p, uint32_t *offset)
{
    int in = 0;
    pthread_mutex_lock(&g_lock);
    if (g_has_arena) {
        const region *a = &g_regions[0];
        uintptr_t v = (uintptr_t)p;
        if (v >= a->host && v - a->host < a->size) {
            *offset = (uint32_t)(v - a->host);
            in = 1;
        }
    }
    pthread_mutex_unlock(&g_lock);
    return in;
}

int fzgx_gx_addr_add(const void *base, size_t size)
{
    uintptr_t start = (uintptr_t)base, lo = align_down(start, 32);
    if (!base || size == 0 || size > GX_LIMIT || start + size < start) return -1;
    uintptr_t hi = align_down(start + size + 31, 32);
    if (hi < start) return -1;
    int rc = -1;
    pthread_mutex_lock(&g_lock);
    int pos = host_slot(lo);
    const region *prev = pos >= 0 ? host_at((unsigned)pos) : NULL;
    const region *next = pos + 1 < (int)g_count ? host_at((unsigned)(pos + 1)) : NULL;
    if (prev && prev->host == lo && host_end(prev) == hi) {
        rc = 0;
    } else if ((!prev || host_end(prev) <= lo) && (!next || next->host >= hi)) {
        rc = insert(lo, hi - lo, pos) ? 0 : -1;
    }
    pthread_mutex_unlock(&g_lock);
    return rc;
}

uint32_t fzgx_gx_addr(const void *p, size_t size)
{
    if (!p) return 0;
    uintptr_t a = (uintptr_t)p, end = a + (size ? size : 1);
    uint32_t address = 0;
    pthread_mutex_lock(&g_lock);
    if (end < a) goto fail;
    int pos = host_slot(a);
    const region *prev = pos >= 0 ? host_at((unsigned)pos) : NULL;
    if (prev && a < host_end(prev)) {
        if (end > host_end(prev)) goto fail;
        address = prev->gx + (uint32_t)(a - prev->host);
        goto out;
    }
    const region *next = pos + 1 < (int)g_count ? host_at((unsigned)(pos + 1)) : NULL;
    if (next && end > next->host) goto fail;
    uintptr_t lo = align_down(a, AUTO_SPAN);
    if (prev && lo < host_end(prev)) lo = host_end(prev);
    uintptr_t hi = align_down(end + AUTO_SPAN - 1, AUTO_SPAN);
    if (hi < end) hi = align_down(end + 31, 32); /* the span would wrap: keep to the range */
    if (hi < end) goto fail;
    if (next && hi > next->host) hi = next->host;
    const region *r = insert(lo, hi - lo, pos);
    if (!r) goto fail;
    address = r->gx + (uint32_t)(a - lo);
    goto out;
fail:
    g_failures++;
out:
    pthread_mutex_unlock(&g_lock);
    if (address) fzgx_gx_fifo_note_address(p, address);   /* a display list call is recognised by it (gx_fifo.h) */
    return address;
}

void *fzgx_gx_addr_host(uint32_t address, size_t size)
{
    void *host = NULL;
    pthread_mutex_lock(&g_lock);
    int lo = 0, hi = (int)g_count - 1, best = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (g_regions[mid].gx <= address) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (best >= 0) {
        const region *r = &g_regions[best];
        uint32_t off = address - r->gx;
        if (off < r->size && size <= r->size - off) host = (void *)(r->host + off);
    }
    pthread_mutex_unlock(&g_lock);
    return host;
}

const uint8_t *fzgx_gx_addr_resolve(void *user, uint32_t address, uint32_t size)
{
    (void)user;
    return fzgx_gx_addr_host(address, size);
}

void *fzgx_gx_addr_cpu(uintptr_t va)
{
    static const uintptr_t views[3] = {0, 0x80000000u, 0xC0000000u};
    if (va == 0) return NULL;
    for (int i = 0; i < 3; i++)
        if (va >= views[i] && va - views[i] < GX_LIMIT) return fzgx_gx_addr_host((uint32_t)(va - views[i]), 0);
    return NULL;
}

void fzgx_gx_addr_clear(void)
{
    pthread_mutex_lock(&g_lock);
    g_count = 0;
    g_next = GX_FIRST;
    g_failures = 0;
    g_has_arena = 0;
    pthread_mutex_unlock(&g_lock);
}

unsigned fzgx_gx_addr_failures(void)
{
    pthread_mutex_lock(&g_lock);
    unsigned n = g_failures;
    pthread_mutex_unlock(&g_lock);
    return n;
}
