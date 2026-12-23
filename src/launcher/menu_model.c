#include "menu_model.h"

#include <stdio.h>
#include <string.h>

#include "net_session.h"

#define MIDDOT "\xC2\xB7"

static const int CARD_SIZES[] = { 59, 123, 251, 507, 1019, 2043 };
#define CARD_SIZE_COUNT ((int)(sizeof CARD_SIZES / sizeof CARD_SIZES[0]))

int menu_is_pal(const fzgx_disc *d) { return d->game_id[3] == 'P'; }

static bool disc_matches(const menu *m, int i) { return !m->built_id[0] || !strcmp(m->discs[i].game_id, m->built_id); }

bool menu_disc_ok(const menu *m) { return m->disc >= 0 && m->disc < m->ndiscs && disc_matches(m, m->disc); }

int menu_first_compatible(const menu *m)
{
    for (int i = 0; i < m->ndiscs; i++)
        if (disc_matches(m, i)) return i;
    return -1;
}

bool menu_can_start(menu *m)
{
    if (m->disc < 0 || m->disc >= m->ndiscs) return false;
    if (disc_matches(m, m->disc)) return true;
    const char *have = fzgx_region(m->discs[m->disc].game_id), *want = fzgx_region(m->built_id);
    snprintf(m->message, sizeof m->message, "%s (%s) cannot run in this NRO: it runs %s (%s) discs only.%s%s%s", m->discs[m->disc].game_id,
             have ? have : "?", m->built_id, want ? want : "?", have ? " Use the " : "", have ? have : "", have ? " NRO." : "");
    return false;
}

bool menu_change(menu *m, int dir)
{
    switch (m->row) {
    case ROW_DISC:
        if (m->ndiscs > 1) {
            m->disc = (m->disc + dir + m->ndiscs) % m->ndiscs;
            return true;
        }
        break;
    case ROW_ASPECT:
        m->cfg.aspect = (fzgx_aspect)(((int)m->cfg.aspect + dir + FZGX_ASPECT_COUNT) % FZGX_ASPECT_COUNT);
        break;
    case ROW_REFRESH:
        if (m->ndiscs && menu_is_pal(&m->discs[m->disc])) m->cfg.refresh_hz = m->cfg.refresh_hz == 60 ? 50 : 60;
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
    case ROW_ONLINE:
        m->cfg.online = (m->cfg.online + dir + FZGX_ONLINE_COUNT) % FZGX_ONLINE_COUNT;
        break;
    default:   /* controllers, debug options and Start answer to A only (the main loop) */
        break;
    }
    return false;
}

void menu_change_debug(menu *m, int dir)
{
    int r = m->drow;
    if (r < FZGX_DBG_COUNT) m->cfg.debug[r] = (m->cfg.debug[r] + dir + FZGX_DBG_MODES) % FZGX_DBG_MODES;
    else if (r == DROW_FPS) m->cfg.show_fps = !m->cfg.show_fps;
    else if (r == DROW_AUDIO) m->cfg.audio = !m->cfg.audio;
    else if (r == DROW_EFB) m->cfg.efb_scale = m->cfg.efb_scale == 2 ? 1 : 2;
    else if (r == DROW_BACK) m->view = VIEW_MAIN;
}

static void set_row(fzgx_view *v, int i, const char *label, const char *value, int kind, int tone, bool enabled)
{
    fzgx_view_row *r = &v->rows[i];
    snprintf(r->label, sizeof r->label, "%s", label);
    snprintf(r->value, sizeof r->value, "%s", value);
    r->kind = kind;
    r->tone = tone;
    r->enabled = enabled;
}

static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static void common(const menu *m, int quit_left_ms, int quit_total_ms, fzgx_view *v)
{
    memset(v, 0, sizeof *v);
    snprintf(v->build, sizeof v->build, "%s", m->build);
    v->quit_left_ms = quit_left_ms;
    v->quit_total_ms = quit_total_ms;
}

