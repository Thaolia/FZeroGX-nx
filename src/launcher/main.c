/* FZeroGX-nx launcher: pick a disc and the display settings, make sure the memory card
 * exists, then hand over to the game in the same process. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include <switch.h>

#include "built_id.h"
#include "config.h"
#include "discscan.h"
#include "fzgx_debug.h"
#include "gcmc.h"
#include "gx_dk.h"
#include "launch.h"
#include "log.h"
#include "log_rotate.h"
#include "menu_model.h"
#include "menu_view.h"
#include "net_lobby.h"
#include "net_play.h"
#include "net_udp.h"
#include "pad_port.h"
#include "paint.h"
#include "quit_hold.h"
#include "shader_build.h"
#include "ui.h"

#define ROOT FZGX_ROOT
#define CONFIG_PATH ROOT "/config.ini"
#define KEEP_LOGS_MAX 40            /* logs kept by the keep_logs option; the oldest goes after that */
#define KEEP_LOGS_MIN_BYTES 8192    /* a log under this size (a visit to the menu, no game) is not kept */
#define LOG_PATH ROOT "/fzerogx.log"
#define SKIP_MENU_PATH ROOT "/skip_menu"
#define GX_SELFTEST_PATH ROOT "/gx_selftest"
#define GX_CAPTURE_PATH ROOT "/gx_selftest.ppm"

#define GC_TICKS_PER_SEC 40500000ull  /* GameCube OS timer: bus clock / 4 */
#define SECS_1970_TO_2000 946684800ull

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
    if (style & HidNpadStyleTag_NpadGc) return "GC pad";
    return "pad";
}

/* What each of the four players holds now; true when something changed since the last call. */
static bool players_read(menu *m)
{
    bool changed = false;
    for (int i = 0; i < 4; i++) {
        char text[sizeof m->players[0]];
        padUpdate(&g_players[i]);
        bool on = padIsConnected(&g_players[i]);
        snprintf(text, sizeof text, "%s", on ? controller_name(padGetStyleSet(&g_players[i])) : "-");
        if (on != m->player_on[i] || strcmp(text, m->players[i])) changed = true;
        m->player_on[i] = on;
        memcpy(m->players[i], text, sizeof text);
    }
    return changed;
}

static void players_log(const menu *m)
{
    fzgx_log("controllers: P1 %s   P2 %s   P3 %s   P4 %s", m->players[0], m->players[1], m->players[2], m->players[3]);
}

/* The console's own Controller applet: it connects and pairs the controllers and gives each player one (a Pro Controller or
 * a pair of Joy-Cons). The game's players 2 to 4 are the ones it assigns.
 *
 * It is started the way libnx's hidLaShowControllerSupportForSystem does, keeping what that call folds into one
 * LibAppletBadExit: how the applet ended and the res word of its reply. The application form of the call (flag1 0) is no use
 * here: on the console (system 21.2.0) it ends after 0.9 s with res 2 and no screen, whatever the arguments and the styles;
 * the for-system form shows the screen, answers res 0 with the player count, or res 1 when the player leaves it with B. */
static Result controller_applet(const HidLaControllerSupportArg *arg, HidLaControllerSupportResultInfo *info, int *reason, u32 *res)
{
    *reason = -1;
    *res = 0;
    if (hosversionBefore(8, 0, 0)) return hidLaShowControllerSupportForSystem(info, arg, false);   /* an older argument layout */
    HidLaControllerSupportArgPrivate priv = { .private_size = sizeof priv, .arg_size = sizeof *arg, .flag1 = 1,
                                              .mode = HidLaControllerSupportMode_ShowControllerSupport };
    u32 styles = 0;
    HidNpadJoyHoldType hold = HidNpadJoyHoldType_Vertical;
    Result rc = hidGetSupportedNpadStyleSet(&styles);
    if (R_SUCCEEDED(rc)) rc = hidGetNpadJoyHoldType(&hold);
    if (R_FAILED(rc)) return rc;
    priv.npad_style_set = styles;
    priv.npad_joy_hold_type = hold;
    AppletHolder holder;
    rc = appletCreateLibraryApplet(&holder, AppletId_LibraryAppletController, LibAppletMode_AllForeground);
    if (R_FAILED(rc)) return rc;
    LibAppletArgs common;
    libappletArgsCreate(&common, hosversionAtLeast(11, 0, 0) ? 0x8 : 0x7);
    libappletArgsSetPlayStartupSound(&common, false);
    rc = libappletArgsPush(&common, &holder);
    if (R_SUCCEEDED(rc)) rc = libappletPushInData(&holder, &priv, sizeof priv);
    if (R_SUCCEEDED(rc)) rc = libappletPushInData(&holder, arg, sizeof *arg);
    if (R_SUCCEEDED(rc)) rc = appletHolderStart(&holder);
    if (R_SUCCEEDED(rc)) {
        appletHolderJoin(&holder);
        *reason = (int)appletHolderGetExitReason(&holder);
        HidLaControllerSupportResultInfoInternal out;
        memset(&out, 0, sizeof out);
        libappletPopOutData(&holder, &out, sizeof out, NULL);
        *info = out.info;
        *res = out.res;
        if (*reason != LibAppletExitReason_Normal) rc = MAKERESULT(Module_Libnx, LibnxError_LibAppletBadExit);
    }
    appletHolderClose(&holder);
    return rc;
}

