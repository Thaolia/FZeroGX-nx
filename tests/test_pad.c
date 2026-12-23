/* Host tests for the PAD/SI layer (src/platform/pad/pad.c): snapshot to PADStatus (button bits,
 * sticks, triggers, errors), resets, rumble through both paths, the SI calls the SDK's steering
 * driver makes, the polling handlers, and scripted input (pad_script.c). */
#include "os_port.h"
#include "pad_port.h"
#include "pad_script.h"

#include <dolphin/os.h>
#include <dolphin/pad.h>
#include <dolphin/si.h>

#include <stdio.h>
#include <string.h>

BOOL PADInit(void);
u32 PADRead(PADStatus *status);
BOOL PADReset(u32 mask);
BOOL PADRecalibrate(u32 mask);
void PADSetAnalogMode(u32 mode);
void PADControlMotor(s32 chan, u32 command);
u32 SIProbe(s32 chan);
u32 SIGetStatus(s32 chan);
BOOL SIIsChanBusy(s32 chan);
void SISetCommand(s32 chan, u32 command);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long long _a = (long long)(a), _b = (long long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %lld (0x%llx), expected %lld (0x%llx)\n", __FILE__, __LINE__, #a, _a, _a, _b, _b); failures++; } } while (0)

static fzgx_pad_input g_fake[FZGX_PAD_PORTS];
static int g_samples;
static void fake_sample(fzgx_pad_input in[FZGX_PAD_PORTS])
{
    g_samples++;
    memcpy(in, g_fake, sizeof g_fake);
}

static int g_motor_calls, g_motor_port;
static bool g_motor_on;
static void fake_motor(int port, bool on) { g_motor_calls++; g_motor_port = port; g_motor_on = on; }

static char g_log[4096];
static void report(const char *text) { strncat(g_log, text, sizeof g_log - strlen(g_log) - 1); }

static PADStatus g_st[4];
static u32 read_pads(void) { return PADRead(g_st); }

static bool zeroed(const PADStatus *s)
{
    return s->button == 0 && s->stickX == 0 && s->stickY == 0 && s->substickX == 0 && s->substickY == 0 &&
           s->triggerLeft == 0 && s->triggerRight == 0 && s->analogA == 0 && s->analogB == 0;
}

/* port 0 connected and ready, holding in */
static PADStatus read_port0(const fzgx_pad_input *in)
{
    g_fake[0] = *in;
    g_fake[0].connected = true;
    read_pads();
    return g_st[0];
}

static void test_script_parse(void)
{
    fzgx_pad_step st[8];
    int bad = 0;
    const char *text = "# reach the menu\r\n\n  @Fze.Title.rel  # title code\n120 START\n30 a+down 2 # both\n\t0 B\n";
    EQ(fzgx_pad_script_parse(text, st, 8, &bad), 4);
    CHECK(strcmp(st[0].file, "Fze.Title.rel") == 0);
    CHECK(st[1].file[0] == 0);
    EQ(st[1].wait, 120); EQ(st[1].buttons, FZGX_PAD_IN_START); EQ(st[1].hold, 6);
    EQ(st[2].wait, 30); EQ(st[2].buttons, FZGX_PAD_IN_A | FZGX_PAD_IN_DOWN); EQ(st[2].hold, 2);
    EQ(st[3].wait, 0); EQ(st[3].buttons, FZGX_PAD_IN_B);
    EQ(st[2].every, 0);
    EQ(fzgx_pad_script_parse("240 A 1800 50 # pulses\n", st, 8, &bad), 1);
    EQ(st[0].wait, 240); EQ(st[0].hold, 1800); EQ(st[0].every, 50);
    EQ(fzgx_pad_script_parse("", st, 8, &bad), 0);

    static const char *const wrong[] = {
        "10 START\nSTART\n", "10 START\n10 FOO\n", "10 START\n10 A 0\n", "10 START\n10 A 3 4 5\n", "10 START\n10 A 3 0\n",
        "10 START\n10 A+\n", "10 START\n@\n", "10 START\n@a b\n", "10 START\n-1 A\n",
        "10 START\n@0123456789012345678901234567890123456789012345678\n",
    };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        bad = 0;
        EQ(fzgx_pad_script_parse(wrong[i], st, 8, &bad), -1);
        EQ(bad, 2);
    }
    bad = 0;
    EQ(fzgx_pad_script_parse("1 A\n2 B\n3 X\n", st, 2, &bad), -1); /* too many steps */
    EQ(bad, 3);
}

