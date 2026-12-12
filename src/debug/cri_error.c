/*
 * The CRI libraries (ADX sound, Sofdec movies) report an error as a text handed to fn_800595A4 (src/dol/adx/svm.c), which
 * keeps it in a buffer and calls the game's error callback when there is one: nothing reaches the log. A console run
 * (2026-12-12, story chapter 6) died on a null movie player because the Sofdec create function had returned 0, and the log
 * could not say which of its dozen refusals it was.
 *
 * Every call of fn_800595A4 from another object goes through this wrapper (-Wl,--wrap in game-nro): the first messages are
 * logged one by one, then every 100th. The real function always runs.
 */
#include "../launcher/log.h"

#define LOGGED_EVENTS 40
#define THEN_EVERY 100

void __real_fn_800595A4(const char *msg);

static unsigned g_count;

void __wrap_fn_800595A4(const char *msg)
{
    g_count++;
    if (g_count <= LOGGED_EVENTS || g_count % THEN_EVERY == 0) fzgx_log("cri error %u: %.160s", g_count, msg ? msg : "(null)");
    __real_fn_800595A4(msg);
}
