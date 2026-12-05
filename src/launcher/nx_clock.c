#include "nx_clock.h"

#include <stdbool.h>
#include <stdio.h>

#include <switch.h>

#include "log.h"

/* clkrstGetPossibleClockRates is left out: Ryujinx 1.1.1375 does not implement that command and ends
 * the emulator with a ServiceNotImplementedException. */

#define CPU_BOOST_HZ 1785000000u
#define GPU_BOOST_HZ 768000000u

typedef struct {
    const char *name;
    PcvModuleId id;
    ClkrstSession session;
    bool open;
    u32 original;  /* the rate at start */
    u32 want;      /* the rate this module is held at, 0: left alone */
} clock_module;

static clock_module g_mod[] = {
    { "cpu", PcvModuleId_CpuBus, {{0}}, false, 0, 0 },
    { "gpu", PcvModuleId_GPU, {{0}}, false, 0, 0 },
    { "emc", PcvModuleId_EMC, {{0}}, false, 0, 0 },
};
#define NMOD ((int)(sizeof g_mod / sizeof g_mod[0]))
static bool g_started;

static u32 rate_of(clock_module *m)
{
    u32 hz = 0;
    if (m->open && R_FAILED(clkrstGetClockRate(&m->session, &hz))) hz = 0;
    return hz;
}

static void log_rates(const char *what)
{
    u32 c = rate_of(&g_mod[0]), g = rate_of(&g_mod[1]), e = rate_of(&g_mod[2]);
    fzgx_log("clock: %s: cpu %u.%u MHz, gpu %u.%u MHz, emc %u.%u MHz", what, c / 1000000u, c / 100000u % 10u,
             g / 1000000u, g / 100000u % 10u, e / 1000000u, e / 100000u % 10u);
}

void fzgx_clock_start(int boost)
{
    if (g_started) return;
    Result rc = clkrstInitialize();
    if (R_FAILED(rc)) {
        fzgx_log("clock: clkrst unavailable (0x%x): clocks left to the system", rc);
        return;
    }
    g_started = true;
    for (int i = 0; i < NMOD; i++) {
        clock_module *m = &g_mod[i];
        rc = clkrstOpenSession(&m->session, m->id, 3);
        m->open = R_SUCCEEDED(rc);
        if (!m->open) fzgx_log("clock: cannot open %s (0x%x)", m->name, rc);
        m->original = rate_of(m);
    }
    log_rates("system");
    if (!boost) return;
    g_mod[0].want = CPU_BOOST_HZ;
    g_mod[1].want = GPU_BOOST_HZ;
    for (int i = 0; i < 2; i++) {
        clock_module *m = &g_mod[i];
        if (!m->open) continue;
        rc = clkrstSetClockRate(&m->session, m->want);
        if (R_FAILED(rc)) fzgx_log("clock: cannot set %s to %u MHz (0x%x)", m->name, m->want / 1000000u, rc);
    }
    log_rates("boost");
}

void fzgx_clock_poll(void)
{
    if (!g_started) return;
    bool reset = false;
    for (int i = 0; i < 2; i++) {
        clock_module *m = &g_mod[i];
        if (!m->open || !m->want || rate_of(m) == m->want) continue;
        reset = true;
        clkrstSetClockRate(&m->session, m->want);
    }
    log_rates(reset ? "reset by the system, set again" : "now");
}

void fzgx_clock_stop(void)
{
    if (!g_started) return;
    for (int i = 0; i < 2; i++) {
        clock_module *m = &g_mod[i];
        if (m->open && m->want && m->original) clkrstSetClockRate(&m->session, m->original);
    }
    log_rates("restored");
    for (int i = 0; i < NMOD; i++)
        if (g_mod[i].open) clkrstCloseSession(&g_mod[i].session);
    clkrstExit();
    g_started = false;
}