/* A step may name its port: the steps of all the ports follow one another, each pressing its own. */
static void test_script_ports(void)
{
    fzgx_pad_step st[8];
    int bad = 0, step;
    EQ(fzgx_pad_script_parse("1 A\nP2 0 START 2\n p3 1 B\nP5 1 A\n", st, 8, &bad), -1); /* ports are 1 to 4 */
    EQ(bad, 4);
    EQ(fzgx_pad_script_parse("1 A 1\nP2 0 START 2\n p3 1 B 1\n", st, 8, &bad), 3);
    EQ(st[0].port, 0); EQ(st[1].port, 1); EQ(st[2].port, 2);
    EQ(st[1].buttons, FZGX_PAD_IN_START); EQ(st[1].hold, 2);
    fzgx_pad_script_start(st, 3);
    EQ(fzgx_pad_script_ports(), 7);
    EQ(fzgx_pad_script_frame(&step), 0);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_A); EQ(fzgx_pad_script_port(), 0);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_START); EQ(fzgx_pad_script_port(), 1); EQ(step, 1);
    /* PADRead: the buttons go to port 2, and the three ports the script names are there. */
    fzgx_pad_input none = { 0 };
    read_port0(&none);
    read_pads();
    EQ(g_st[0].button, 0);
    EQ(g_st[1].button, 0x1000);
    EQ(g_st[2].err, 0);
    EQ(g_st[3].err, -1);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_START);
    EQ(fzgx_pad_script_frame(&step), 0);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_B); EQ(fzgx_pad_script_port(), 2);
    CHECK(!fzgx_pad_script_active());
    fzgx_pad_script_start(NULL, 0);
    EQ(fzgx_pad_script_ports(), 1);
}

/* CPU is not a button: the frame call gives it to the launcher, PADRead never sees it. */
static void test_script_cpu(void)
{
    fzgx_pad_step st[2];
    int bad = 0, step;
    EQ(fzgx_pad_script_parse("1 cpu 2\n0 A+CPU 1\n", st, 2, &bad), 2);
    EQ(st[0].buttons, FZGX_PAD_SCRIPT_CPU); EQ(st[0].hold, 2);
    fzgx_pad_script_start(st, 2);
    EQ(fzgx_pad_script_frame(&step), 0);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_SCRIPT_CPU); EQ(step, 0);
    EQ(fzgx_pad_script_buttons(), 0);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_SCRIPT_CPU);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_SCRIPT_CPU | FZGX_PAD_IN_A);
    EQ(fzgx_pad_script_buttons(), FZGX_PAD_IN_A);
    EQ(fzgx_pad_script_frame(&step), 0);
    fzgx_pad_script_start(NULL, 0);
}

/* NXL is the Switch's own L, no GameCube button: like CPU, only the launcher sees it. */
static void test_script_nxl(void)
{
    fzgx_pad_step st[2];
    int bad = 0, step;
    EQ(fzgx_pad_script_parse("0 nxl 1\n0 A+NXL 1\n", st, 2, &bad), 2);
    EQ(st[0].buttons, FZGX_PAD_SCRIPT_NXL);
    fzgx_pad_script_start(st, 2);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_SCRIPT_NXL);
    EQ(fzgx_pad_script_buttons(), 0);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_SCRIPT_NXL | FZGX_PAD_IN_A);
    EQ(fzgx_pad_script_buttons(), FZGX_PAD_IN_A);
    fzgx_pad_script_start(NULL, 0);
}

/* The example scripts shipped in assets/ must parse: one stops at SELECT MACHINE, the other goes
 * on to the race load and holds A. */
static int load_example(const char *path, fzgx_pad_step *st)
{
    static char text[4096];
    int bad = 0;
    FILE *f = fopen(path, "r");
    CHECK(f != NULL);
    if (!f) return -1;
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    return fzgx_pad_script_parse(text, st, FZGX_PAD_SCRIPT_MAX, &bad);
}

