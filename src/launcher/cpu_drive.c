#include "cpu_drive.h"

#include <stddef.h>
#include <string.h>

#include "cpu_rates.h"
#include "types.h"
#include "game/main_rel/car_types.h"
#include "rel/main_rel/game_mode.h"

extern void fn_1_8176C(void *callback); /* car.c: what each machine's input step (fn_1_83858) calls at its end */
extern void fn_1_331EC(CarBody *car);   /* game.c: the callback the race sets, the only one the game has */
extern void fn_1_8D894(CarBody *car);   /* car.c: the machine's driver becomes the computer */
extern void fn_1_8DAB4(void);           /* car.c: every port whose machine was handed over gets it back */
extern fzgx_cpu_level lbl_1_bss_7AC64; /* enemy_ctrl.c */

/* The link sends the game's calls of the computer driver's setup and step here (--wrap). */
void __real_fn_1_C487C(CarBody *car);
void __real_fn_1_C4ABC(CarBody *car);
void __wrap_fn_1_C487C(CarBody *car);
void __wrap_fn_1_C4ABC(CarBody *car);
void __real_fn_1_835E0(void *context, void *state, void *callback); /* car.c: keeps the race's status callback */
void __wrap_fn_1_835E0(void *context, void *state, void *callback);

/* CarBody.unk_0; CAR_GOAL_DONE is what the status callback sets once it has processed the finish. */
enum { CAR_GOAL_DONE = 0x1, CAR_NO_INPUT = 0x80, CAR_GOAL = 0x10000, CAR_CPU = 0x04000000 };
enum { DRIVE_REPLAY = 4 };    /* CarBody.unk_590: driven from a recording */
enum { MODE_STORY = 9 };      /* game_mode_state.mode */
enum { MACHINES = 32, RECENT_TICKS = 30 }; /* half a second: a slow frame's retraces fit, a race's reload does not */

typedef struct {
    CarBody *car;
    uint32_t seen; /* the tick of its last input step: a pointer older than RECENT_TICKS is not followed */
    int port;      /* the port that drove it, -1 if none did */
    int pilot;     /* the computer drives it because that port pressed L */
    int finished;
    int recorded;  /* driven from a recording */
    int counted;   /* the game has processed the pilot's finish for the port */
} machine;

static machine g_machine[MACHINES];
static int g_installed, g_all, g_pilot;
static uint32_t g_handed, g_tick;
static unsigned g_wanted, g_l_held; /* ports that asked for the pilot; L at the last tick */
static const CarBody *g_handing;    /* the pilot's machine while the game sets its driver up */
static void (*g_status)(CarBody *);  /* each machine's status and finish, game.c's fn_1_32A40 */

static int index_of(const CarBody *car) { return car->index >= 0 && car->index < MACHINES ? car->index : -1; }

static int pilot_drives(const CarBody *car)
{
    const int i = index_of(car);
    return car == g_handing || (i >= 0 && g_machine[i].car == car && g_machine[i].pilot);
}

/* The level is one object for the whole race, read by each driver as it runs: the top one only while the pilot's does. */
static void at_top_level(void (*driver)(CarBody *), CarBody *car)
{
    static const uint8_t gp[8] = FZGX_CPU_TOP_RATES_GP, story[8] = FZGX_CPU_TOP_RATES_STORY;
    const int in_story = game_mode_state.mode == MODE_STORY;
    const uint8_t *rates = in_story ? story : gp;
    const fzgx_cpu_level race = lbl_1_bss_7AC64;
    fzgx_cpu_level *l = &lbl_1_bss_7AC64;
    float *const rate[8] = { &l->unk_4, &l->unk_8, &l->unk_C, &l->unk_10, &l->unk_14, &l->unk_18, &l->unk_1C, &l->unk_20 };

    l->unk_0 = in_story ? FZGX_CPU_TOP_LEVEL_STORY : FZGX_CPU_TOP_LEVEL_GP;
    for (int i = 0; i < 8; i++) *rate[i] = 0.01 * rates[i]; /* as enemy_ctrl.c sets them from its table */
    driver(car);
    lbl_1_bss_7AC64 = race;
}

void __wrap_fn_1_C487C(CarBody *car)
{
    if (pilot_drives(car)) at_top_level(__real_fn_1_C487C, car);
    else __real_fn_1_C487C(car);
}

void __wrap_fn_1_C4ABC(CarBody *car)
{
    if (pilot_drives(car)) at_top_level(__real_fn_1_C4ABC, car);
    else __real_fn_1_C4ABC(car);
}

/* The game counts a player finished, without which the race does not end, and keeps the player's ranking entry only
 * for a machine that carries its port. The pilot's machine shows it there until its finish is processed, as a player's
 * own does: the game reads the port first and hands the machine to the computer after. */
