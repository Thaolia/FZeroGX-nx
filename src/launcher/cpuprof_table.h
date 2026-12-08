/* The histogram of the CPU sampling profiler (nx_cpuprof.c): the samples of one thread, counted by (pc, lr, ra, ra2). A fixed table,
 * no allocation: the sampler fills it while it holds no lock a paused thread could own. */
#ifndef FZGX_CPUPROF_TABLE_H
#define FZGX_CPUPROF_TABLE_H

#include <stddef.h>
#include <stdint.h>

#define FZGX_CP_SLOTS 4096   /* a power of 2; three quarters are used at most, the other samples count as lost */

typedef struct {
    uint64_t pc, lr, ra, ra2;   /* ra, ra2: the return addresses of the first two frame records (0 when none could be read) */
    uint32_t n;
} fzgx_cp_entry;

typedef struct {
    fzgx_cp_entry e[FZGX_CP_SLOTS];
    uint32_t used;    /* slots taken */
    uint32_t total;   /* samples added, lost ones included */
    uint32_t lost;    /* samples of a (pc, lr, ra, ra2) the full table could not take */
} fzgx_cp_table;

void fzgx_cp_clear(fzgx_cp_table *t);
void fzgx_cp_add(fzgx_cp_table *t, uint64_t pc, uint64_t lr, uint64_t ra, uint64_t ra2);
/* The `max` most counted entries, most counted first (ties by pc, lr, ra, ra2); returns how many. */
size_t fzgx_cp_top(const fzgx_cp_table *t, fzgx_cp_entry *out, size_t max);

#endif