static void open_controller_applet(menu *m)
{
    HidLaControllerSupportArg arg;
    hidLaCreateControllerSupportArg(&arg);
    arg.hdr.player_count_min = 1;
    arg.hdr.player_count_max = 4;
    arg.hdr.enable_permit_joy_dual = 1;
    HidLaControllerSupportResultInfo info;
    memset(&info, 0, sizeof info);
    int reason;
    u32 res;
    Result rc = controller_applet(&arg, &info, &reason, &res);
    if (R_FAILED(rc)) {
        fzgx_log("controllers: the Controller applet failed (0x%x, exit reason %d)", (unsigned)rc, reason);
        snprintf(m->message, sizeof m->message, "The Controller applet did not open (error 0x%x).", (unsigned)rc);
    } else if (res != 0) {
        fzgx_log("controllers: the Controller applet closed with nothing assigned (res %u)", (unsigned)res);
    } else {
        fzgx_log("controllers: the Controller applet closed, %d player(s)", (int)info.player_count);
    }
    players_read(m);
    players_log(m);
}

/* Both buffers are FZGX_PATH_MAX long; a plain bounded copy keeps gcc's -Wrestrict quiet when
 * source and destination are fields of the same struct. */
static void copy_path(char dst[FZGX_PATH_MAX], const char *src)
{
    size_t n = strnlen(src, FZGX_PATH_MAX - 1);
    memcpy(dst, src, n);
    dst[n] = 0;
}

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
 * hold (-1 when Minus is up): the menus show it as a window over the picture, the game as an overlay on its own (gx_dk.c). */
#define QUIT_HOLD_S 3
static volatile int g_quit_left_ms = -1;

/* The picture is drawn by menu_view.c into canvases of the launcher's own (a backdrop, the panels of the current screen, the
 * frame) and copied to the deko3d buffer by fzgx_ui_blit. They are freed before the game starts. */
static struct {
    uint32_t *mem;
    fzgx_canvas bg, layer, frame;
    int layer_screen;
    fzgx_view_anim anim;
} g_gui;

static unsigned ms_since(uint64_t tick)
{
    return (unsigned)((armTicksToNs(armGetSystemTick()) - armTicksToNs(tick)) / 1000000ull);
}

static bool gui_ensure(void)
{
    if (g_gui.mem) return true;
    size_t n = (size_t)FZGX_VIEW_W * FZGX_VIEW_H;
    g_gui.mem = malloc(3 * n * sizeof *g_gui.mem);
    if (!g_gui.mem) {
        fzgx_log("gui: no memory for the canvases");
        return false;
    }
    fzgx_canvas_init(&g_gui.bg, g_gui.mem, FZGX_VIEW_W, FZGX_VIEW_H);
    fzgx_canvas_init(&g_gui.layer, g_gui.mem + n, FZGX_VIEW_W, FZGX_VIEW_H);
    fzgx_canvas_init(&g_gui.frame, g_gui.mem + 2 * n, FZGX_VIEW_W, FZGX_VIEW_H);
    uint64_t t0 = armGetSystemTick();
    fzgx_view_paint_background(&g_gui.bg);
    g_gui.layer_screen = -1;
    fzgx_log("gui: backdrop painted in %u ms", ms_since(t0));
    return true;
}

