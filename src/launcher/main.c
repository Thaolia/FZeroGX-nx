/* FZeroGX-nx launcher: pick a disc and the display settings, make sure the memory card
 * exists, then hand over to the game in the same process. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include <switch.h>

#include "config.h"
#include "discscan.h"
#include "fzgx_debug.h"
#include "gcmc.h"
#include "gx_dk.h"
#include "launch.h"
#include "log.h"
#include "log_rotate.h"
#include "quit_hold.h"
#include "ui.h"

#define ROOT "sdmc:/switch/fzerogx"
#define CONFIG_PATH ROOT "/config.ini"
#define KEEP_LOGS_MAX 40            /* logs kept by the keep_logs option; the oldest goes after that */
#define KEEP_LOGS_MIN_BYTES 8192    /* a log under this size (a visit to the menu, no game) is not kept */
#define LOG_PATH ROOT "/fzerogx.log"
#define SKIP_MENU_PATH ROOT "/skip_menu"
#define GX_SELFTEST_PATH ROOT "/gx_selftest"
#define GX_CAPTURE_PATH ROOT "/gx_selftest.ppm"

#define GC_TICKS_PER_SEC 40500000ull  /* GameCube OS timer: bus clock / 4 */
#define SECS_1970_TO_2000 946684800ull

enum { ROW_DISC, ROW_ASPECT, ROW_REFRESH, ROW_CARD_SIZE, ROW_CLOCKS, ROW_FRAME_SKIP, ROW_CONTROLLERS, ROW_DEBUG, ROW_START, ROW_COUNT };
/* The debug view: one row per option with a state of its own (fzgx_debug.h), then the settings that only
 * matter when looking for a fault, then the way back. */
enum { DROW_FPS = FZGX_DBG_COUNT, DROW_AUDIO, DROW_EFB, DROW_BACK, DROW_COUNT };
enum { VIEW_MAIN, VIEW_DEBUG };

static const int CARD_SIZES[] = { 59, 123, 251, 507, 1019, 2043 };
#define CARD_SIZE_COUNT ((int)(sizeof CARD_SIZES / sizeof CARD_SIZES[0]))

typedef struct menu {
    fzgx_config cfg;
    fzgx_disc discs[FZGX_MAX_DISCS];
    int ndiscs;
    int disc;
    int row;
    int view;           /* VIEW_* */
    int drow;           /* the selected row of the debug view */
    char card_path[FZGX_PATH_MAX];
    int card_state;     /* 1 present and valid, 0 missing, <0 GCMC_E_* */
    int card_blocks, card_free;
    char message[160];
    char players[200];  /* the controllers of players 1 to 4 as the console reports them (players_text) */
} menu;

/* The four players the game reads (pad_nx.c has the same ids): what each one holds now. */
static PadState g_players[4];

static void players_init(void)
{
    padInitialize(&g_players[0], HidNpadIdType_No1, HidNpadIdType_Handheld);
    padInitialize(&g_players[1], HidNpadIdType_No2);
    padInitialize(&g_players[2], HidNpadIdType_No3);
    padInitialize(&g_players[3], HidNpadIdType_No4);
}

static const char *controller_name(u32 style)
{
    if (style & HidNpadStyleTag_NpadFullKey) return "Pro";
    if (style & HidNpadStyleTag_NpadHandheld) return "handheld";
    if (style & HidNpadStyleTag_NpadJoyDual) return "Joy-Con pair";
    if (style & HidNpadStyleTag_NpadJoyLeft) return "Joy-Con L";
    if (style & HidNpadStyleTag_NpadJoyRight) return "Joy-Con R";
    if (style & HidNpadStyleTag_NpadGc) return "GC pad";
    return "pad";
}

static void players_text(char *buf, size_t size)
{
    size_t n = 0;
    buf[0] = 0;
    for (int i = 0; i < 4 && n < size; i++) {
        padUpdate(&g_players[i]);
        n += (size_t)snprintf(buf + n, size - n, "%sP%d %s", i ? "   " : "", i + 1,
                              padIsConnected(&g_players[i]) ? controller_name(padGetStyleSet(&g_players[i])) : "-");
    }
}

/* The console's own Controller applet: it connects and pairs the controllers and gives each player one (a pair of
 * Joy-Cons, or one Joy-Con each). The game's players 2 to 4 are the ones it assigns. */
