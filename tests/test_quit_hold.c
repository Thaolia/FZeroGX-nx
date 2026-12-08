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

    /* the countdown: nothing before the press, the whole delay at the press, then it falls to 0 at the end */
    fzgx_quit_hold c = {0};
    CHECK(fzgx_quit_hold_left_ms(&c, 1 * S, 5 * S) == -1);
    fzgx_quit_hold_update(&c, true, 2 * S, 5 * S);
    CHECK(fzgx_quit_hold_left_ms(&c, 2 * S, 5 * S) == 5000);
    CHECK(fzgx_quit_hold_left_ms(&c, 2 * S + 1, 5 * S) == 5000);                   /* rounded up */
    CHECK(fzgx_quit_hold_left_ms(&c, 3 * S + 200000000ull, 5 * S) == 3800);
    CHECK(fzgx_quit_hold_left_ms(&c, 7 * S - 1, 5 * S) == 1);
    CHECK(fzgx_quit_hold_left_ms(&c, 7 * S, 5 * S) == 0);
    CHECK(fzgx_quit_hold_left_ms(&c, 9 * S, 5 * S) == 0);                           /* past the end: still 0 */
    fzgx_quit_hold_update(&c, false, 10 * S, 5 * S);
    CHECK(fzgx_quit_hold_left_ms(&c, 10 * S, 5 * S) == -1);                         /* let go: the popup goes */
    if (g_fail) return 1;
    puts("test_quit_hold: OK");
    return 0;
}