static void machine_status(CarBody *car)
{
    const int i = index_of(car);
    machine *m = i >= 0 && g_machine[i].car == car && g_machine[i].pilot && !g_machine[i].counted ? &g_machine[i] : NULL;
    if (!m) {
        g_status(car);
        return;
    }
    car->unk_474 = (s8)m->port;
    g_status(car);
    if (car->unk_0 & CAR_CPU) car->unk_474 = -1; /* a give-back inside the call keeps the port */
    if ((car->unk_0 & (CAR_GOAL | CAR_GOAL_DONE)) == (CAR_GOAL | CAR_GOAL_DONE)) m->counted = 1;
}

void __wrap_fn_1_835E0(void *context, void *state, void *callback)
{
    g_status = (void (*)(CarBody *))callback;
    __real_fn_1_835E0(context, state, callback ? (void *)machine_status : NULL);
}

static void hand_over(machine *m, int pilot)
{
    g_handing = pilot ? m->car : NULL;
    fn_1_8D894(m->car);
    g_handing = NULL;
    if (!(m->car->unk_0 & CAR_CPU)) return; /* the game could not allocate the driver */
    m->pilot = pilot;
    g_handed |= 1u << m->car->index;
}

/* The game only gives every port its machine back at once: the ones that stay with the computer go to it again. */
static void give_back(machine *back)
{
    int stays[MACHINES];
    for (int i = 0; i < MACHINES; i++) {
        const machine *m = &g_machine[i];
        stays[i] = m != back && m->car && g_tick - m->seen <= RECENT_TICKS && m->port >= 0 && (m->car->unk_0 & CAR_CPU);
    }
    fn_1_8DAB4();
    back->pilot = 0;
    for (int i = 0; i < MACHINES; i++)
        if (stays[i] && !(g_machine[i].car->unk_0 & CAR_CPU)) hand_over(&g_machine[i], g_machine[i].pilot);
}

/* In the input step's own place, after the game's callback: the race's task list and heap are the current ones. */
static void after_input(CarBody *car)
{
    fn_1_331EC(car);
    const int i = index_of(car);
    if (i < 0) return;
    machine *m = &g_machine[i];
    if (m->car != car) { /* a new race's machine: nobody has asked anything of it */
        *m = (machine){ .car = car, .port = -1 };
        if (car->unk_474 != -1) g_wanted &= ~(1u << car->unk_474);
    }
    m->seen = g_tick;
    m->finished = (car->unk_0 & CAR_GOAL) != 0;
    if (!m->finished) m->counted = 0;
    m->recorded = car->unk_590 == DRIVE_REPLAY;
    if (car->unk_474 != -1) m->port = car->unk_474;
    if (m->pilot && !(car->unk_0 & CAR_CPU)) { /* the game took it back by itself: a retry, a quit, the race's end */
        m->pilot = 0;
        g_wanted &= ~(1u << m->port);
    }
    if (m->finished && m->port >= 0) g_wanted &= ~(1u << m->port); /* a press lasts one race */

    if (!(car->unk_0 & (CAR_NO_INPUT | CAR_CPU)) && car->unk_474 != -1) { /* in a player's hands */
        m->pilot = 0;
        if (g_all)
            hand_over(m, 0);
        else if (g_pilot && (g_wanted >> m->port & 1u) && !m->finished && !m->recorded)
            hand_over(m, 1);
    } else if (m->pilot && !m->finished && !(g_wanted >> m->port & 1u)) {
        give_back(m);
    }
}

/* The ports L can act for: those whose machine is racing now. A press on a menu, a pause or the results does nothing. */
static unsigned racing_ports(void)
{
    unsigned ports = 0;
    for (int i = 0; i < MACHINES; i++) {
        const machine *m = &g_machine[i];
        if (m->car && g_tick - m->seen <= RECENT_TICKS && m->port >= 0 && !m->finished && !m->recorded)
            ports |= 1u << m->port;
    }
    return ports;
}

uint32_t fzgx_cpu_drive_tick(int all, int pilot, unsigned l_held)
{
    g_tick++;
    g_all = all != 0;
    g_pilot = pilot != 0;
    if (g_pilot)
        g_wanted ^= l_held & ~g_l_held & racing_ports();
    else {
        g_wanted = 0;
        for (int i = 0; i < MACHINES; i++) g_machine[i].pilot = 0;
    }
    g_l_held = l_held;

    if (g_all || g_pilot) fn_1_8176C((void *)after_input); /* each tick: a race that starts sets its own again */
    else if (g_installed) {
        fn_1_8176C((void *)fn_1_331EC);
        memset(g_machine, 0, sizeof g_machine);
    }
    g_installed = g_all || g_pilot;
    const uint32_t handed = g_handed;
    g_handed = 0;
    return handed;
}

unsigned fzgx_cpu_pilot_ports(void)
{
    unsigned ports = 0;
    for (int i = 0; i < MACHINES; i++)
        if (g_machine[i].pilot && !g_machine[i].finished) ports |= 1u << g_machine[i].port;
    return ports;
}
