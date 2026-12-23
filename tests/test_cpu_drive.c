/* cpu_drive.c with the game's side stubbed: the callback the race calls for each machine, and the handover. */
#include <stdio.h>
#include <string.h>

#include "cpu_drive.h"
#include "types.h"
#include "game/main_rel/car_types.h"

static int g_failed;
#define EQ(a, b) do { long long a_ = (long long)(a), b_ = (long long)(b); if (a_ != b_) { \
    printf("%s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, a_, b_); g_failed++; } } while (0)

typedef void (*car_fn)(CarBody *);
static car_fn g_callback;
static int g_own, g_handed, g_heap_full;
void fn_1_8176C(void *value) { g_callback = (car_fn)value; }
void fn_1_331EC(CarBody *car) { (void)car; g_own++; }
void fn_1_8D894(CarBody *car)
{
    EQ((s8)car->unk_474 != -1, 1); /* the real one indexes two tables with the port */
    g_handed++;
    if (g_heap_full) return;
    car->unk_0 |= 0x04000000;
    car->unk_474 = -1;
}

int main(void)
{
    static CarBody cars[3];
    for (int i = 0; i < 3; i++) { cars[i].index = (s16)i; cars[i].unk_474 = i < 2 ? i : -1; }
    cars[2].unk_0 = 0x04000000; /* a computer's machine from the start */
    g_callback = fn_1_331EC;

    EQ(fzgx_cpu_drive_tick(0), 0);
    EQ(g_callback == fn_1_331EC, 1); /* never asked for: the game's callback is not touched */
    g_callback = NULL;
    EQ(fzgx_cpu_drive_tick(0), 0);
    EQ(g_callback == NULL, 1);

    g_callback = fn_1_331EC;
    cars[0].unk_0 = 0x80; /* the game ignores the controller: not yet */
    EQ(fzgx_cpu_drive_tick(1), 0);
    for (int i = 0; i < 3; i++) g_callback(&cars[i]);
    EQ(g_own, 3); /* the game's own callback still runs, for every machine */
    EQ(g_handed, 1);
    EQ(fzgx_cpu_drive_tick(1), 1u << 1);
    cars[0].unk_0 = 0;
    for (int i = 0; i < 3; i++) g_callback(&cars[i]);
    EQ(g_handed, 2); /* a machine is handed over once */
    EQ(fzgx_cpu_drive_tick(1), 1u << 0);
    EQ(fzgx_cpu_drive_tick(1), 0);
    EQ(fzgx_cpu_drive_tick(0), 0);
    EQ(g_callback == fn_1_331EC, 1);

    g_heap_full = 1; /* the game could not allocate the driver: nothing is reported */
    cars[1].unk_0 = 0; cars[1].unk_474 = 1;
    fzgx_cpu_drive_tick(1);
    g_callback(&cars[1]);
    EQ(fzgx_cpu_drive_tick(0), 0);
    puts(g_failed ? "test_cpu_drive: FAILED" : "test_cpu_drive: OK");
    return g_failed != 0;
}