static void test_script_example(void)
{
    fzgx_pad_step st[FZGX_PAD_SCRIPT_MAX];
    EQ(load_example("assets/auto_input.example", st), 6);
    CHECK(strcmp(st[0].file, "fze.title.rel") == 0);
    EQ(st[1].wait, 650); EQ(st[1].buttons, FZGX_PAD_IN_START);
    EQ(load_example("assets/auto_input_race.example", st), 9);
    EQ(st[6].wait, 240); EQ(st[6].buttons, FZGX_PAD_IN_A); EQ(st[6].hold, 1800); EQ(st[6].every, 50);
    CHECK(strcmp(st[7].file, "init/race.gma") == 0);
    EQ(st[8].wait, 240); EQ(st[8].buttons, FZGX_PAD_IN_A); EQ(st[8].hold, 1800); EQ(st[8].every, 50);
    EQ(load_example("assets/auto_input_vs2.example", st), 33);
    EQ(st[5].port, 0); EQ(st[6].port, 1); EQ(st[6].buttons, FZGX_PAD_IN_A);
    EQ(load_example("assets/auto_input_vs_race.example", st), 29);
    EQ(st[20].buttons, FZGX_PAD_SCRIPT_CPU); EQ(st[20].wait, 900); EQ(st[20].hold, 60);
    EQ(st[21].buttons, FZGX_PAD_IN_START); EQ(st[27].buttons, FZGX_PAD_IN_LEFT); EQ(st[28].buttons, FZGX_PAD_IN_A);
}

/* Plays a script frame by frame: frames waited, buttons held, file steps and their window. */
static void test_script_play(void)
{
    fzgx_pad_step st[8];
    int bad, step;
    EQ(fzgx_pad_script_parse("2 A 3\n@sel.rel\n1 START 1\n@/b/\n@/c/\n0 X 1\n", st, 8, &bad), 6);
    fzgx_pad_script_start(st, 6);
    CHECK(fzgx_pad_script_active());
    EQ(fzgx_pad_script_frame(&step), 0); EQ(step, -1);
    EQ(fzgx_pad_script_frame(&step), 0); EQ(step, -1);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_A); EQ(step, 0);
    fzgx_pad_script_file_opened("/rel/fze.SEL.rel"); /* while A is held: counts for the next step */
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_A); EQ(step, -1);
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_A);
    EQ(fzgx_pad_script_frame(&step), 0); EQ(step, 1);  /* step 1 passes at once, step 2 waits 1 */
    fzgx_pad_script_file_opened("/c/x.bin");          /* two steps ahead: ignored */
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_START); EQ(step, 2);
    EQ(fzgx_pad_script_frame(&step), 0); EQ(step, -1); /* waits for /b/ */
    EQ(fzgx_pad_script_frame(&step), 0);
    fzgx_pad_script_file_opened("/a/x.bin");
    EQ(fzgx_pad_script_frame(&step), 0);
    fzgx_pad_script_file_opened("/B/y.bin");
    EQ(fzgx_pad_script_frame(&step), 0); EQ(step, 3);  /* /b/ seen, now waits for /c/ */
    CHECK(fzgx_pad_script_active());
    fzgx_pad_script_file_opened("/c/x.bin");
    EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_X); EQ(step, 5);
    CHECK(!fzgx_pad_script_active());
    EQ(fzgx_pad_script_frame(&step), 0); EQ(step, -1);
}

/* "every": a press of min(6, every / 2) frames at the start of each period, over `hold` frames. */
static void test_script_every(void)
{
    fzgx_pad_step st[2];
    int bad, step;
    EQ(fzgx_pad_script_parse("0 A 20 8\n", st, 2, &bad), 1);
    fzgx_pad_script_start(st, 1);
    for (int f = 0; f < 24; f++) {
        uint32_t want = f < 20 && f % 8 < 4 ? FZGX_PAD_IN_A : 0; /* press = min(6, 8 / 2) = 4 */
        EQ(fzgx_pad_script_frame(&step), want);
    }
    CHECK(!fzgx_pad_script_active());
    EQ(fzgx_pad_script_parse("0 B 4 1\n", st, 2, &bad), 1); /* every 1: a press of 1 frame, each frame */
    fzgx_pad_script_start(st, 1);
    for (int f = 0; f < 4; f++) EQ(fzgx_pad_script_frame(&step), FZGX_PAD_IN_B);
    fzgx_pad_script_start(NULL, 0);
}

/* Through PADRead: the script connects port 1 while it runs and ORs its buttons into the
 * backend's; several reads within one frame all see the same buttons. */
