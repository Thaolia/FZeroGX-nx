#include "cpuprof_table.h"

#include <stdlib.h>
#include <string.h>

void fzgx_cp_clear(fzgx_cp_table *t) { memset(t, 0, sizeof *t); }

static unsigned slot_of(uint64_t pc, uint64_t lr, uint64_t ra, uint64_t ra2)
{
    uint64_t h = (pc ^ lr * 0x9E3779B97F4A7C15ull ^ ra * 0xC2B2AE3D27D4EB4Full ^ ra2 * 0x165667B19E3779F9ull) * 0xFF51AFD7ED558CCDull;
    return (unsigned)(h ^ h >> 32) & (FZGX_CP_SLOTS - 1);
}

void fzgx_cp_add(fzgx_cp_table *t, uint64_t pc, uint64_t lr, uint64_t ra, uint64_t ra2)
{
    t->total++;
    for (unsigned i = slot_of(pc, lr, ra, ra2), probes = 0; probes < FZGX_CP_SLOTS; i = (i + 1) & (FZGX_CP_SLOTS - 1), probes++) {
        fzgx_cp_entry *e = &t->e[i];
        if (e->n && e->pc == pc && e->lr == lr && e->ra == ra && e->ra2 == ra2) {
            e->n++;
            return;
        }
        if (!e->n) {
            if (t->used >= FZGX_CP_SLOTS / 4 * 3) break;
            e->pc = pc;
            e->lr = lr;
            e->ra = ra;
            e->ra2 = ra2;
            e->n = 1;
            t->used++;
            return;
        }
    }
    t->lost++;
}

static int by_count(const void *a, const void *b)
{
    const fzgx_cp_entry *x = a, *y = b;
    if (x->n != y->n) return x->n > y->n ? -1 : 1;
    if (x->pc != y->pc) return x->pc < y->pc ? -1 : 1;
    if (x->lr != y->lr) return x->lr < y->lr ? -1 : 1;
    if (x->ra != y->ra) return x->ra < y->ra ? -1 : 1;
    return x->ra2 < y->ra2 ? -1 : x->ra2 > y->ra2;
}

size_t fzgx_cp_top(const fzgx_cp_table *t, fzgx_cp_entry *out, size_t max)
{
    size_t n = 0;
    static fzgx_cp_entry all[FZGX_CP_SLOTS];   /* the sampler thread is the only caller */
    for (unsigned i = 0; i < FZGX_CP_SLOTS; i++)
        if (t->e[i].n) all[n++] = t->e[i];
    qsort(all, n, sizeof all[0], by_count);
    if (n > max) n = max;
    memcpy(out, all, n * sizeof all[0]);
    return n;
}