static void open_controller_applet(menu *m)
{
    HidLaControllerSupportArg arg;
    hidLaCreateControllerSupportArg(&arg);
    arg.hdr.player_count_min = 1;
    arg.hdr.player_count_max = 4;
    arg.hdr.enable_take_over_connection = 1;
    arg.hdr.enable_left_justify = 1;
    arg.hdr.enable_permit_joy_dual = 1;
    HidLaControllerSupportResultInfo info;
    memset(&info, 0, sizeof info);
    Result rc = hidLaShowControllerSupport(&info, &arg);
    if (R_FAILED(rc)) {
        fzgx_log("controllers: the Controller applet failed (0x%x)", (unsigned)rc);
        snprintf(m->message, sizeof m->message, "The Controller applet did not open (error 0x%x).", (unsigned)rc);
    } else {
        fzgx_log("controllers: the Controller applet closed, %d player(s)", (int)info.player_count);
    }
    players_text(m->players, sizeof m->players);
    fzgx_log("controllers: %s", m->players);
}

/* Both buffers are FZGX_PATH_MAX long; a plain bounded copy keeps gcc's -Wrestrict quiet when
 * source and destination are fields of the same struct. */
static void copy_path(char dst[FZGX_PATH_MAX], const char *src)
{
    size_t n = strnlen(src, FZGX_PATH_MAX - 1);
    memcpy(dst, src, n);
    dst[n] = 0;
}

static int is_pal(const fzgx_disc *d) { return d->game_id[3] == 'P'; }

static void card_refresh(menu *m)
{
    m->card_state = 0;
    m->card_path[0] = 0;
    if (m->ndiscs == 0) return;
    snprintf(m->card_path, sizeof m->card_path, ROOT "/MemoryCardA.%s.raw", fzgx_region(m->discs[m->disc].game_id));
    gcmc mc;
    int rc = gcmc_load(&mc, m->card_path, NULL);
    if (rc == GCMC_E_IO && errno == ENOENT) return;
    if (rc != GCMC_OK) {
        m->card_state = rc;
        return;
    }
    m->card_state = 1;
    m->card_blocks = gcmc_size_mbits(&mc) * 16 - 5;
    gcmc_free_blocks(&mc, &m->card_free, NULL);
    gcmc_free(&mc);
}

static int card_create(const menu *m)
{
    gcmc mc;
    uint64_t secs = (uint64_t)time(NULL);
    uint64_t gc_time = (secs > SECS_1970_TO_2000 ? secs - SECS_1970_TO_2000 : 0) * GC_TICKS_PER_SEC;
    uint16_t encoding = m->discs[m->disc].game_id[3] == 'J' ? 1 : 0;
    int rc = gcmc_format(&mc, (uint16_t)fzgx_memcard_mbits(m->cfg.memcard_blocks), encoding, gc_time);
    if (rc == GCMC_OK) rc = gcmc_save(&mc, m->card_path);
    gcmc_free(&mc);
    fzgx_log("memcard: created %s (%d blocks): %d", m->card_path, m->cfg.memcard_blocks, rc);
    return rc;
}

/* Minus held for QUIT_HOLD_S seconds quits the app, from the menus and from the game. g_quit_left_ms is what is left of the
 * hold (-1 when Minus is up): the menus show it as a box on the text screen, the game as an overlay on the picture (gx_dk.c). */
#define QUIT_HOLD_S 3
static volatile int g_quit_left_ms = -1;

#define POPUP_ROW 31
#define POPUP_BAR 50
#define POPUP_INNER (POPUP_BAR + 6)

static void popup_border(int row)
{
    char line[POPUP_INNER + 1];
    memset(line, '-', POPUP_INNER);
    line[POPUP_INNER] = 0;
    printf(CONSOLE_ESC(%d;3H) "+%s+", row, line);
}