static void test_script_pad(void)
{
    fzgx_pad_step st[2];
    int bad, step;
    memset(g_fake, 0, sizeof g_fake);
    read_pads();
    EQ(g_st[0].err, -1);
    EQ(fzgx_pad_script_parse("1 START 2\n", st, 2, &bad), 1);
    fzgx_pad_script_start(st, 1);
    read_pads();
    EQ(g_st[0].err, -2); /* connected now: not ready first */
    read_pads(); EQ(g_st[0].err, 0); EQ(g_st[0].button, 0);
    fzgx_pad_script_frame(&step); /* the wait */
    g_fake[0].buttons = FZGX_PAD_IN_B; /* the backend's own buttons stay */
    fzgx_pad_script_frame(&step);
    EQ(step, 0);
    read_pads(); EQ(g_st[0].err, 0); EQ(g_st[0].button, 0x1200);
    read_pads(); EQ(g_st[0].button, 0x1200);
    fzgx_pad_script_frame(&step); /* the last held frame: the script is over but holds START */
    CHECK(!fzgx_pad_script_active());
    read_pads(); EQ(g_st[0].err, 0); EQ(g_st[0].button, 0x1200);
    fzgx_pad_script_frame(&step);
    read_pads(); EQ(g_st[0].err, -1); /* released, no controller in the backend */
    fzgx_pad_script_start(NULL, 0);
}

static void test_before_init(void)
{
    g_fake[0].connected = true;
    g_fake[0].buttons = FZGX_PAD_IN_A;
    EQ(read_pads(), 0);
    for (int i = 0; i < 4; i++) {
        EQ(g_st[i].err, -1);
        CHECK(zeroed(&g_st[i]));
    }
    EQ(SIProbe(0), 0x09000000); /* the SI sees the controller, the PAD library is not reading yet */
    CHECK(strstr(g_log, "pad: port 1 connected at ") != NULL);
}

static void test_ready_and_errors(void)
{
    memset(g_fake, 0, sizeof g_fake);
    read_pads(); /* everybody gone */
    CHECK(strstr(g_log, "pad: port 1 disconnected at ") != NULL);
    CHECK(PADInit());
    g_fake[0].connected = true;
    g_fake[0].buttons = FZGX_PAD_IN_B;
    g_fake[0].stick_x = 32767;
    g_fake[2].connected = true;
    g_fake[3].buttons = FZGX_PAD_IN_A; /* data on a port with nothing connected is ignored */
    g_fake[3].stick_x = 1000;
    g_fake[3].trigger_l = 200;
    EQ(read_pads(), 0); /* first read after a connection: origin not read yet */
    EQ(g_st[0].err, -2);
    CHECK(zeroed(&g_st[0]));
    EQ(g_st[1].err, -1);
    EQ(g_st[2].err, -2);
    EQ(g_st[3].err, -1);
    CHECK(zeroed(&g_st[3]));
    EQ(read_pads(), 0xA0000000);
    EQ(g_st[0].err, 0);
    EQ(g_st[0].button, 0x0200);
    EQ(g_st[0].stickX, 100);
    EQ(g_st[1].err, -1);
    EQ(g_st[2].err, 0);
    EQ(g_st[3].err, -1);
    CHECK(zeroed(&g_st[3]));

    /* PADRead samples by itself */
    int n = g_samples;
    g_fake[0].buttons = FZGX_PAD_IN_X;
    read_pads();
    EQ(g_samples, n + 1);
    EQ(g_st[0].button, 0x0400);

    /* reset and recalibrate: the masked connected ports read NOT_READY once */
    CHECK(PADReset(0x80000000));
    read_pads();
    EQ(g_st[0].err, -2);
    EQ(g_st[2].err, 0);
    read_pads();
    EQ(g_st[0].err, 0);
    CHECK(PADRecalibrate(0x20000000));
    read_pads();
    EQ(g_st[0].err, 0);
    EQ(g_st[2].err, -2);
    read_pads();
    EQ(g_st[2].err, 0);
    CHECK(PADReset(0x40000000)); /* the game resets empty ports every frame */
    read_pads();
    EQ(g_st[1].err, -1);
    PADSetAnalogMode(3);
    read_pads();
    EQ(g_st[0].err, 0);
    EQ(g_st[0].button, 0x0400);
}