static void gui_release(void)
{
    free(g_gui.mem);
    g_gui.mem = NULL;
}

/* Draws and presents one frame of v, dt_ms after the last one. Returns true while the highlight still moves. */
static bool gui_show(const fzgx_view *v, int dt_ms)
{
    if (!gui_ensure()) return false;
    if (g_gui.layer_screen != v->screen) {
        uint64_t t0 = armGetSystemTick();
        fzgx_view_paint_static(&g_gui.layer, &g_gui.bg, v->screen);
        g_gui.layer_screen = v->screen;
        fzgx_view_anim_reset(&g_gui.anim, v);
        fzgx_log("gui: panels of screen %d painted in %u ms", v->screen, ms_since(t0));
    }
    uint64_t t0 = armGetSystemTick();
    bool moving = fzgx_view_anim_step(&g_gui.anim, v, dt_ms);
    fzgx_view_draw(&g_gui.frame, &g_gui.layer, v, &g_gui.anim);
    unsigned drawn = ms_since(t0);
    fzgx_ui_blit(g_gui.frame.px);
    /* The first frames and the slow ones go to the log: what the menus cost on the console is read there. */
    static unsigned frames, slow_logged;
    unsigned total = ms_since(t0);
    if (frames < 6 || (total > 50 && slow_logged < 12)) {
        if (frames >= 6) slow_logged++;
        fzgx_log("gui: frame %u drawn in %u ms, presented after %u ms (screen %d, dt %d ms)", frames, drawn, total, v->screen, dt_ms);
    }
    frames++;
    return moving;
}

/* A move of the selection within a screen is a slide; a change of disc or a card refresh is only a redraw. */
static void change(menu *m, int dir)
{
    if (menu_change(m, dir)) card_refresh(m);
}

/* The Shaders row: compiles the keys the game found in no pack, one screen per shader (the compile blocks: the picture is
 * drawn before it starts). B held when a shader ends stops the run; what was compiled is already in the SD pack. */
static PadState *g_menu_pad;

static bool shader_progress(void *ctx, const fzgx_shader_progress *p)
{
    const menu *m = ctx;
    fzgx_view v;
    menu_build_progress(m->build, p->done, p->total, p->failed, p->kind, p->last_ms, p->elapsed_ms, &v);
    gui_show(&v, 0);
    if (!fzgx_applet_running()) return false;
    padUpdate(g_menu_pad);
    return (padGetButtons(g_menu_pad) & HidNpadButton_B) == 0;
}

static void compile_shaders(menu *m)
{
    int counts[2];
    if (fzgx_shaders_pending(counts) == 0) {
        m->shaders_pending = 0;
        snprintf(m->message, sizeof m->message, "No new shader to compile: the game found none it lacks.");
        return;
    }
    fzgx_shader_result r;
    fzgx_shaders_compile(shader_progress, m, &r);
    while (fzgx_applet_running()) {   /* the result stays up until A (or B, let go and pressed again) */
        padUpdate(g_menu_pad);
        if (padGetButtonsDown(g_menu_pad) & (HidNpadButton_A | HidNpadButton_B)) break;
        svcSleepThread(16000000LL);
    }
    m->shaders_pending = fzgx_shaders_pending(counts);
    if (r.write_error) snprintf(m->message, sizeof m->message, "The shader pack could not be written to the SD card (see the log).");
    else snprintf(m->message, sizeof m->message, "%d shader%s compiled, %d failed, %d left.", r.compiled, r.compiled == 1 ? "" : "s", r.failed, m->shaders_pending);
}

static char g_build[64];   /* the build line of the log, shown in the corner of the menus */
static int quit_popup_key(void);