/* The box under the menu while Minus is held (a bar of one cell per tenth of the delay), or blanks over it once it is up. */
static void draw_quit_popup(void)
{
    int left = g_quit_left_ms;
    if (left < 0) {
        for (int r = 0; r < 5; r++) printf(CONSOLE_ESC(%d;3H) "%*s", POPUP_ROW + r, POPUP_INNER + 2, "");
        return;
    }
    int total = QUIT_HOLD_S * 1000;
    int full = POPUP_BAR * (total - (left > total ? total : left)) / total;
    char text[POPUP_INNER + 1];
    snprintf(text, sizeof text, "  Quitting in %d s  (let go of Minus to cancel)", (left + 999) / 1000);
    printf(CONSOLE_YELLOW);
    popup_border(POPUP_ROW);
    printf(CONSOLE_ESC(%d;3H) "|%-*s|", POPUP_ROW + 1, POPUP_INNER, text);
    printf(CONSOLE_ESC(%d;3H) "|  [", POPUP_ROW + 2);
    for (int i = 0; i < POPUP_BAR; i++) putchar(i < full ? '#' : '.');
    printf("]  |");
    popup_border(POPUP_ROW + 3);
    printf(CONSOLE_RESET);
}

static void draw(const menu *m)
{
    printf(CONSOLE_ESC(2J) CONSOLE_ESC(0m));
    printf(CONSOLE_ESC(2;3H) CONSOLE_WHITE "FZeroGX-nx" CONSOLE_RESET "  native port launcher");
    printf(CONSOLE_ESC(3;3H) "Up/Down: select   Left/Right: change   A: confirm   +: quit");

    const char *labels[ROW_COUNT] = { "Disc", "Aspect", "Refresh", "New card size", "Clocks", "Frame skip", "Controllers", "Debug options", "Start" };
    char value[ROW_COUNT][200];
    if (m->ndiscs == 0) {
        snprintf(value[ROW_DISC], sizeof value[0], "none found in " ROOT);
    } else {
        const fzgx_disc *d = &m->discs[m->disc];
        const char *slash = strrchr(d->path, '/');
        snprintf(value[ROW_DISC], sizeof value[0], "%s %s rev %u  (%s %s%s)  %d/%d", d->game_id,
                 fzgx_region(d->game_id), d->revision, d->kind == FZGX_DISC_FOLDER ? "folder" : "image",
                 slash ? slash + 1 : d->path, d->has_le ? ", LE data" : "", m->disc + 1, m->ndiscs);
    }
    snprintf(value[ROW_ASPECT], sizeof value[0], "%s", fzgx_aspect_name(m->cfg.aspect));
    if (m->ndiscs && is_pal(&m->discs[m->disc]))
        snprintf(value[ROW_REFRESH], sizeof value[0], "%d Hz", m->cfg.refresh_hz);
    else
        snprintf(value[ROW_REFRESH], sizeof value[0], "60 Hz (NTSC disc)");
    snprintf(value[ROW_CARD_SIZE], sizeof value[0], "%d blocks%s", m->cfg.memcard_blocks,
             m->card_state == 1 ? " (card exists, not used)" : "");
    snprintf(value[ROW_CLOCKS], sizeof value[0], "%s", m->cfg.overclock ? "boost (CPU 1785 MHz, GPU 768 MHz)" : "system default");
    static const char *const SKIP_TEXT[FZGX_SKIP_COUNT] = {
        "off (every frame drawn)",
        "auto (skips drawing when behind, keeps 60 ticks/s)",
        "half (draws 1 frame of 2: 30 images/s)",
        "third (draws 1 frame of 3: 20 images/s)" };
    snprintf(value[ROW_FRAME_SKIP], sizeof value[0], "%s", SKIP_TEXT[m->cfg.frame_skip]);
    snprintf(value[ROW_CONTROLLERS], sizeof value[0], "%s", m->players);
    int dbg_on = 0;
    for (int i = 0; i < FZGX_DBG_COUNT; i++) dbg_on += m->cfg.debug[i] != FZGX_DBG_OFF;
    snprintf(value[ROW_DEBUG], sizeof value[0], "press A to open (%d on)", dbg_on);
    snprintf(value[ROW_START], sizeof value[0], "%s", m->ndiscs ? "press A" : "no disc");

    for (int i = 0; i < ROW_COUNT; i++) {
        printf(CONSOLE_ESC(%d;3H), 6 + 2 * i);
        if (i == m->row) printf(CONSOLE_ESC(7m));
        printf(" %-14s ", labels[i]);
        printf(CONSOLE_RESET "  %s", value[i]);
    }

    printf(CONSOLE_ESC(23;3H) "Memory card A: ");
    if (!m->card_path[0]) printf("-");
    else if (m->card_state == 1) printf("%s  %d blocks, %d free", m->card_path, m->card_blocks, m->card_free);
    else if (m->card_state == 0) printf("%s  missing, created at start", m->card_path);
    else printf(CONSOLE_RED "%s  unreadable (error %d), not touched" CONSOLE_RESET, m->card_path, m->card_state);

    printf(CONSOLE_ESC(24;3H) "Controllers: A opens the console's own screen to give each player (2 to 4) a pad or a Joy-Con.");
    printf(CONSOLE_ESC(25;3H) "Discs: " ROOT "/disc/<ID>/ (fzgx_disc.py extract) or *.iso / *.gcm");
    if (m->message[0]) printf(CONSOLE_ESC(28;3H) CONSOLE_YELLOW "%s" CONSOLE_RESET, m->message);
    if (g_quit_left_ms >= 0) draw_quit_popup();
    fzgx_ui_present();
}

