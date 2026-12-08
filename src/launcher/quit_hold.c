#include "quit_hold.h"

bool fzgx_quit_hold_update(fzgx_quit_hold *h, bool down, uint64_t now_ns, uint64_t need_ns)
{
    if (!down) {
        h->held = false;
        h->fired = false;
        return false;
    }
    if (!h->held) {
        h->held = true;
        h->since_ns = now_ns;
        return false;
    }
    if (!h->fired && now_ns - h->since_ns >= need_ns) {
        h->fired = true;
        return true;
    }
    return false;
}

int fzgx_quit_hold_left_ms(const fzgx_quit_hold *h, uint64_t now_ns, uint64_t need_ns)
{
    if (!h->held) return -1;
    uint64_t elapsed = now_ns - h->since_ns;
    if (elapsed >= need_ns) return 0;
    return (int)((need_ns - elapsed + 999999ull) / 1000000ull);
}
