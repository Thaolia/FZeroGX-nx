#include <stdio.h>
#include <string.h>

#include "cpuprof_table.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

static fzgx_cp_table t;

static void test_counts(void)
{
    fzgx_cp_clear(&t);
    for (int i = 0; i < 5; i++) fzgx_cp_add(&t, 0x1000, 0x2000, 0x3000, 0);
    for (int i = 0; i < 3; i++) fzgx_cp_add(&t, 0x1000, 0x2004, 0x3000, 0);   /* same pc, another caller: another entry */
    fzgx_cp_add(&t, 0x1004, 0x2000, 0, 0);
    fzgx_cp_add(&t, 0x1004, 0x2000, 0x3004, 0x4000);   /* same pc and lr, other callers above */
    fzgx_cp_entry top[4];
    size_t n = fzgx_cp_top(&t, top, 4);
    CHECK(n == 4 && t.total == 10 && t.used == 4 && t.lost == 0);
    CHECK(top[0].pc == 0x1000 && top[0].lr == 0x2000 && top[0].n == 5);
    CHECK(top[1].lr == 0x2004 && top[1].n == 3 && top[2].pc == 0x1004 && top[2].n == 1 && top[2].ra == 0 && top[3].ra == 0x3004 && top[3].ra2 == 0x4000);
    n = fzgx_cp_top(&t, top, 2);
    CHECK(n == 2);
}

static void test_full(void)
{
    fzgx_cp_clear(&t);
    uint64_t pc = 0x400000;
    for (unsigned i = 0; i < FZGX_CP_SLOTS; i++, pc += 4) fzgx_cp_add(&t, pc, pc >> 3, 0, 0);
    CHECK(t.total == FZGX_CP_SLOTS && t.used == FZGX_CP_SLOTS / 4 * 3 && t.lost == FZGX_CP_SLOTS - t.used);
    fzgx_cp_add(&t, 0x400000, 0x400000 >> 3, 0, 0);   /* an entry already in the table still counts when it is full */
    fzgx_cp_entry top[1];
    CHECK(fzgx_cp_top(&t, top, 1) == 1 && top[0].n == 2 && top[0].pc == 0x400000);
}

int main(void)
{
    test_counts();
    test_full();
    if (g_fail) return 1;
    puts("test_cpuprof: OK");
    return 0;
}