static const char *debug_value(const menu *m, int row, char *buf, size_t size)
{
    if (row < FZGX_DBG_COUNT) {
        static const char *const TEXT[FZGX_DBG_MODES] = { "off", "next run only", "always" };
        return TEXT[m->cfg.debug[row]];
    }
    switch (row) {
    case DROW_FPS: return m->cfg.show_fps ? "on" : "off";
    case DROW_AUDIO: return m->cfg.audio ? "on" : "off (the game runs silent)";
    case DROW_EFB:
        snprintf(buf, size, "%d (%s)", m->cfg.efb_scale, m->cfg.efb_scale == 2 ? "full size" : "a quarter of the pixels");
        return buf;
    default: return "";
    }
}

static void draw_debug(const menu *m)
{
    printf(CONSOLE_ESC(2J) CONSOLE_ESC(0m));
    printf(CONSOLE_ESC(2;3H) CONSOLE_WHITE "FZeroGX-nx" CONSOLE_RESET "  debug options");
    printf(CONSOLE_ESC(3;3H) "Up/Down: select   Left/Right or A: change   B: back   +: quit");
    for (int i = 0; i < DROW_COUNT; i++) {
        char buf[64];
        const char *label = i < FZGX_DBG_COUNT ? fzgx_dbg_label(i) : i == DROW_FPS ? "FPS counter (top right)" :
                            i == DROW_AUDIO ? "Audio" : i == DROW_EFB ? "EFB scale" : "Back";
        printf(CONSOLE_ESC(%d;3H), 5 + i + (i >= FZGX_DBG_COUNT));
        if (i == m->drow) printf(CONSOLE_ESC(7m));
        printf(" %-46s ", label);
        printf(CONSOLE_RESET "  %s", debug_value(m, i, buf, sizeof buf));
    }
    /* below the last row (the rows start at line 5, with a gap before the plain settings): the list grows with the options */
    const int foot = 5 + DROW_COUNT + 2;
    printf(CONSOLE_ESC(%d;3H) "next run only: used by the next Start, then back to off.  always: kept in config.ini.", foot);
    printf(CONSOLE_ESC(%d;3H) "The same options can be forced from the SD (a file of that name in " ROOT ").", foot + 1);
    if (g_quit_left_ms >= 0) draw_quit_popup();
    fzgx_ui_present();
}

static void change_debug(menu *m, int dir)
{
    int r = m->drow;
    if (r < FZGX_DBG_COUNT) m->cfg.debug[r] = (m->cfg.debug[r] + dir + FZGX_DBG_MODES) % FZGX_DBG_MODES;
    else if (r == DROW_FPS) m->cfg.show_fps = !m->cfg.show_fps;
    else if (r == DROW_AUDIO) m->cfg.audio = !m->cfg.audio;
    else if (r == DROW_EFB) m->cfg.efb_scale = m->cfg.efb_scale == 2 ? 1 : 2;
    else if (r == DROW_BACK) m->view = VIEW_MAIN;
}