static void test_buttons(void)
{
    static const struct { u32 in; u16 out; } map[] = {
        { FZGX_PAD_IN_LEFT, 0x0001 }, { FZGX_PAD_IN_RIGHT, 0x0002 }, { FZGX_PAD_IN_DOWN, 0x0004 },
        { FZGX_PAD_IN_UP, 0x0008 },   { FZGX_PAD_IN_Z, 0x0010 },     { FZGX_PAD_IN_R, 0x0020 },
        { FZGX_PAD_IN_L, 0x0040 },    { FZGX_PAD_IN_A, 0x0100 },     { FZGX_PAD_IN_B, 0x0200 },
        { FZGX_PAD_IN_X, 0x0400 },    { FZGX_PAD_IN_Y, 0x0800 },     { FZGX_PAD_IN_START, 0x1000 },
    };
    fzgx_pad_input in = { 0 };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) {
        in.buttons = map[i].in;
        PADStatus s = read_port0(&in);
        if (s.button != map[i].out) fprintf(stderr, "button %zu: 0x%04x\n", i, s.button);
        EQ(s.button, map[i].out);
        EQ(s.triggerLeft, 0); /* a digital bit alone moves no trigger */
    }
    in.buttons = 0xFFF;
    EQ(read_port0(&in).button, 0x1F7F); /* never the "use origin" bit 0x0080 */
    in.buttons = 0xFFFFF000; /* unknown inputs */
    EQ(read_port0(&in).button, 0);
}

/* With the latch, PADRead returns the sample of the last poll: two reads of a tick see the same pad. */
static void test_latched(void)
{
    fzgx_pad_input in = { 0 };
    in.buttons = FZGX_PAD_IN_A;
    EQ(read_port0(&in).button, 0x0100);
    fzgx_pad_set_latched(1);
    in.buttons = FZGX_PAD_IN_B;
    EQ(read_port0(&in).button, 0x0100); /* the backend moved, the latch did not */
    fzgx_pad_poll();
    EQ(read_port0(&in).button, 0x0200);
    in.buttons = FZGX_PAD_IN_X;
    EQ(read_port0(&in).button, 0x0200);
    fzgx_pad_set_latched(0);
    EQ(read_port0(&in).button, 0x0400);
}

static fzgx_pad_input g_mine;
static int g_exchanges;
static void fake_exchange(const fzgx_pad_input *mine, fzgx_pad_input in[FZGX_PAD_PORTS])
{
    for (int i = 0; i < FZGX_PAD_PORTS; i++) CHECK(!in[i].connected && !in[i].buttons);
    g_exchanges++;
    g_mine = *mine;
    in[0].connected = in[1].connected = true;
    in[0].buttons = FZGX_PAD_IN_X;
    in[1].buttons = FZGX_PAD_IN_Y;
}

/* Online play: the game sees what the exchange gives, the exchange what this console's player holds. */
static void test_exchange(void)
{
    memset(g_fake, 0, sizeof g_fake);
    fzgx_pad_set_latched(1);
    fzgx_pad_poll(); /* nothing connected here */
    fzgx_pad_set_exchange(1, fake_exchange);
    g_fake[0].buttons = FZGX_PAD_IN_B;
    g_fake[0].stick_x = 1234;
    g_fake[1].connected = true; /* a second controller here does not play */
    g_fake[1].buttons = FZGX_PAD_IN_START;
    fzgx_pad_poll();
    CHECK(g_mine.connected); /* unplugged or not, this console's player stays in the game */
    EQ(g_mine.buttons, FZGX_PAD_IN_B);
    EQ(g_mine.stick_x, 1234);
    read_pads(); /* newly connected: not ready once */
    read_pads();
    EQ(g_exchanges, 1); /* one a tick, however often the game reads */
    EQ(g_st[0].button, 0x0400);
    EQ(g_st[1].button, 0x0800);
    EQ(g_st[2].err, -1);

    /* a script's buttons reach the exchange for this console's port only */
    fzgx_pad_step st[4];
    int bad = 0, step;
    EQ(fzgx_pad_script_parse("0 A 1\nP2 0 Z 1\n", st, 4, &bad), 2);
    fzgx_pad_script_start(st, 2);
    fzgx_pad_script_frame(&step);
    fzgx_pad_poll();
    EQ(g_mine.buttons, FZGX_PAD_IN_B);
    fzgx_pad_script_frame(&step);
    fzgx_pad_poll();
    EQ(g_mine.buttons, FZGX_PAD_IN_B | FZGX_PAD_IN_Z);
    fzgx_pad_script_start(NULL, 0);

    /* port 2 is this console's: its rumble shakes the first controller here, port 1's nothing */
    g_motor_calls = 0;
    PADControlMotor(0, 1);
    EQ(g_motor_calls, 0);
    PADControlMotor(1, 1);
    EQ(g_motor_calls, 1); EQ(g_motor_port, 0); CHECK(g_motor_on);
    PADControlMotor(1, 0);
    EQ(g_motor_calls, 2); EQ(g_motor_port, 0); CHECK(!g_motor_on);
    PADControlMotor(0, 0);

    fzgx_pad_set_exchange(0, NULL);
    memset(g_fake, 0, sizeof g_fake);
    fzgx_pad_poll();
    read_pads();
    for (int i = 0; i < 4; i++) EQ(g_st[i].err, -1);
    fzgx_pad_set_latched(0);
}