/* The other console's address, typed on the system keyboard. */
static void edit_address(menu *m)
{
    char text[FZGX_ADDRESS_MAX];
    SwkbdConfig kbd;
    Result rc = swkbdCreate(&kbd, 0);
    if (R_SUCCEEDED(rc)) {
        swkbdConfigMakePresetDefault(&kbd);
        swkbdConfigSetHeaderText(&kbd, "Address of the console that hosts");
        swkbdConfigSetGuideText(&kbd, "192.168.1.20");
        swkbdConfigSetInitialText(&kbd, m->cfg.online_address);
        swkbdConfigSetStringLenMax(&kbd, sizeof text - 1);
        rc = swkbdShow(&kbd, text, sizeof text);
        swkbdClose(&kbd);
    }
    if (R_FAILED(rc)) { /* cancelled as well */
        fzgx_log("online: the keyboard returned 0x%x", (unsigned)rc);
        return;
    }
    uint8_t ip[4];
    uint16_t port;
    if (!fzgx_udp_parse(text, ip, &port)) {
        snprintf(m->message, sizeof m->message, "\"%s\" is not an address: four numbers, as in 192.168.1.20", text);
        return;
    }
    snprintf(m->cfg.online_address, sizeof m->cfg.online_address, "%s", text);
}

/* Meets the other console before the game starts, with a screen that says where it is at. True once both are to start. */
static bool meet_online(menu *m, fzgx_launch *l)
{
    const int role = m->cfg.online;
    char address[FZGX_ADDRESS_MAX];
    if (!fzgx_lobby_open(role, m->cfg.online_address, m->cfg.online_delay, m->build, l, address)) {
        snprintf(m->message, sizeof m->message, "Online play could not start: is the console on a network? (see the log)");
        return false;
    }
    int shown_state = -1, shown_quit = -2;
    unsigned shown_done = 0, done, total;
    fzgx_net_state state;
    while ((state = fzgx_np_status()) < FZGX_NET_LAUNCH) {
        padUpdate(g_menu_pad);
        fzgx_minus_poll((padGetButtons(g_menu_pad) & HidNpadButton_Minus) != 0);
        if (!fzgx_applet_running() || (padGetButtonsDown(g_menu_pad) & HidNpadButton_B)) {
            fzgx_log("online: given up in the launcher (state %d)", (int)state);
            fzgx_lobby_close();
            return false;
        }
        fzgx_net_progress(fzgx_np_session(), &done, &total);
        if ((int)state != shown_state || done / 64 != shown_done / 64 || quit_popup_key() != shown_quit) {
            if ((int)state != shown_state) fzgx_log("online: state %d", (int)state);
            shown_state = (int)state;
            shown_done = done;
            shown_quit = quit_popup_key();
            fzgx_view v;
            menu_build_online(g_build, role, address, (int)state, done, total, g_quit_left_ms, QUIT_HOLD_S * 1000, &v);
            gui_show(&v, 0);
        }
        fzgx_np_step(8);
    }
    if (state == FZGX_NET_LAUNCH && fzgx_lobby_finish(l)) return true;
    if (state == FZGX_NET_REFUSED)
        snprintf(m->message, sizeof m->message, "Online: %s.", fzgx_net_reason_text(fzgx_net_refusal(fzgx_np_session())));
    else if (state == FZGX_NET_LEFT) snprintf(m->message, sizeof m->message, "Online: the other console left.");
    else if (state == FZGX_NET_LOST) snprintf(m->message, sizeof m->message, "Online: %s does not answer.", address);
    else snprintf(m->message, sizeof m->message, "Online: the shared memory card could not be written (see the log).");
    fzgx_log("online: no session: %s", m->message);
    fzgx_lobby_close();
    return false;
}

/* Returns 1 if the game ran (or was attempted), 0 if nothing could start. */
static bool g_game_ran;