static void change(menu *m, int dir)
{
    switch (m->row) {
    case ROW_DISC:
        if (m->ndiscs > 1) {
            m->disc = (m->disc + dir + m->ndiscs) % m->ndiscs;
            card_refresh(m);
        }
        break;
    case ROW_ASPECT:
        m->cfg.aspect = (fzgx_aspect)(((int)m->cfg.aspect + dir + FZGX_ASPECT_COUNT) % FZGX_ASPECT_COUNT);
        break;
    case ROW_REFRESH:
        if (m->ndiscs && is_pal(&m->discs[m->disc])) m->cfg.refresh_hz = m->cfg.refresh_hz == 60 ? 50 : 60;
        break;
    case ROW_CARD_SIZE: {
        int i = 0;
        while (i < CARD_SIZE_COUNT && CARD_SIZES[i] != m->cfg.memcard_blocks) i++;
        i = i == CARD_SIZE_COUNT ? 2 : (i + dir + CARD_SIZE_COUNT) % CARD_SIZE_COUNT;
        m->cfg.memcard_blocks = CARD_SIZES[i];
        break;
    }
    case ROW_CLOCKS:
        m->cfg.overclock = !m->cfg.overclock;
        break;
    case ROW_FRAME_SKIP:
        m->cfg.frame_skip = (m->cfg.frame_skip + dir + FZGX_SKIP_COUNT) % FZGX_SKIP_COUNT;
        break;
    case ROW_CONTROLLERS:  /* opened with A only (the main loop) */
    case ROW_DEBUG:        /* opened with A only (the main loop) */
        break;
    default:
        break;
    }
}

/* Returns 1 if the game ran (or was attempted), 0 if nothing could start. */
static bool g_game_ran;

static int start(menu *m)
{
    if (m->ndiscs == 0) return 0;
    const fzgx_disc *d = &m->discs[m->disc];
    copy_path(m->cfg.disc, d->path);
    if (fzgx_config_save(&m->cfg, CONFIG_PATH) != 0) fzgx_log("config: cannot write " CONFIG_PATH);

    if (m->card_state < 0) {
        snprintf(m->message, sizeof m->message, "Memory card unreadable (error %d): fix or move it away first.",
                 m->card_state);
        return 0;
    }
    if (m->card_state == 0 && card_create(m) != GCMC_OK) {
        snprintf(m->message, sizeof m->message, "Cannot create %s", m->card_path);
        return 0;
    }
    card_refresh(m);

    /* The options set to "next run only" are used by this launch: the saved config has them off again. */
    fzgx_config before = m->cfg;
    fzgx_launch l;
    memset(&l, 0, sizeof l);
    l.debug = fzgx_config_debug_take(&m->cfg);
    if (l.debug && fzgx_config_save(&m->cfg, CONFIG_PATH) != 0) fzgx_log("config: cannot write " CONFIG_PATH);
    l.disc = *d;
    l.aspect = m->cfg.aspect;
    l.refresh_hz = is_pal(d) ? m->cfg.refresh_hz : 60;
    copy_path(l.memcard_a, m->card_path);
    l.efb_scale = m->cfg.efb_scale;
    l.show_fps = m->cfg.show_fps;
    l.audio = m->cfg.audio;
    l.overclock = m->cfg.overclock;
    l.frame_skip = m->cfg.frame_skip;
    fzgx_log("launch: %s (%s), %s, %d Hz, EFB scale %d, clocks %s, frame skip %s, debug mask 0x%x, card %s", d->game_id, d->path,
             fzgx_aspect_name(l.aspect), l.refresh_hz, l.efb_scale,
             l.overclock ? "boost" : "system default", fzgx_skip_name(l.frame_skip), l.debug, l.memcard_a);

    fzgx_ui_close();
    int rc = fzgx_game_run(&l);
    fzgx_log("launch: game returned %d", rc);
    /* A game that ran leaves its threads and memory behind: the launcher quits after it. */
    if (rc >= 0) g_game_ran = true;
    fzgx_ui_open();
    if (rc < 0) {
        m->cfg = before;   /* nothing ran: the "next run only" options are still to be used */
        if (l.debug && fzgx_config_save(&m->cfg, CONFIG_PATH) != 0) fzgx_log("config: cannot write " CONFIG_PATH);
        snprintf(m->message, sizeof m->message, "The game could not start (%d). This build has no game code yet.", rc);
    }
    return 1;
}

extern char _start[]; /* the image start, relocated: every address of a log resolves against the ELF with it */

