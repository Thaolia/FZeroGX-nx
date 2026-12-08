/* "Hold a button to quit": a button held without a break for need_ns asks the app to quit, once. Time is the caller's
 * (nanoseconds, any origin), so the same code runs under a host test. */
#ifndef FZGX_QUIT_HOLD_H
#define FZGX_QUIT_HOLD_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool held;
    bool fired;
    uint64_t since_ns;   /* when the current hold began */
} fzgx_quit_hold;

/* Feeds the button's state at now_ns. Returns true once, the first time it has been down for need_ns running; letting go
 * re-arms it. */
bool fzgx_quit_hold_update(fzgx_quit_hold *h, bool down, uint64_t now_ns, uint64_t need_ns);

#endif
