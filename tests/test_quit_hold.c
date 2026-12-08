#include <stdio.h>

#include "quit_hold.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

#define S 1000000000ull

int main(void)
{
    fzgx_quit_hold h = {0};
    CHECK(!fzgx_quit_hold_update(&h, false, 1 * S, 5 * S));
    CHECK(!fzgx_quit_hold_update(&h, true, 2 * S, 5 * S));        /* pressed at 2 s */
    CHECK(!fzgx_quit_hold_update(&h, true, 6 * S + 999999999ull / 1000, 5 * S));   /* 4.0 s held */
    CHECK(!fzgx_quit_hold_update(&h, true, 7 * S - 1, 5 * S));    /* 5 s less a nanosecond */
    CHECK(fzgx_quit_hold_update(&h, true, 7 * S, 5 * S));         /* 5 s: fires */
    CHECK(!fzgx_quit_hold_update(&h, true, 8 * S, 5 * S));        /* once */
    CHECK(!fzgx_quit_hold_update(&h, false, 9 * S, 5 * S));       /* released: re-armed */
    CHECK(!fzgx_quit_hold_update(&h, true, 10 * S, 5 * S));
    CHECK(!fzgx_quit_hold_update(&h, false, 13 * S, 5 * S));      /* a hold of 3 s, then let go: nothing */
    CHECK(!fzgx_quit_hold_update(&h, true, 14 * S, 5 * S));
    CHECK(!fzgx_quit_hold_update(&h, true, 18 * S, 5 * S));
    CHECK(fzgx_quit_hold_update(&h, true, 19 * S, 5 * S));        /* a new hold counts from its own start */
    if (g_fail) return 1;
    puts("test_quit_hold: OK");
    return 0;
}