static void log_build(void)
{
    FILE *f = fopen("romfs:/build.txt", "r");
    char line[128] = "unknown build";
    if (f) {
        if (!fgets(line, sizeof line, f)) snprintf(line, sizeof line, "unknown build");
        fclose(f);
        line[strcspn(line, "\r\n")] = 0;
    }
    fzgx_log("FZeroGX-nx launcher, %s", line);
    fzgx_log("image at %p", (void *)_start);
}

static volatile bool g_quit_requested;

bool fzgx_applet_running(void)
{
    static bool gone;
    if (g_quit_requested) return false;   /* asked by the owner (Minus held): the same path as HOME's close */
    if (!gone && !appletMainLoop()) gone = true;
    return !gone;
}

/* The hold is fed from the menus and from the game (pad_nx.c, at each of the game's pad polls); the caller says whether
 * Minus is down now. The countdown goes to both popups from the first moment of the hold. */
void fzgx_minus_poll(bool down)
{
    static fzgx_quit_hold hold;
    uint64_t now = armTicksToNs(armGetSystemTick()), need = QUIT_HOLD_S * 1000000000ull;
    if (fzgx_quit_hold_update(&hold, down, now, need)) {
        fzgx_log("pad: Minus held %d s, quitting", QUIT_HOLD_S);
        g_quit_requested = true;
    }
    g_quit_left_ms = fzgx_quit_hold_left_ms(&hold, now, need);
    fzgx_dk_set_quit_countdown(g_quit_left_ms, QUIT_HOLD_S * 1000);
}

/* The popup changes about ten times a second while Minus is held: a new value of this means a redraw (-1: up). */
static int quit_popup_key(void)
{
    return g_quit_left_ms < 0 ? -1 : g_quit_left_ms / 100;
}

static int wait_quit(PadState *pad)
{
    int shown = -1;
    while (fzgx_applet_running()) {
        padUpdate(pad);
        fzgx_minus_poll((padGetButtons(pad) & HidNpadButton_Minus) != 0);
        if (quit_popup_key() != shown) {
            shown = quit_popup_key();
            draw_quit_popup();
            fzgx_ui_present();
        }
        if (padGetButtonsDown(pad) & HidNpadButton_Plus) return 1;
        svcSleepThread(16000000LL);
    }
    return 0;
}

