#include "cpu_drive.h"

#include <stddef.h>

#include "types.h"
#include "game/main_rel/car_types.h"

extern void fn_1_8176C(void *callback); /* car.c: what each machine's input step (fn_1_83858) calls at its end */
extern void fn_1_331EC(CarBody *car);   /* game.c: the callback the race sets, the only one the game has */
extern void fn_1_8D894(CarBody *car);   /* car.c: the machine's driver becomes the computer */

enum { CAR_NO_INPUT = 0x80, CAR_CPU = 0x04000000 }; /* CarBody.unk_0 */

static int g_installed;
static uint32_t g_handed;

/* In the input step's own place, after the game's callback: the race's task list and heap are the current ones. */
static void after_input(CarBody *car)
{
    fn_1_331EC(car);
    if ((car->unk_0 & (CAR_NO_INPUT | CAR_CPU)) || car->unk_474 == -1) return;
    fn_1_8D894(car);
    if ((car->unk_0 & CAR_CPU) && car->index >= 0 && car->index < 32) g_handed |= 1u << car->index;
}

uint32_t fzgx_cpu_drive_tick(int on)
{
    if (on) fn_1_8176C((void *)after_input); /* each tick: a race that starts sets its own again */
    else if (g_installed) fn_1_8176C((void *)fn_1_331EC);
    g_installed = on != 0;
    const uint32_t handed = g_handed;
    g_handed = 0;
    return handed;
}