static void build_main(const menu *m, fzgx_view *v)
{
    v->screen = FZGX_SCREEN_MAIN;
    v->nrows = ROW_COUNT;
    v->selected = m->row;
    char value[96];

    if (m->ndiscs == 0) {
        set_row(v, ROW_DISC, "Disc", "none found", FZGX_ROW_CYCLE, FZGX_TONE_WARN, true);
    } else {
        const fzgx_disc *d = &m->discs[m->disc];
        const char *region = fzgx_region(d->game_id);
        bool ok = menu_disc_ok(m);
        snprintf(value, sizeof value, "%s  " MIDDOT "  %s  " MIDDOT "  %d/%d%s", d->game_id, region ? region : "?", m->disc + 1, m->ndiscs,
                 ok ? "" : "  " MIDDOT "  not for this NRO");
        set_row(v, ROW_DISC, "Disc", value, FZGX_ROW_CYCLE, ok ? FZGX_TONE_NORMAL : FZGX_TONE_WARN, true);
    }
    set_row(v, ROW_ASPECT, "Aspect", fzgx_aspect_name(m->cfg.aspect), FZGX_ROW_CYCLE, FZGX_TONE_NORMAL, true);
    if (m->ndiscs && menu_is_pal(&m->discs[m->disc])) {
        snprintf(value, sizeof value, "%d Hz", m->cfg.refresh_hz);
        set_row(v, ROW_REFRESH, "Refresh", value, FZGX_ROW_CYCLE, FZGX_TONE_NORMAL, true);
    } else {
        set_row(v, ROW_REFRESH, "Refresh", "60 Hz (NTSC disc)", FZGX_ROW_CYCLE, FZGX_TONE_DIM, true);
    }
    snprintf(value, sizeof value, "%d blocks%s", m->cfg.memcard_blocks, m->card_state == 1 ? "  " MIDDOT "  card exists, not used" : "");
    set_row(v, ROW_CARD_SIZE, "New card size", value, FZGX_ROW_CYCLE, m->card_state == 1 ? FZGX_TONE_DIM : FZGX_TONE_NORMAL, true);
    if (m->cfg.overclock) set_row(v, ROW_CLOCKS, "Clocks", "Boost  " MIDDOT "  CPU 1785 MHz, GPU 768 MHz", FZGX_ROW_CYCLE, FZGX_TONE_WARN, true);
    else set_row(v, ROW_CLOCKS, "Clocks", "System default", FZGX_ROW_CYCLE, FZGX_TONE_NORMAL, true);
    static const char *const SKIP_TEXT[FZGX_SKIP_COUNT] = {
        "Off  " MIDDOT "  every frame drawn",
        "Auto  " MIDDOT "  skips drawing when behind",
        "Half  " MIDDOT "  30 images/s",
        "Third  " MIDDOT "  20 images/s" };
    int skip = m->cfg.frame_skip >= 0 && m->cfg.frame_skip < FZGX_SKIP_COUNT ? m->cfg.frame_skip : 0;
    set_row(v, ROW_FRAME_SKIP, "Frame skip", SKIP_TEXT[skip], FZGX_ROW_CYCLE, skip == FZGX_SKIP_OFF ? FZGX_TONE_NORMAL : FZGX_TONE_WARN, true);
    if (m->cfg.online == FZGX_ONLINE_HOST) {
        snprintf(value, sizeof value, "Host  " MIDDOT "  player 1, delay %d", m->cfg.online_delay);
        set_row(v, ROW_ONLINE, "Online", value, FZGX_ROW_CYCLE, FZGX_TONE_GOOD, true);
    } else if (m->cfg.online == FZGX_ONLINE_JOIN) {
        snprintf(value, sizeof value, "Join %s  " MIDDOT "  A to change", m->cfg.online_address[0] ? m->cfg.online_address : "(no address)");
        set_row(v, ROW_ONLINE, "Online", value, FZGX_ROW_CYCLE, m->cfg.online_address[0] ? FZGX_TONE_GOOD : FZGX_TONE_WARN, true);
    } else {
        set_row(v, ROW_ONLINE, "Online", "Off", FZGX_ROW_CYCLE, FZGX_TONE_NORMAL, true);
    }
    int pads = 0;
    for (int i = 0; i < 4; i++) pads += m->player_on[i];
    snprintf(value, sizeof value, "%d connected  " MIDDOT "  A to set up", pads);
    set_row(v, ROW_CONTROLLERS, "Controllers", value, FZGX_ROW_OPEN, FZGX_TONE_NORMAL, true);
    if (m->shaders_pending > 0) {
        snprintf(value, sizeof value, "%d new  " MIDDOT "  A to compile", m->shaders_pending);
        set_row(v, ROW_SHADERS, "Shaders", value, FZGX_ROW_OPEN, FZGX_TONE_WARN, true);
    } else {
        set_row(v, ROW_SHADERS, "Shaders", "up to date", FZGX_ROW_OPEN, FZGX_TONE_DIM, true);
    }
    int dbg_on = 0;
    for (int i = 0; i < FZGX_DBG_COUNT; i++) dbg_on += m->cfg.debug[i] != FZGX_DBG_OFF;
    snprintf(value, sizeof value, dbg_on ? "%d on" : "all off", dbg_on);
    set_row(v, ROW_DEBUG, "Debug options", value, FZGX_ROW_OPEN, dbg_on ? FZGX_TONE_WARN : FZGX_TONE_DIM, true);
    char start_note[40] = "";
    if (m->ndiscs && !menu_disc_ok(m)) snprintf(start_note, sizeof start_note, "this NRO runs %s", m->built_id);
    set_row(v, ROW_START, "Start game", m->ndiscs ? start_note : "no disc", FZGX_ROW_START, FZGX_TONE_NORMAL, m->ndiscs > 0 && menu_disc_ok(m));

    v->has_disc = m->ndiscs > 0;
    v->disc_ok = menu_disc_ok(m);
    if (v->has_disc) {
        const fzgx_disc *d = &m->discs[m->disc];
        snprintf(v->game_id, sizeof v->game_id, "%s", d->game_id);
        snprintf(v->region, sizeof v->region, "%s", fzgx_region(d->game_id) ? fzgx_region(d->game_id) : "?");
        snprintf(v->kind, sizeof v->kind, "%s", d->kind == FZGX_DISC_FOLDER ? "folder" : "image");
        snprintf(v->file, sizeof v->file, "%s", base_name(d->path));
        v->revision = d->revision;
        v->has_le = d->has_le != 0;
        v->disc_index = m->disc;
        v->disc_count = m->ndiscs;
        v->card_state = m->card_state;
        snprintf(v->card_file, sizeof v->card_file, "%.*s", (int)sizeof v->card_file - 1, base_name(m->card_path));
        v->card_blocks = m->card_blocks;
        v->card_free = m->card_free;
    }
    for (int i = 0; i < 4; i++) {
        v->player_on[i] = m->player_on[i];
        snprintf(v->players[i], sizeof v->players[i], "%s", m->players[i]);
    }
    snprintf(v->message, sizeof v->message, "%s", m->message);
}