static void test_sticks_triggers(void)
{
    static const struct { int16_t in; s8 out; } axes[] = {
        { 0, 0 },        { 163, 0 },       { 164, 1 },       { -163, 0 },     { -164, -1 },
        { 16384, 50 },   { -16384, -50 },  { 32767, 100 },   { -32767, -100 }, { -32768, -100 },
        { 32603, 99 },   { 32604, 100 },   { 491, 1 },       { 492, 2 },
    };
    fzgx_pad_input in = { 0 };
    for (size_t i = 0; i < sizeof axes / sizeof axes[0]; i++) {
        in.stick_x = axes[i].in;
        in.stick_y = (int16_t)-axes[i].in;
        in.substick_x = axes[i].in;
        in.substick_y = 0;
        PADStatus s = read_port0(&in);
        if (s.stickX != axes[i].out) fprintf(stderr, "axis %d -> %d\n", axes[i].in, s.stickX);
        EQ(s.stickX, axes[i].out);
        EQ(s.substickX, axes[i].out);
        EQ(s.substickY, 0);
        if (axes[i].in != -32768) EQ(s.stickY, -axes[i].out);
    }
    /* each axis lands in its own field */
    in = (fzgx_pad_input){ 0 };
    in.stick_y = 32767;
    PADStatus s = read_port0(&in);
    EQ(s.stickX, 0); EQ(s.stickY, 100); EQ(s.substickX, 0); EQ(s.substickY, 0);
    in = (fzgx_pad_input){ 0 };
    in.substick_y = -32767;
    s = read_port0(&in);
    EQ(s.stickX, 0); EQ(s.stickY, 0); EQ(s.substickX, 0); EQ(s.substickY, -100);

    static const uint8_t trig[] = { 0, 1, 30, 128, 254, 255 };
    for (size_t i = 0; i < sizeof trig; i++) {
        in = (fzgx_pad_input){ 0 };
        in.trigger_l = trig[i];
        in.trigger_r = (uint8_t)(255 - trig[i]);
        s = read_port0(&in);
        EQ(s.triggerLeft, trig[i]);
        EQ(s.triggerRight, 255 - trig[i]);
        EQ(s.analogA, 0);
        EQ(s.analogB, 0);
        EQ(s.button, 0);
    }
}

