/* cpu_drive.c with the game's side stubbed: the callback the race calls for each machine, the script's handover, and
 * the CPU pilot (L gives a player's machine to the computer and back, at the game's top level for that machine only). */
#include <stdio.h>
#include <string.h>

#include "cpu_drive.h"
#include "cpu_rates.h"
#include "types.h"
#include "game/main_rel/car_types.h"
#include "rel/main_rel/game_mode.h"

static int g_failed;
#define EQ(a, b) do { long long a_ = (long long)(a), b_ = (long long)(b); if (a_ != b_) { \
    printf("%s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, a_, b_); g_failed++; } } while (0)

enum { CPU = 0x04000000, NO_INPUT = 0x80, GOAL = 0x10000 };

typedef void (*car_fn)(CarBody *);
static car_fn g_callback;
static int g_own, g_handed, g_heap_full;
static CarBody *g_taken[4];                /* what the game remembers to give a port its machine back */
static int g_init_level, g_drive_level;    /* the level the driver saw when it was set up and when it drove */
static float g_drive_rate;
GameModeState game_mode_state;
fzgx_cpu_level lbl_1_bss_7AC64;

void fn_1_8176C(void *value) { g_callback = (car_fn)value; }
void fn_1_331EC(CarBody *car) { (void)car; g_own++; }
void __real_fn_1_C487C(CarBody *car) { (void)car; g_init_level = lbl_1_bss_7AC64.unk_0; }
void __real_fn_1_C4ABC(CarBody *car) { (void)car; g_drive_level = lbl_1_bss_7AC64.unk_0; g_drive_rate = lbl_1_bss_7AC64.unk_4; }
void __wrap_fn_1_C487C(CarBody *car);
void __wrap_fn_1_C4ABC(CarBody *car);
static car_fn g_status; /* what the race calls for each machine's status and finish */
void __real_fn_1_835E0(void *context, void *state, void *callback) { (void)context; (void)state; g_status = (car_fn)callback; }
void __wrap_fn_1_835E0(void *context, void *state, void *callback);

void fn_1_8D894(CarBody *car)
{
    EQ(car->unk_474 != -1, 1); /* the real one indexes two tables with the port */
    g_handed++;
    if (g_heap_full) return;
    g_taken[car->unk_474] = car;
    car->unk_0 |= CPU;
    car->unk_474 = -1;
    __wrap_fn_1_C487C(car); /* the link redirects car.c's call */
}

void fn_1_8DAB4(void) /* the game's own: every port gets its machine back */
{
    for (int port = 0; port < 4; port++) {
        CarBody *car = g_taken[port];
        if (!car) continue;
        car->unk_0 &= ~(u32)CPU;
        car->unk_474 = (s8)port;
        g_taken[port] = NULL;
    }
}

static CarBody cars[3];

/* Two players and a computer's machine, as at a race's start. */
static void grid(void)
{
    memset(cars, 0, sizeof cars);
    memset(g_taken, 0, sizeof g_taken);
    for (int i = 0; i < 3; i++) { cars[i].index = (s16)i; cars[i].unk_474 = (s8)(i < 2 ? i : -1); cars[i].unk_590 = 1; }
    cars[2].unk_0 = CPU;
}

/* One tick: the launcher's call, then every machine's input step. Returns what the launcher was told. */
static uint32_t tick(int all, int pilot, unsigned l_held)
{
    const uint32_t handed = fzgx_cpu_drive_tick(all, pilot, l_held);
    if (g_callback)
        for (int i = 0; i < 3; i++) g_callback(&cars[i]);
    return handed;
}

static void press(unsigned ports)
{
    tick(0, 1, ports);
    tick(0, 1, 0);
}

static int drive_level(CarBody *car)
{
    __wrap_fn_1_C4ABC(car);
    return g_drive_level;
}

static void script(void)
{
    grid();
    g_callback = fn_1_331EC;
    EQ(fzgx_cpu_drive_tick(0, 0, 0), 0);
    EQ(g_callback == fn_1_331EC, 1); /* never asked for: the game's callback is not touched */
    g_callback = NULL;
    EQ(fzgx_cpu_drive_tick(0, 0, 0), 0);
    EQ(g_callback == NULL, 1);

    g_callback = fn_1_331EC;
    cars[0].unk_0 = NO_INPUT; /* the game ignores the controller: not yet */
    EQ(fzgx_cpu_drive_tick(1, 0, 0), 0);
    for (int i = 0; i < 3; i++) g_callback(&cars[i]);
    EQ(g_own, 3); /* the game's own callback still runs, for every machine */
    EQ(g_handed, 1);
    EQ(fzgx_cpu_drive_tick(1, 0, 0), 1u << 1);
    cars[0].unk_0 = 0;
    for (int i = 0; i < 3; i++) g_callback(&cars[i]);
    EQ(g_handed, 2); /* a machine is handed over once */
    EQ(fzgx_cpu_drive_tick(1, 0, 0), 1u << 0);
    EQ(fzgx_cpu_drive_tick(1, 0, 0), 0);
    EQ(fzgx_cpu_drive_tick(0, 0, 0), 0);
    EQ(g_callback == fn_1_331EC, 1);

    g_heap_full = 1; /* the game could not allocate the driver: nothing is reported */
    cars[1].unk_0 = 0; cars[1].unk_474 = 1;
    fzgx_cpu_drive_tick(1, 0, 0);
    g_callback(&cars[1]);
    EQ(fzgx_cpu_drive_tick(0, 0, 0), 0);
    g_heap_full = 0;
}

static void pilot_toggle(void)
{
    grid();
    game_mode_state.mode = 2;
    lbl_1_bss_7AC64 = (fzgx_cpu_level){.unk_0 = 1, .unk_4 = 0.5f};
    const uint8_t top[8] = FZGX_CPU_TOP_RATES_GP;

    tick(0, 1, 0);
    EQ(cars[0].unk_474, 0); /* the option alone changes nothing */
    EQ(fzgx_cpu_pilot_ports(), 0);

    tick(0, 1, 1u << 0); /* L on port 1 */
    EQ(cars[0].unk_474, -1);
    EQ(cars[1].unk_474, 1);
    EQ(fzgx_cpu_pilot_ports(), 1u << 0);
    EQ(g_init_level, FZGX_CPU_TOP_LEVEL_GP); /* set up at the top level */
    EQ(lbl_1_bss_7AC64.unk_0, 1);            /* and the race's level is back */
    EQ(drive_level(&cars[0]), FZGX_CPU_TOP_LEVEL_GP);
    EQ((int)(g_drive_rate * 1000.0f + 0.5f), top[0] * 10);
    EQ(drive_level(&cars[2]), 1); /* the opponents keep the race's level */
    EQ((int)(lbl_1_bss_7AC64.unk_4 * 1000.0f), 500);

    tick(0, 1, 1u << 0); /* still held: one press, one change */
    EQ(cars[0].unk_474, -1);
    tick(0, 1, 0);
    EQ(cars[0].unk_474, -1);

    press(1u << 0);
    EQ(cars[0].unk_474, 0);
    EQ(cars[0].unk_0 & CPU, 0);
    EQ(fzgx_cpu_pilot_ports(), 0);
    EQ(drive_level(&cars[0]), 1);
}

/* The game's own give-back returns every port: the others must stay with the computer. */
static void pilot_others(void)
{
    grid();
    lbl_1_bss_7AC64.unk_0 = 1;
    tick(0, 0, 0);
    tick(0, 1, 0);
    press(1u << 0 | 1u << 1);
    EQ(fzgx_cpu_pilot_ports(), 1u << 0 | 1u << 1);
    press(1u << 0);
    EQ(cars[0].unk_474, 0);
    EQ(cars[1].unk_474, -1);
    EQ(fzgx_cpu_pilot_ports(), 1u << 1);
    EQ(drive_level(&cars[1]), FZGX_CPU_TOP_LEVEL_GP);

    grid();
    tick(0, 0, 0);
    tick(0, 1, 0);
    cars[1].unk_0 |= GOAL;
    fn_1_8D894(&cars[1]); /* what the game does at the finish line */
    tick(0, 1, 0);
    press(1u << 0);
    g_init_level = 0;
    press(1u << 0);
    EQ(cars[0].unk_474, 0);
    EQ(cars[1].unk_474, -1); /* a finished machine does not come back to its player */
    EQ(cars[1].unk_0 & CPU, CPU);
    EQ(drive_level(&cars[1]), 1);
    EQ(g_init_level, 1);
}

static void pilot_limits(void)
{
    grid();
    tick(0, 0, 0);
    tick(0, 1, 0);
    press(1u << 0);
    cars[0].unk_0 |= GOAL;
    tick(0, 1, 0);
    EQ(fzgx_cpu_pilot_ports(), 0); /* finished: the label goes */
    press(1u << 0);
    EQ(cars[0].unk_474, -1); /* and L no longer gives it back */

    grid();
    cars[0].unk_590 = 4; /* a machine driven from a recording */
    tick(0, 0, 0);
    tick(0, 1, 0);
    press(1u << 0);
    EQ(cars[0].unk_474, 0);

    grid();
    tick(0, 0, 0);
    tick(0, 1, 0);
    press(1u << 0);
    EQ(cars[0].unk_474, -1);
    tick(0, 0, 0); /* out of the race, or the option off */
    EQ(g_callback == fn_1_331EC, 1);
    EQ(fzgx_cpu_pilot_ports(), 0);
    grid();
    tick(0, 1, 0);
    EQ(cars[0].unk_474, 0); /* the next race starts in the player's hands */

    grid();
    tick(0, 0, 0);
    tick(1, 1, 0); /* the script's word CPU hands over for good */
    press(1u << 0);
    press(1u << 0);
    EQ(cars[0].unk_474, -1);
    EQ(fzgx_cpu_pilot_ports(), 0);
}

static void pilot_story(void)
{
    grid();
    game_mode_state.mode = 9;
    lbl_1_bss_7AC64.unk_0 = 5;
    tick(0, 0, 0);
    tick(0, 1, 0);
    press(1u << 0);
    EQ(drive_level(&cars[0]), FZGX_CPU_TOP_LEVEL_STORY);
    EQ(g_init_level, FZGX_CPU_TOP_LEVEL_STORY);
    EQ(lbl_1_bss_7AC64.unk_0, 5);
}

static int g_seen_port;       /* the port the game's status callback saw */
static unsigned g_counted;    /* ports the game counted as finished */

/* game.c's fn_1_32A40 at a finish: the player is read before the machine goes to the computer. */
static void game_status(CarBody *car)
{
    const int player = car->unk_474;
    g_seen_port = player;
    if (!(car->unk_0 & GOAL)) return;
    if (!(car->unk_0 & CPU)) fn_1_8D894(car);
    if (player != -1) g_counted |= 1u << player;
    car->unk_0 |= 1;
}

static int status_port(CarBody *car)
{
    g_status(car);
    return g_seen_port;
}

/* The race ends when the game has counted every player: a machine the pilot drives must count for its own. */
static void pilot_finish(void)
{
    game_mode_state.mode = 2;
    __wrap_fn_1_835E0(NULL, NULL, (void *)game_status);
    for (int race = 0; race < 2; race++) { /* the same machines again in the next race */
        grid();
        g_counted = 0;
        tick(0, 0, 0);
        tick(0, 1, 0);
        EQ(status_port(&cars[0]), 0);
        press(1u << 0);
        EQ(status_port(&cars[0]), 0); /* the game's entry for the player goes on */
        EQ(cars[0].unk_474, -1);      /* and the machine stays the computer's */
        EQ(status_port(&cars[2]), -1);
        cars[0].unk_0 |= GOAL;
        tick(0, 1, 0);
        g_status(&cars[0]);
        EQ(g_counted, 1u << 0);
        EQ(cars[0].unk_474, -1);
        EQ(cars[0].unk_0 & CPU, CPU);
        EQ(status_port(&cars[0]), -1); /* counted once: after it, what a finished player's machine shows */
        fn_1_8DAB4(); /* the race's end */
    }

    grid(); /* the script's word CPU is left as it was */
    tick(0, 0, 0);
    tick(1, 0, 0);
    EQ(status_port(&cars[0]), -1);
    tick(0, 0, 0);
}

/* The launcher's ticks while no machine takes an input step: a pause, the results, a menu. */
static void idle(unsigned l_held, int ticks)
{
    for (int i = 0; i < ticks; i++) fzgx_cpu_drive_tick(0, 1, l_held);
}

/* A press lasts one race: the game takes the machines back by itself at a retry, a quit and the race's end. */
static void pilot_one_race(void)
{
    game_mode_state.mode = 2;
    lbl_1_bss_7AC64.unk_0 = 1;
    grid();
    tick(0, 0, 0);
    tick(0, 1, 0);
    press(1u << 0);
    fn_1_8DAB4(); /* retry: the game's own give-back, the mode stays */
    cars[0].unk_0 |= NO_INPUT; /* the countdown */
    tick(0, 1, 0);
    EQ(fzgx_cpu_pilot_ports(), 0); /* the label must not stay on a machine the player holds */
    cars[0].unk_0 &= ~(u32)NO_INPUT;
    tick(0, 1, 0);
    EQ(cars[0].unk_474, 0);
    EQ(fzgx_cpu_pilot_ports(), 0);

    press(1u << 0); /* and L still works in the new race */
    EQ(cars[0].unk_474, -1);
    cars[0].unk_0 |= GOAL;
    tick(0, 1, 0);
    fn_1_8DAB4();
    grid(); /* the next race */
    tick(0, 1, 0);
    EQ(cars[0].unk_474, 0);

    grid();
    tick(0, 1, 0);
    cars[0].unk_0 |= GOAL;
    press(1u << 0); /* L after the finish */
    grid();
    tick(0, 1, 0);
    EQ(cars[0].unk_474, 0);

    idle(0, 120);
    idle(1u << 0, 2); /* L while nothing runs */
    idle(0, 1);
    tick(0, 1, 0);
    EQ(cars[0].unk_474, 0);
    EQ(fzgx_cpu_pilot_ports(), 0);

    press(1u << 0);
    idle(0, 600); /* a long pause does not give the machine back */
    tick(0, 1, 0);
    EQ(cars[0].unk_474, -1);
    EQ(fzgx_cpu_pilot_ports(), 1u << 0);
}

int main(void)
{
    script();
    pilot_toggle();
    pilot_others();
    pilot_limits();
    pilot_story();
    pilot_one_race();
    pilot_finish();
    puts(g_failed ? "test_cpu_drive: FAILED" : "test_cpu_drive: OK");
    return g_failed != 0;
}