static void debug_value(const menu *m, int row, char *buf, size_t size, int *tone)
{
    *tone = FZGX_TONE_NORMAL;
    if (row < FZGX_DBG_COUNT) {
        static const char *const TEXT[FZGX_DBG_MODES] = { "off", "next run only", "always" };
        static const int TONE[FZGX_DBG_MODES] = { FZGX_TONE_DIM, FZGX_TONE_WARN, FZGX_TONE_GOOD };
        int mode = m->cfg.debug[row];
        if (mode < 0 || mode >= FZGX_DBG_MODES) mode = 0;
        snprintf(buf, size, "%s", TEXT[mode]);
        *tone = TONE[mode];
        return;
    }
    switch (row) {
    case DROW_FPS: snprintf(buf, size, "%s", m->cfg.show_fps ? "on" : "off"); *tone = m->cfg.show_fps ? FZGX_TONE_GOOD : FZGX_TONE_DIM; break;
    case DROW_AUDIO: snprintf(buf, size, "%s", m->cfg.audio ? "on" : "off (the game runs silent)"); *tone = m->cfg.audio ? FZGX_TONE_GOOD : FZGX_TONE_WARN; break;
    case DROW_EFB: snprintf(buf, size, "%d (%s)", m->cfg.efb_scale, m->cfg.efb_scale == 2 ? "full size" : "a quarter of the pixels"); break;
    default: buf[0] = 0; break;
    }
}

static void build_debug(const menu *m, fzgx_view *v)
{
    v->screen = FZGX_SCREEN_DEBUG;
    v->nrows = DROW_COUNT;
    v->selected = m->drow;
    for (int i = 0; i < DROW_COUNT; i++) {
        char buf[96];
        int tone;
        debug_value(m, i, buf, sizeof buf, &tone);
        const char *label = i < FZGX_DBG_COUNT ? fzgx_dbg_label(i) : i == DROW_FPS ? "FPS counter (top right)" :
                            i == DROW_AUDIO ? "Audio" : i == DROW_EFB ? "EFB scale" : "Back";
        set_row(v, i, label, buf, i == DROW_BACK ? FZGX_ROW_OPEN : FZGX_ROW_CYCLE, tone, true);
    }
    v->nnotes = 2;
    snprintf(v->notes[0], sizeof v->notes[0], "next run only: used by the next Start, then back to off.  always: kept in config.ini.");
    snprintf(v->notes[1], sizeof v->notes[1], "The same options can be forced from the SD (a file of that name in " FZGX_ROOT ").");
}