static void test_motor(void)
{
    memset(g_fake, 0, sizeof g_fake);
    g_fake[0].connected = true;
    read_pads();
    read_pads();
    g_motor_calls = 0;
    PADControlMotor(0, 1);
    EQ(g_motor_calls, 1); EQ(g_motor_port, 0); CHECK(g_motor_on);
    PADControlMotor(0, 1); /* the game repeats it every frame: no new host call */
    EQ(g_motor_calls, 1);
    PADControlMotor(0, 2);
    EQ(g_motor_calls, 2); CHECK(!g_motor_on);
    PADControlMotor(0, 0);
    EQ(g_motor_calls, 2);
    PADControlMotor(0, 1);
    PADControlMotor(0, 0);
    EQ(g_motor_calls, 4); CHECK(!g_motor_on);
    PADControlMotor(1, 1); /* nothing on port 2 */
    PADControlMotor(4, 1);
    PADControlMotor(-1, 1);
    EQ(g_motor_calls, 4);

    /* a controller that leaves while rumbling comes back still */
    PADControlMotor(0, 1);
    EQ(g_motor_calls, 5);
    g_fake[0].connected = false;
    read_pads();
    g_fake[0].connected = true;
    read_pads();
    PADControlMotor(0, 1);
    EQ(g_motor_calls, 6); CHECK(g_motor_on);

    /* the SI path: a standard controller's poll command, motor bits low */
    SISetCommand(0, 0x400300);
    EQ(g_motor_calls, 6); /* nothing before the transfer */
    SITransferCommands();
    EQ(g_motor_calls, 7); CHECK(!g_motor_on);
    SISetCommand(0, 0x400301);
    SITransferCommands();
    EQ(g_motor_calls, 8); CHECK(g_motor_on);
    SITransferCommands(); /* nothing pending */
    EQ(g_motor_calls, 8);
    SISetCommand(0, 0x300680); /* steering wheel force feedback: no device */
    SITransferCommands();
    EQ(g_motor_calls, 8); CHECK(g_motor_on);
    SISetCommand(0, 0x400302);
    SITransferCommands();
    EQ(g_motor_calls, 9); CHECK(!g_motor_on);
}

static s32 g_type_chan = -9;
static u32 g_type;
static void type_cb(s32 chan, u32 type) { g_type_chan = chan; g_type = type; }

static s32 g_xfer_chan = -9;
static u32 g_xfer_sr = 0xDEAD;
static void xfer_cb(s32 chan, u32 sr, OSContext *ctx) { g_xfer_chan = chan; g_xfer_sr = sr; CHECK(ctx != NULL); }

static void test_si(void)
{
    memset(g_fake, 0, sizeof g_fake);
    g_fake[1].connected = true;
    read_pads();
    EQ(SIProbe(0), 0x08);
    EQ(SIProbe(1), 0x09000000);
    EQ(SIProbe(4), 0x08);
    EQ(SIGetTypeAsync(1, type_cb), 0x09000000);
    EQ(g_type_chan, 1); EQ(g_type, 0x09000000); /* called before returning */
    EQ(SIGetTypeAsync(3, type_cb), 0x08);
    EQ(g_type_chan, 3); EQ(g_type, 0x08);
    CHECK(!SIIsChanBusy(1));

    u32 resp[2] = { 0xAAAAAAAA, 0xBBBBBBBB };
    /* not polled: connected, but no response */
    EQ(SIDisablePolling(0xF0000000), 0);
    fzgx_pad_poll();
    EQ(SIGetStatus(1), 0);
    CHECK(!SIGetResponse(1, resp));
    EQ(resp[0], 0xAAAAAAAA);
    EQ(SIGetStatus(0), 0x08);

    EQ(SIEnablePolling(0x40000000), 0x40000000);
    EQ(SIEnablePolling(0x80000000 | 0x00FFFFFF), 0xC0000000);
    g_fake[1].buttons = FZGX_PAD_IN_START | FZGX_PAD_IN_A | FZGX_PAD_IN_L | FZGX_PAD_IN_LEFT;
    g_fake[1].stick_x = 32767;
    g_fake[1].stick_y = -16384;
    g_fake[1].substick_x = -32768;
    g_fake[1].substick_y = 164;
    g_fake[1].trigger_l = 0x12;
    g_fake[1].trigger_r = 0xFE;
    fzgx_pad_poll();
    EQ(SIGetStatus(1), 0x20);
    EQ(SIGetStatus(0), 0x08); /* polled, but nothing there */
    CHECK(!SIGetResponse(0, resp));
    CHECK(SIGetResponse(1, resp));
    EQ(resp[0], (0x1141u | 0x0080u) << 16 | (0x80 + 100) << 8 | (0x80 - 50));
    EQ(resp[1], (u32)(0x80 - 100) << 24 | (0x80 + 1) << 16 | 0x12 << 8 | 0xFE);
    EQ(SIGetStatus(1), 0); /* read once per poll */
    CHECK(!SIGetResponse(1, resp));
    read_pads(); /* PADRead's sample refreshes it too, and both paths agree */
    EQ(g_st[1].button, 0x1141);
    EQ(g_st[1].stickX, 100);
    CHECK(SIGetResponse(1, resp));
    EQ(resp[0] >> 16, 0x11C1);
    EQ(SIDisablePolling(0x40000000), 0x80000000);
    fzgx_pad_poll();
    CHECK(!SIGetResponse(1, resp));

    /* type/reset command: a controller answers its type, nothing else answers */
    u8 cmd = 0x00, in[3] = { 0 };
    CHECK(SITransfer(1, &cmd, 1, in, 3, xfer_cb, 0));
    EQ(g_xfer_chan, 1); EQ(g_xfer_sr, 0);
    EQ(in[0], 0x09); EQ(in[1], 0x00); EQ(in[2], 0x00);
    cmd = 0xFF;
    memset(in, 0x55, sizeof in);
    CHECK(SITransfer(1, &cmd, 1, in, 3, xfer_cb, 0));
    EQ(g_xfer_sr, 0); EQ(in[0], 0x09);
    memset(in, 0x55, sizeof in);
    CHECK(SITransfer(0, &cmd, 1, in, 3, xfer_cb, 0));
    EQ(g_xfer_chan, 0); EQ(g_xfer_sr, 0x08); EQ(in[0], 0x55);
    cmd = 0x41; /* origin: not modelled */
    CHECK(SITransfer(1, &cmd, 1, in, 3, xfer_cb, 0));
    EQ(g_xfer_sr, 0x08); EQ(in[0], 0x55);
    CHECK(!SITransfer(4, &cmd, 1, in, 3, xfer_cb, 0));
}