static int start(menu *m)
{
    if (m->ndiscs == 0) return 0;
    if (!menu_can_start(m)) {
        fzgx_log("launch refused: %s", m->message);
        return 0;
    }
    const fzgx_disc *d = &m->discs[m->disc];
    copy_path(m->cfg.disc, d->path);
    if (fzgx_config_save(&m->cfg, CONFIG_PATH) != 0) fzgx_log("config: cannot write " CONFIG_PATH);

    if (m->card_state < 0) {
        snprintf(m->message, sizeof m->message, "Memory card unreadable (error %d): fix or move it away first.",
                 m->card_state);
        return 0;
    }
    if (m->card_state == 0 && card_create(m) != GCMC_OK) {
        /* The path is cut to what the toast holds (GCC 15 rejects the unbounded %s under -Werror=format-truncation). */
        snprintf(m->message, sizeof m->message, "Cannot create %.*s", (int)(sizeof m->message - sizeof "Cannot create "),
                 m->card_path);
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
    l.refresh_hz = menu_is_pal(d) ? m->cfg.refresh_hz : 60;
    copy_path(l.memcard_a, m->card_path);
    l.efb_scale = m->cfg.efb_scale;
    l.show_fps = m->cfg.show_fps;
    l.audio = m->cfg.audio;
    l.overclock = m->cfg.overclock;
    l.frame_skip = m->cfg.frame_skip;
    l.wide = l.aspect == FZGX_ASPECT_4_3_STRETCH;
    l.one_view = m->cfg.online != FZGX_ONLINE_OFF && m->cfg.online_one_view;
    fzgx_log("launch: %s (%s), %s, %d Hz, EFB scale %d, clocks %s, frame skip %s, debug mask 0x%x, card %s", d->game_id, d->path,
             fzgx_aspect_name(l.aspect), l.refresh_hz, l.efb_scale,
             l.overclock ? "boost" : "system default", fzgx_skip_name(l.frame_skip), l.debug, l.memcard_a);

    if (m->cfg.online != FZGX_ONLINE_OFF && !meet_online(m, &l)) {
        m->cfg = before; /* nothing ran: the "next run only" options are still to be used */
        if (l.debug && fzgx_config_save(&m->cfg, CONFIG_PATH) != 0) fzgx_log("config: cannot write " CONFIG_PATH);
        return 0;
    }
    gui_release();
    fzgx_ui_close();
    int rc = fzgx_game_run(&l);
    fzgx_lobby_close();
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
    snprintf(g_build, sizeof g_build, "%s", line);
    fzgx_log("FZeroGX-nx launcher, %s", line);
    fzgx_log("image at %p", (void *)_start);
}

extern char *fake_heap_start, *fake_heap_end; /* libnx: the process heap malloc takes from */

/* Heap pages that are not read/write are lent to the kernel (a thread stack, a transfer memory): by this NRO,
 * or left so by an earlier one of the same hbloader process. malloc faults on them sooner or later, so none may
 * be left when the NRO returns. */
static void log_lent_heap(const char *when)
{
    unsigned blocks = 0;
    u64 lent = 0, a = (u64)(uintptr_t)fake_heap_start, end = (u64)(uintptr_t)fake_heap_end;
    while (a < end) {
        MemoryInfo mi;
        u32 page;
        if (R_FAILED(svcQueryMemory(&mi, &page, a)) || mi.addr + mi.size <= a) break;
        u64 stop = mi.addr + mi.size < end ? mi.addr + mi.size : end;
        if (mi.perm != Perm_Rw) {
            if (blocks++ < 16)
                fzgx_log("heap %s: lent block at 0x%lx, %lu bytes, type 0x%x, attr 0x%x, perm 0x%x", when,
                         (unsigned long)a, (unsigned long)(stop - a), (unsigned)mi.type, (unsigned)mi.attr,
                         (unsigned)mi.perm);
            lent += stop - a;
        }
        a = stop;
    }
    fzgx_log("heap %s: %u block(s) lent, %lu bytes", when, blocks, (unsigned long)lent);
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

/* The screen of a refusal: the lines, and the quit window while Minus is held. Returns when + is pressed or the app is asked to quit. */
static int wait_quit(PadState *pad, const char *const *lines, int nlines)
{
    int shown = -2;
    fzgx_view v;
    while (fzgx_applet_running()) {
        padUpdate(pad);
        fzgx_minus_poll((padGetButtons(pad) & HidNpadButton_Minus) != 0);
        if (quit_popup_key() != shown) {
            shown = quit_popup_key();
            menu_build_notice(g_build, lines, nlines, g_quit_left_ms, QUIT_HOLD_S * 1000, &v);
            gui_show(&v, 0);
        }
        if (padGetButtonsDown(pad) & HidNpadButton_Plus) return 1;
        svcSleepThread(16000000LL);
    }
    return 0;
}

int main(int argc, char **argv)
{
    int kept_log = 0;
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
    log_lent_heap("at start");

    fzgx_pad_nx_configure();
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
        static const char *const LINES[] = { "FZeroGX-nx needs the memory of application mode.",
                                              "Start it by holding R while launching a game, not from the album.",
                                              "Press + to quit." };
        wait_quit(&pad, LINES, 3);
        gui_release();
        fzgx_ui_close();
        fzgx_log_close();
        return 0;
    }

    menu m;
    memset(&m, 0, sizeof m);
    snprintf(m.build, sizeof m.build, "%s", g_build);
    if (fzgx_config_load(&m.cfg, CONFIG_PATH) < 0) fzgx_log("config: cannot read " CONFIG_PATH);
    snprintf(m.built_id, sizeof m.built_id, "%s", FZGX_BUILT_ID);
    /* Every NRO reads the discs of ROOT, then those of its own folder (a second region's NRO sits in one). */
    const char *started = argc > 0 && argv[0] ? argv[0] : "";
    char own[FZGX_PATH_MAX] = "";
    fzgx_program_dir(started, own, sizeof own);
    m.ndiscs = fzgx_scan_disc_dirs(ROOT, own, m.discs, FZGX_MAX_DISCS);
    fzgx_log("discs: %d found, looked in " ROOT " then the NRO's folder (started as %s)", m.ndiscs, started);
    for (int i = 0; i < m.ndiscs; i++) {
        fzgx_log("disc %d: %s %s%s", i, m.discs[i].game_id, m.discs[i].path, strcmp(m.discs[i].game_id, m.built_id) ? " (not for this NRO)" : "");
        if (!strcmp(m.discs[i].path, m.cfg.disc)) m.disc = i;
    }
    /* The saved disc may be one this NRO cannot run (the EUR disc chosen in the USA NRO, or the reverse): start on one it can. */
    if (!menu_disc_ok(&m) && menu_first_compatible(&m) >= 0) m.disc = menu_first_compatible(&m);
    fzgx_log("this NRO runs %s discs only", m.built_id);
    card_refresh(&m);
    m.row = m.ndiscs ? ROW_START : ROW_DISC;
    g_menu_pad = &pad;
    {
        int counts[2];
        m.shaders_pending = fzgx_shaders_pending(counts);
        fzgx_log("shaders: %d tev and %d xf keys waiting to be compiled", counts[0], counts[1]);
    }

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

    bool dirty = true, moving = false;
    int popup_shown = -1;
    uint64_t last_ns = armTicksToNs(armGetSystemTick());
    players_read(&m);
    players_log(&m);
    while (fzgx_applet_running() && !g_game_ran) {
        if (players_read(&m)) {   /* a controller that comes or goes while the menu is open */
            players_log(&m);
            dirty = true;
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
            if (down & (HidNpadButton_AnyLeft)) { menu_change_debug(&m, -1); dirty = true; }
            if (down & (HidNpadButton_AnyRight | HidNpadButton_A)) { menu_change_debug(&m, 1); dirty = true; }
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
                else if (m.row == ROW_SHADERS) compile_shaders(&m);
                else if (m.row == ROW_ONLINE && m.cfg.online == FZGX_ONLINE_JOIN) edit_address(&m);
                else change(&m, 1);
                dirty = true;
            }
        }
        if (dirty || moving) {
            uint64_t now_ns = armTicksToNs(armGetSystemTick());
            int dt_ms = (int)((now_ns - last_ns) / 1000000ull);
            last_ns = now_ns;
            if (dt_ms < 1) dt_ms = 1;
            if (dt_ms > 100) dt_ms = 100;
            fzgx_view v;
            menu_build_view(&m, g_quit_left_ms, QUIT_HOLD_S * 1000, &v);
            moving = gui_show(&v, dt_ms);
            dirty = false;
            if (moving) svcSleepThread(2000000LL);   /* the present paces the slide; this only keeps the loop from spinning */
        } else {
            last_ns = armTicksToNs(armGetSystemTick());
            svcSleepThread(16000000LL);
        }
    }

    copy_path(m.cfg.disc, m.ndiscs ? m.discs[m.disc].path : "");
    fzgx_config_save(&m.cfg, CONFIG_PATH);
    gui_release();
    fzgx_ui_close();
    if (romfs) romfsExit();
    log_lent_heap("at exit");
    fzgx_log("Shutdown complete");
    fzgx_log_close();
    return 0;
}