void menu_build_view(const menu *m, int quit_left_ms, int quit_total_ms, fzgx_view *v)
{
    common(m, quit_left_ms, quit_total_ms, v);
    if (m->view == VIEW_DEBUG) build_debug(m, v);
    else build_main(m, v);
}

void menu_build_notice(const char *build, const char *const *lines, int nlines, int quit_left_ms, int quit_total_ms, fzgx_view *v)
{
    memset(v, 0, sizeof *v);
    snprintf(v->build, sizeof v->build, "%s", build);
    v->screen = FZGX_SCREEN_NOTICE;
    v->quit_left_ms = quit_left_ms;
    v->quit_total_ms = quit_total_ms;
    for (int i = 0; i < nlines && i < 4; i++) snprintf(v->notes[v->nnotes++], sizeof v->notes[0], "%s", lines[i]);
}

void menu_build_progress(const char *build, int done, int total, int failed, const char *kind, unsigned last_ms, unsigned elapsed_ms,
                         fzgx_view *v)
{
    memset(v, 0, sizeof *v);
    snprintf(v->build, sizeof v->build, "%s", build);
    v->screen = FZGX_SCREEN_NOTICE;
    v->quit_left_ms = -1;
    v->progress_done = done;
    v->progress_total = total;
    v->nnotes = 3;
    if (done < total) {
        snprintf(v->notes[0], sizeof v->notes[0], "Compiling shader %d of %d", done + 1, total);
        if (last_ms) snprintf(v->notes[1], sizeof v->notes[1], "A %s shader  " MIDDOT "  the last one took %u.%u s  " MIDDOT "  %u s so far", kind,
                              last_ms / 1000, last_ms % 1000 / 100, elapsed_ms / 1000);
        else snprintf(v->notes[1], sizeof v->notes[1], "A %s shader  " MIDDOT "  each one takes from 2 to 35 seconds", kind);
        snprintf(v->notes[2], sizeof v->notes[2], "The screen stays still during each one. Hold B to stop after it.");
    } else {
        snprintf(v->notes[0], sizeof v->notes[0], "%d shader%s compiled in %u s", done - failed, done - failed == 1 ? "" : "s", elapsed_ms / 1000);
        if (failed) snprintf(v->notes[1], sizeof v->notes[1], "%d did not compile and will not be tried again (see the log).", failed);
        else snprintf(v->notes[1], sizeof v->notes[1], "The game uses them from its next start.");
        v->notes[2][0] = 0;
    }
}

void menu_build_online(const char *build, int role, const char *address, int state, unsigned done, unsigned total, int quit_left_ms,
                       int quit_total_ms, fzgx_view *v)
{
    memset(v, 0, sizeof *v);
    snprintf(v->build, sizeof v->build, "%s", build);
    v->screen = FZGX_SCREEN_NOTICE;
    v->quit_left_ms = quit_left_ms;
    v->quit_total_ms = quit_total_ms;
    v->cancel = true;
    v->nnotes = 3;
    if (role == FZGX_ONLINE_HOST) {
        snprintf(v->notes[0], sizeof v->notes[0], "Online  " MIDDOT "  this console hosts, as player 1");
        snprintf(v->notes[1], sizeof v->notes[1], "On the other console, choose Join and enter %s", address);
    } else {
        snprintf(v->notes[0], sizeof v->notes[0], "Online  " MIDDOT "  joining as player 2");
        snprintf(v->notes[1], sizeof v->notes[1], "Calling %s", address);
    }
    const char *text = "Waiting for the other console";
    if (state == FZGX_NET_CARD) text = role == FZGX_ONLINE_HOST ? "The other console is here, sending it the memory card" : "Receiving the host's memory card";
    else if (state == FZGX_NET_DONE || state == FZGX_NET_LAUNCH) text = "Both consoles are ready, starting the game";
    snprintf(v->notes[2], sizeof v->notes[2], "%s", text);
    if (state == FZGX_NET_CARD && total) {
        v->progress_done = (int)done;
        v->progress_total = (int)total;
    }
}