static int g_calls[5];
static __OSInterrupt g_irq;
static void h0(__OSInterrupt i, OSContext *c) { g_calls[0]++; g_irq = i; CHECK(c != NULL); }
static void h1(__OSInterrupt i, OSContext *c) { (void)i; (void)c; g_calls[1]++; }
static void h2(__OSInterrupt i, OSContext *c) { (void)i; (void)c; g_calls[2]++; }
static void h3(__OSInterrupt i, OSContext *c) { (void)i; (void)c; g_calls[3]++; }
static void h4(__OSInterrupt i, OSContext *c) { (void)i; (void)c; g_calls[4]++; }

static void test_polling_handlers(void)
{
    fzgx_pad_poll();
    CHECK(SIRegisterPollingHandler(h0));
    CHECK(SIRegisterPollingHandler(h0)); /* already there: one slot */
    CHECK(SIRegisterPollingHandler(h1));
    CHECK(SIRegisterPollingHandler(h2));
    CHECK(SIRegisterPollingHandler(h3));
    CHECK(!SIRegisterPollingHandler(h4)); /* four slots */
    int n = g_samples;
    fzgx_pad_poll();
    EQ(g_samples, n + 1);
    EQ(g_calls[0], 1); EQ(g_calls[1], 1); EQ(g_calls[2], 1); EQ(g_calls[3], 1); EQ(g_calls[4], 0);
    EQ(g_irq, 20);
    read_pads(); /* PADRead runs no handler */
    EQ(g_calls[0], 1);
    CHECK(SIUnregisterPollingHandler(h0));
    CHECK(!SIUnregisterPollingHandler(h0));
    CHECK(!SIUnregisterPollingHandler(h4));
    CHECK(SIRegisterPollingHandler(h4)); /* the freed slot */
    fzgx_pad_poll();
    EQ(g_calls[0], 1); EQ(g_calls[1], 2); EQ(g_calls[4], 1);
}


int main(void)
{
    static u8 arena[1 << 12];
    fzgx_os_init(arena, sizeof arena, 0);
    fzgx_os_set_report(report);
    fzgx_pad_set_backend(fake_sample, fake_motor);

    test_before_init();
    test_ready_and_errors();
    test_buttons();
    test_latched();
    test_script_ports();
    test_script_cpu();
    test_script_nxl();
    test_sticks_triggers();
    test_motor();
    test_si();
    test_polling_handlers();
    test_script_parse();
    test_script_example();
    test_script_play();
    test_script_every();
    test_script_pad();
    test_exchange();

    /* no backend: nothing connected anywhere */
    fzgx_pad_set_backend(NULL, NULL);
    read_pads();
    for (int i = 0; i < 4; i++) EQ(g_st[i].err, -1);
    EQ(SIProbe(1), 0x08);

    if (failures) {
        fprintf(stderr, "%s", g_log);
        return 1;
    }
    puts("test_pad: OK");
    return 0;
}