int main(int argc, char **argv)
{
    int kept_log = 0;
    (void)argc;
    (void)argv;
    mkdir("sdmc:/switch", 0777);
    mkdir(ROOT, 0777);
    {   /* keep_logs: read from the saved config before the log is opened, since a run's own options come after */
        fzgx_config early;
        fzgx_config_defaults(&early);
        fzgx_config_load(&early, CONFIG_PATH);
        if (early.debug[FZGX_DBG_KEEP_LOGS] != FZGX_DBG_OFF || fzgx_dbg_on(FZGX_DBG_KEEP_LOGS))
            kept_log = fzgx_log_rotate(LOG_PATH, KEEP_LOGS_MAX, KEEP_LOGS_MIN_BYTES);
    }
    fzgx_log_open(LOG_PATH);
    if (kept_log) fzgx_log("keep_logs: the previous run's log is fzerogx.log.%d", kept_log);
    bool romfs = R_SUCCEEDED(romfsInit());
    log_build();

    padConfigureInput(4, HidNpadStyleSet_NpadStandard);
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);   /* a single Joy-Con is held sideways, as the game's pad layout assumes */
    PadState pad;
    padInitializeDefault(&pad);
    players_init();

    if (!fzgx_ui_open()) {
        fzgx_log("fatal: no display");
        fzgx_log_close();
        return 1;
    }

    AppletType type = appletGetAppletType();
    if (type != AppletType_Application && type != AppletType_SystemApplication) {
        fzgx_log("applet mode (%d): refusing to start", (int)type);
        printf(CONSOLE_ESC(2;3H) "FZeroGX-nx needs the memory of application mode.");
        printf(CONSOLE_ESC(4;3H) "Start it by holding R while launching a game, not from the album.");
        printf(CONSOLE_ESC(6;3H) "Press + to quit.");
        fzgx_ui_present();
        wait_quit(&pad);
        fzgx_ui_close();
        fzgx_log_close();
        return 0;
    }

    menu m;
    memset(&m, 0, sizeof m);
    if (fzgx_config_load(&m.cfg, CONFIG_PATH) < 0) fzgx_log("config: cannot read " CONFIG_PATH);
    m.ndiscs = fzgx_scan_discs(ROOT, m.discs, FZGX_MAX_DISCS);
    for (int i = 0; i < m.ndiscs; i++) {
        fzgx_log("disc %d: %s %s", i, m.discs[i].game_id, m.discs[i].path);
        if (!strcmp(m.discs[i].path, m.cfg.disc)) m.disc = i;
    }
    card_refresh(&m);
    m.row = m.ndiscs ? ROW_START : ROW_DISC;

    FILE *selftest = fopen(GX_SELFTEST_PATH, "rb");
    if (selftest) {
        fclose(selftest);
        fzgx_log("gx_selftest present: running the GX self-test");
        fzgx_ui_close();
        int rc = fzgx_gx_selftest(GX_CAPTURE_PATH);
        fzgx_log("gx_selftest: %s", rc == 0 ? "done" : "failed");
        fzgx_ui_open();
        snprintf(m.message, sizeof m.message, "GX self-test %s (see %s).", rc == 0 ? "done" : "failed", LOG_PATH);
    }

    FILE *skip = fopen(SKIP_MENU_PATH, "rb");
    if (skip) {
        fclose(skip);
        fzgx_log("skip_menu present: starting directly");
        start(&m);
    }

    bool dirty = true;
    int popup_shown = -1;
    players_text(m.players, sizeof m.players);
    fzgx_log("controllers: %s", m.players);
    while (fzgx_applet_running() && !g_game_ran) {
        {   /* a controller that comes or goes while the menu is open */
            char now[sizeof m.players];
            players_text(now, sizeof now);
            if (strcmp(now, m.players)) {
                memcpy(m.players, now, sizeof m.players);
                fzgx_log("controllers: %s", m.players);
                dirty = true;
            }
        }
        padUpdate(&pad);
        fzgx_minus_poll((padGetButtons(&pad) & HidNpadButton_Minus) != 0);
        if (quit_popup_key() != popup_shown) {
            popup_shown = quit_popup_key();
            dirty = true;
        }
        u64 down = padGetButtonsDown(&pad);
        if (down & HidNpadButton_Plus) break;
        if (m.view == VIEW_DEBUG) {
            if (down & (HidNpadButton_AnyUp)) { m.drow = (m.drow + DROW_COUNT - 1) % DROW_COUNT; dirty = true; }
            if (down & (HidNpadButton_AnyDown)) { m.drow = (m.drow + 1) % DROW_COUNT; dirty = true; }
            if (down & (HidNpadButton_AnyLeft)) { change_debug(&m, -1); dirty = true; }
            if (down & (HidNpadButton_AnyRight | HidNpadButton_A)) { change_debug(&m, 1); dirty = true; }
            if (down & HidNpadButton_B) { m.view = VIEW_MAIN; dirty = true; }
        } else {
            if (down & (HidNpadButton_AnyUp)) { m.row = (m.row + ROW_COUNT - 1) % ROW_COUNT; dirty = true; }
            if (down & (HidNpadButton_AnyDown)) { m.row = (m.row + 1) % ROW_COUNT; dirty = true; }
            if (down & (HidNpadButton_AnyLeft)) { change(&m, -1); dirty = true; }
            if (down & (HidNpadButton_AnyRight)) { change(&m, 1); dirty = true; }
            if (down & HidNpadButton_A) {
                m.message[0] = 0;
                if (m.row == ROW_START) start(&m);
                else if (m.row == ROW_DEBUG) { m.view = VIEW_DEBUG; m.drow = 0; }
                else if (m.row == ROW_CONTROLLERS) open_controller_applet(&m);
                else change(&m, 1);
                dirty = true;
            }
        }
        if (dirty) {
            if (m.view == VIEW_DEBUG) draw_debug(&m);
            else draw(&m);
            dirty = false;
        } else {
            svcSleepThread(16000000LL);
        }
    }

    copy_path(m.cfg.disc, m.ndiscs ? m.discs[m.disc].path : "");
    fzgx_config_save(&m.cfg, CONFIG_PATH);
    fzgx_ui_close();
    if (romfs) romfsExit();
    fzgx_log("Shutdown complete");
    fzgx_log_close();
    return 0;
}
