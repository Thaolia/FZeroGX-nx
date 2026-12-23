#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu_model.h"
#include "net_session.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

#define N ((size_t)FZGX_VIEW_W * FZGX_VIEW_H)

static fzgx_canvas new_canvas(void)
{
    fzgx_canvas c;
    fzgx_canvas_init(&c, calloc(N, sizeof(uint32_t)), FZGX_VIEW_W, FZGX_VIEW_H);   /* exactly sized: the sanitizer sees an overrun */
    return c;
}

static void add_disc(menu *m, const char *id, fzgx_disc_kind kind, const char *path)
{
    fzgx_disc *d = &m->discs[m->ndiscs++];
    memset(d, 0, sizeof *d);
    d->kind = kind;
    snprintf(d->path, sizeof d->path, "%s", path);
    snprintf(d->game_id, sizeof d->game_id, "%s", id);
}

static void base(menu *m)
{
    memset(m, 0, sizeof *m);
    fzgx_config_defaults(&m->cfg);
    snprintf(m->build, sizeof m->build, "test build");
    for (int i = 0; i < 4; i++) snprintf(m->players[i], sizeof m->players[i], "-");
}

/* How many pixels of the rectangle differ between two canvases. */
static int diff(const fzgx_canvas *a, const fzgx_canvas *b, int x, int y, int w, int h)
{
    int n = 0;
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) n += a->px[j * a->w + i] != b->px[j * b->w + i];
    return n;
}

static void fill_long(char *s, size_t size)
{
    for (size_t i = 0; i + 1 < size; i++) s[i] = (char)(i % 7 == 6 ? ' ' : 'W');
    s[size - 1] = 0;
}

int main(void)
{
    /* ---- the model ---- */
    menu m;
    base(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01");
    add_disc(&m, "GFZP01", FZGX_DISC_IMAGE, FZGX_ROOT "/f-zero.iso");

    m.row = ROW_DISC;
    CHECK(menu_change(&m, 1) && m.disc == 1);                   /* a new disc: the caller refreshes the card */
    CHECK(menu_change(&m, 1) && m.disc == 0);
    CHECK(menu_change(&m, -1) && m.disc == 1);
    m.row = ROW_ASPECT;
    fzgx_aspect a0 = m.cfg.aspect;
    CHECK(!menu_change(&m, 1) && m.cfg.aspect != a0);
    for (int i = 0; i < FZGX_ASPECT_COUNT - 1; i++) menu_change(&m, 1);
    CHECK(m.cfg.aspect == a0);                                  /* the cycle closes */
    m.row = ROW_REFRESH;
    m.cfg.refresh_hz = 60;
    menu_change(&m, 1);
    CHECK(m.cfg.refresh_hz == 50);                              /* a PAL disc: 50 Hz is allowed */
    m.disc = 0;
    menu_change(&m, 1);
    CHECK(m.cfg.refresh_hz == 50);                              /* an NTSC disc: unchanged */
    m.row = ROW_CARD_SIZE;
    m.cfg.memcard_blocks = 251;
    menu_change(&m, 1);
    CHECK(m.cfg.memcard_blocks == 507);
    menu_change(&m, -1);
    menu_change(&m, -1);
    CHECK(m.cfg.memcard_blocks == 123);
    m.cfg.memcard_blocks = 1;                                   /* a value from a damaged file goes back to the default step */
    menu_change(&m, 1);
    CHECK(m.cfg.memcard_blocks == 251);
    m.row = ROW_CLOCKS;
    menu_change(&m, 1);
    CHECK(m.cfg.overclock == 1);
    m.row = ROW_FRAME_SKIP;
    m.cfg.frame_skip = FZGX_SKIP_OFF;
    menu_change(&m, -1);
    CHECK(m.cfg.frame_skip == FZGX_SKIP_COUNT - 1);
    menu_change(&m, 1);
    CHECK(m.cfg.frame_skip == FZGX_SKIP_OFF);
    m.row = ROW_ONLINE;
    menu_change(&m, 1);
    CHECK(m.cfg.online == FZGX_ONLINE_HOST);
    menu_change(&m, 1);
    CHECK(m.cfg.online == FZGX_ONLINE_JOIN);
    menu_change(&m, 1);
    CHECK(m.cfg.online == FZGX_ONLINE_OFF);
    m.row = ROW_START;
    fzgx_config before = m.cfg;
    CHECK(!menu_change(&m, 1) && !memcmp(&before, &m.cfg, sizeof before));   /* Start, Controllers and Debug change nothing */

    m.drow = 0;
    m.cfg.debug[0] = FZGX_DBG_OFF;
    menu_change_debug(&m, 1);
    CHECK(m.cfg.debug[0] == FZGX_DBG_ONCE);
    menu_change_debug(&m, 1);
    menu_change_debug(&m, 1);
    CHECK(m.cfg.debug[0] == FZGX_DBG_OFF);
    menu_change_debug(&m, -1);
    CHECK(m.cfg.debug[0] == FZGX_DBG_ALWAYS);
    m.drow = DROW_EFB;
    m.cfg.efb_scale = 2;
    menu_change_debug(&m, 1);
    CHECK(m.cfg.efb_scale == 1);
    m.drow = DROW_AUDIO;
    int audio = m.cfg.audio;
    menu_change_debug(&m, 1);
    CHECK(m.cfg.audio == !audio);
    m.view = VIEW_DEBUG;
    m.drow = DROW_BACK;
    menu_change_debug(&m, 1);
    CHECK(m.view == VIEW_MAIN);

    /* ---- the view of the model ---- */
    fzgx_view v;
    base(&m);
    m.row = ROW_DISC;
    menu_build_view(&m, -1, 3000, &v);
    CHECK(v.screen == FZGX_SCREEN_MAIN && v.nrows == ROW_COUNT && !v.has_disc);
    CHECK(v.rows[ROW_START].kind == FZGX_ROW_START && !v.rows[ROW_START].enabled);   /* no disc: Start is greyed */
    CHECK(v.rows[ROW_DISC].tone == FZGX_TONE_WARN);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01");
    m.cfg.debug[3] = FZGX_DBG_ONCE;
    m.player_on[0] = m.player_on[2] = true;
    menu_build_view(&m, 1500, 3000, &v);
    CHECK(v.has_disc && !strcmp(v.game_id, "GFZE01") && !strcmp(v.region, "USA") && !strcmp(v.kind, "folder") && !strcmp(v.file, "GFZE01"));
    CHECK(v.rows[ROW_START].enabled && v.quit_left_ms == 1500 && v.quit_total_ms == 3000);
    CHECK(strstr(v.rows[ROW_DEBUG].value, "1 on") && strstr(v.rows[ROW_CONTROLLERS].value, "2 connected"));
    CHECK(!strcmp(v.rows[ROW_REFRESH].value, "60 Hz (NTSC disc)"));
    m.view = VIEW_DEBUG;
    menu_build_view(&m, -1, 3000, &v);
    CHECK(v.screen == FZGX_SCREEN_DEBUG && v.nrows == DROW_COUNT && v.nnotes == 2);
    CHECK(!strcmp(v.rows[3].value, "next run only") && v.rows[3].tone == FZGX_TONE_WARN);
    CHECK(!strcmp(v.rows[DROW_BACK].label, "Back") && v.rows[DROW_BACK].kind == FZGX_ROW_OPEN);
    CHECK(v.nrows <= FZGX_VIEW_MAX_ROWS);
    const char *lines[] = { "one", "two" };
    menu_build_notice("b", lines, 2, -1, 3000, &v);
    CHECK(v.screen == FZGX_SCREEN_NOTICE && v.nnotes == 2 && !strcmp(v.notes[1], "two"));
    CHECK(v.progress_total == 0);
    /* the Shaders row and the screen of a compile run */
    m.view = VIEW_MAIN;
    menu_build_view(&m, -1, 3000, &v);
    CHECK(!strcmp(v.rows[ROW_SHADERS].label, "Shaders") && !strcmp(v.rows[ROW_SHADERS].value, "up to date"));
    CHECK(v.rows[ROW_SHADERS].tone == FZGX_TONE_DIM && v.rows[ROW_SHADERS].kind == FZGX_ROW_OPEN);
    m.shaders_pending = 12;
    menu_build_view(&m, -1, 3000, &v);
    CHECK(strstr(v.rows[ROW_SHADERS].value, "12 new") && v.rows[ROW_SHADERS].tone == FZGX_TONE_WARN);
    m.shaders_pending = 0;
    menu_build_progress("b", 0, 5, 0, "tev", 0, 0, &v);
    CHECK(v.screen == FZGX_SCREEN_NOTICE && v.quit_left_ms == -1 && v.progress_done == 0 && v.progress_total == 5 && v.nnotes == 3);
    CHECK(!strcmp(v.notes[0], "Compiling shader 1 of 5") && strstr(v.notes[1], "A tev shader") && strstr(v.notes[1], "2 to 35 seconds"));
    menu_build_progress("b", 3, 5, 1, "xf", 2350, 9100, &v);
    CHECK(!strcmp(v.notes[0], "Compiling shader 4 of 5") && strstr(v.notes[1], "A xf shader") && strstr(v.notes[1], "2.3 s") && strstr(v.notes[1], "9 s so far"));
    CHECK(strstr(v.notes[2], "Hold B"));
    menu_build_progress("b", 5, 5, 0, "xf", 2000, 18700, &v);
    CHECK(!strcmp(v.notes[0], "5 shaders compiled in 18 s") && strstr(v.notes[1], "next start") && !v.notes[2][0]);
    menu_build_progress("b", 5, 5, 4, "xf", 2000, 18700, &v);
    CHECK(!strcmp(v.notes[0], "1 shader compiled in 18 s") && strstr(v.notes[1], "4 did not compile"));

    /* ---- a disc this NRO cannot run: the NRO's game code is one version (USA NRO: GFZE01, EUR NRO: GFZP01) ---- */
    {
        menu k;
        base(&k);
        snprintf(k.built_id, sizeof k.built_id, "GFZE01");
        add_disc(&k, "GFZP01", FZGX_DISC_IMAGE, FZGX_ROOT "/f-zero-pal.iso");
        add_disc(&k, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01");
        k.row = ROW_START;

        k.disc = 0;                                             /* the EUR disc in the USA NRO */
        CHECK(!menu_disc_ok(&k));
        CHECK(menu_first_compatible(&k) == 1);                  /* the launcher starts on a disc it can run */
        fzgx_view kv;
        menu_build_view(&k, -1, 3000, &kv);
        CHECK(kv.has_disc && !kv.disc_ok);
        CHECK(strstr(kv.rows[ROW_DISC].value, "not for this NRO") && kv.rows[ROW_DISC].tone == FZGX_TONE_WARN);
        CHECK(!kv.rows[ROW_START].enabled && strstr(kv.rows[ROW_START].value, "GFZE01"));
        k.message[0] = 0;
        CHECK(!menu_can_start(&k));                             /* refused, and the toast says why */
        CHECK(strstr(k.message, "GFZP01") && strstr(k.message, "GFZE01") && strstr(k.message, "USA") && strstr(k.message, "EUR"));

        k.disc = 1;                                             /* the USA disc in the USA NRO */
        k.message[0] = 0;
        CHECK(menu_disc_ok(&k) && menu_can_start(&k) && !k.message[0]);
        menu_build_view(&k, -1, 3000, &kv);
        CHECK(kv.disc_ok && kv.rows[ROW_START].enabled && !strstr(kv.rows[ROW_DISC].value, "not for this NRO"));
        CHECK(kv.rows[ROW_DISC].tone == FZGX_TONE_NORMAL);

        snprintf(k.built_id, sizeof k.built_id, "GFZP01");      /* the EUR NRO: the other way round */
        CHECK(!menu_disc_ok(&k) && menu_first_compatible(&k) == 0);
        k.disc = 0;
        CHECK(menu_disc_ok(&k) && menu_can_start(&k));

        k.built_id[0] = 0;                                      /* no build id (the host tools): nothing is refused */
        k.disc = 1;
        CHECK(menu_disc_ok(&k) && menu_can_start(&k) && menu_first_compatible(&k) == 0);

        snprintf(k.built_id, sizeof k.built_id, "GFZP01");      /* only discs of the other version: none is compatible */
        k.ndiscs = 1;
        k.disc = 0;
        k.discs[0] = k.discs[1];
        CHECK(!menu_disc_ok(&k) && menu_first_compatible(&k) == -1);
        k.ndiscs = 0;
        CHECK(!menu_disc_ok(&k) && menu_first_compatible(&k) == -1 && !menu_can_start(&k));

        /* The disc panel shows the verdict: the same disc drawn for the NRO that runs it and for the one that does not. */
        fzgx_canvas kbg = new_canvas(), klayer = new_canvas(), kout = new_canvas(), kout2 = new_canvas();
        fzgx_view_paint_background(&kbg);
        k.ndiscs = 1;
        k.disc = 0;
        snprintf(k.built_id, sizeof k.built_id, "GFZE01");
        menu_build_view(&k, -1, 3000, &kv);
        fzgx_view_paint_static(&klayer, &kbg, kv.screen);
        fzgx_view_draw(&kout, &klayer, &kv, NULL);
        snprintf(k.built_id, sizeof k.built_id, "GFZP01");
        menu_build_view(&k, -1, 3000, &kv);
        fzgx_view_draw(&kout2, &klayer, &kv, NULL);
        CHECK(diff(&kout, &kout2, 48, 140, 400, 232) > 300);    /* a warning chip in the disc panel */
        free(kbg.px);
        free(klayer.px);
        free(kout.px);
        free(kout2.px);
    }

    /* ---- online ---- */
    base(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01");
    menu_build_view(&m, -1, 3000, &v);
    CHECK(!strcmp(v.rows[ROW_ONLINE].value, "Off"));
    m.cfg.online = FZGX_ONLINE_HOST;
    menu_build_view(&m, -1, 3000, &v);
    CHECK(strstr(v.rows[ROW_ONLINE].value, "Host") && strstr(v.rows[ROW_ONLINE].value, "delay 2"));
    m.cfg.online = FZGX_ONLINE_JOIN;
    menu_build_view(&m, -1, 3000, &v);
    CHECK(strstr(v.rows[ROW_ONLINE].value, "no address") && v.rows[ROW_ONLINE].tone == FZGX_TONE_WARN);
    snprintf(m.cfg.online_address, sizeof m.cfg.online_address, "10.0.0.7");
    menu_build_view(&m, -1, 3000, &v);
    CHECK(strstr(v.rows[ROW_ONLINE].value, "Join 10.0.0.7") && v.rows[ROW_ONLINE].tone == FZGX_TONE_GOOD);
    menu_build_online("b", FZGX_ONLINE_HOST, "10.0.0.7", FZGX_NET_LISTEN, 0, 0, -1, 3000, &v);
    CHECK(v.screen == FZGX_SCREEN_NOTICE && v.cancel && v.nnotes == 3 && strstr(v.notes[1], "10.0.0.7") && strstr(v.notes[2], "Waiting"));
    CHECK(v.progress_total == 0);
    menu_build_online("b", FZGX_ONLINE_JOIN, "10.0.0.7", FZGX_NET_CARD, 5, 2048, -1, 3000, &v);
    CHECK(strstr(v.notes[1], "Calling") && strstr(v.notes[2], "Receiving") && v.progress_done == 5 && v.progress_total == 2048);

    /* ---- the animation ---- */
    base(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01");
    m.row = 2;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_anim an;
    memset(&an, 0, sizeof an);
    CHECK(!fzgx_view_anim_step(&an, &v, 16) && an.pos == 2.0f);     /* the first step only puts the highlight on the selection */
    m.row = 6;
    menu_build_view(&m, -1, 3000, &v);
    CHECK(fzgx_view_anim_step(&an, &v, 16) && an.pos > 2.0f && an.pos < 6.0f);
    float p = an.pos;
    CHECK(fzgx_view_anim_step(&an, &v, 16) && an.pos > p);
    int steps = 0;
    while (fzgx_view_anim_step(&an, &v, 16) && steps < 200) steps++;
    CHECK(steps < 60 && an.pos == 6.0f);                            /* it arrives, and quickly (under a second) */
    fzgx_view_anim_reset(&an, &v);
    CHECK(an.pos == 6.0f);
    m.view = VIEW_DEBUG;                                            /* the debug list scrolls to keep the selection in view */
    m.drow = 0;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_anim_reset(&an, &v);
    CHECK(an.scroll == 0.0f);
    m.drow = DROW_COUNT - 1;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_anim_step(&an, &v, 1000);
    CHECK(an.scroll == (float)(DROW_COUNT - 14));                   /* the last row at the bottom of the window */

    /* ---- the pictures ---- */
    fzgx_canvas bg = new_canvas(), layer = new_canvas(), out = new_canvas(), out2 = new_canvas();
    fzgx_view_paint_background(&bg);
    CHECK(bg.px[0] != bg.px[N - 1] && (bg.px[0] >> 24) == 255);

    base(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01");
    m.card_state = 1;
    m.card_blocks = 251;
    m.card_free = 100;
    snprintf(m.card_path, sizeof m.card_path, FZGX_ROOT "/MemoryCardA.USA.raw");
    m.row = ROW_ASPECT;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    CHECK(diff(&layer, &bg, 0, 0, FZGX_VIEW_W, FZGX_VIEW_H) > 50000);   /* the panels */
    fzgx_view_draw(&out, &layer, &v, NULL);
    CHECK(diff(&out, &layer, 0, 0, FZGX_VIEW_W, FZGX_VIEW_H) > 20000);  /* the text and the highlight */

    /* The highlight follows the selection: the same screen with another row selected differs under the rows. */
    m.row = ROW_CLOCKS;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_draw(&out2, &layer, &v, NULL);
    CHECK(diff(&out, &out2, 480, 140, 752, 480) > 5000);
    CHECK(diff(&out, &out2, 48, 140, 400, 510) == 0);                  /* the side panels do not depend on it */

    /* The quit window dims everything and shows the countdown; with the hold up there is none. */
    m.row = ROW_ASPECT;
    menu_build_view(&m, 1500, 3000, &v);
    fzgx_view_draw(&out2, &layer, &v, NULL);
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_draw(&out, &layer, &v, NULL);
    CHECK(diff(&out, &out2, 0, 0, FZGX_VIEW_W, FZGX_VIEW_H) > 400000);
    menu_build_view(&m, 1500, 3000, &v);
    fzgx_view_draw(&out, &layer, &v, NULL);
    menu_build_view(&m, 600, 3000, &v);
    fzgx_view_draw(&out2, &layer, &v, NULL);
    CHECK(diff(&out, &out2, 360, 290, 560, 120) > 500);                  /* the bar and the number move */

    /* Nothing is drawn outside the panels, whatever the strings: long values, file names, messages, a card path. */
    base(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_IMAGE, FZGX_ROOT "/x");
    memcpy(m.discs[0].path, "/a/b/c/d/e/f", 12);                      /* a long file name under a short folder */
    fill_long(m.discs[0].path + 12, 150);
    fill_long(m.card_path, sizeof m.card_path);
    m.card_state = 1;
    m.card_blocks = 2043;
    m.card_free = 2043;
    fill_long(m.message, sizeof m.message);
    fill_long(m.build, sizeof m.build);
    for (int i = 0; i < 4; i++) {
        fill_long(m.players[i], sizeof m.players[i]);
        m.player_on[i] = true;
    }
    m.cfg.overclock = 1;
    m.cfg.frame_skip = FZGX_SKIP_AUTO;
    m.row = ROW_CLOCKS;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_draw(&out, &layer, &v, NULL);
    CHECK(diff(&out, &layer, 1236, 130, 44, 540) == 0);                  /* right of the list panel and its toast */
    CHECK(diff(&out, &layer, 452, 140, 24, 520) == 0);                   /* between the side panels and the list */
    CHECK(diff(&out, &layer, 0, 130, 44, 540) == 0);                     /* left of the side panels */
    CHECK(diff(&out, &layer, 48, 372, 400, 16) == 0 || diff(&out, &layer, 48, 372, 400, 16) < 40);   /* the gaps between the side panels (shadows only) */

    /* A value much longer than its row is cut: it neither reaches the label nor leaves the list's panel. */
    base(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01");
    m.row = ROW_CLOCKS;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_draw(&out2, &layer, &v, NULL);
    fill_long(v.rows[ROW_ASPECT].value, sizeof v.rows[ROW_ASPECT].value);
    fzgx_view_draw(&out, &layer, &v, NULL);
    CHECK(diff(&out, &out2, 516, 203, 100, 46) == 0);                  /* the label "Aspect" is as it was */
    CHECK(diff(&out, &out2, 1186, 152, 46, 460) == 0);                 /* nothing past the value column */
    CHECK(diff(&out, &out2, 640, 203, 540, 46) > 100);                 /* but the long value is there */

    /* The debug list with the longest labels, at the top, the middle and the end of its scroll. */
    base(&m);
    m.view = VIEW_DEBUG;
    for (int r = 0; r < DROW_COUNT; r += 7) {
        m.drow = r;
        menu_build_view(&m, -1, 3000, &v);
        fzgx_view_paint_static(&layer, &bg, v.screen);
        fzgx_view_anim_reset(&an, &v);
        fzgx_view_draw(&out, &layer, &v, &an);
        CHECK(diff(&out, &layer, 1236, 130, 44, 560) == 0);
        CHECK(diff(&out, &layer, 0, 130, 44, 560) == 0);
        CHECK(diff(&out, &layer, 40, 600, 1200, 8) < 8);                 /* under the panel, above the notes: only its shadow */
    }
    m.drow = DROW_COUNT - 1;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_anim_step(&an, &v, 1000);
    fzgx_view_draw(&out, &layer, &v, &an);                              /* a half-way scroll: rows cut by the clip, nothing outside */
    CHECK(diff(&out, &layer, 40, 128, 1200, 4) < 400);

    /* The refusal screen. */
    static const char *const LINES[] = { "A first line of a notice that is much too long to fit in the card, and then some more words to make sure of it",
                                          "second", "third" };
    menu_build_notice("build", LINES, 3, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_draw(&out, &layer, &v, NULL);
    CHECK(diff(&out, &layer, 0, 200, 196, 300) == 0 && diff(&out, &layer, 1084, 200, 196, 300) == 0);

    /* The compile screen: a bar that fills with the count, inside the card. */
    menu_build_progress("build", 0, 4, 0, "tev", 0, 0, &v);
    fzgx_view_draw(&out, &layer, &v, NULL);
    menu_build_progress("build", 3, 4, 0, "tev", 0, 0, &v);
    fzgx_view_draw(&out2, &layer, &v, NULL);
    CHECK(diff(&out, &out2, 200, 220, 880, 250) > 400);                 /* the bar moved */
    CHECK(diff(&out2, &layer, 0, 200, 196, 300) == 0 && diff(&out2, &layer, 1084, 200, 196, 300) == 0);
    v.progress_done = 4;
    fzgx_view_draw(&out, &layer, &v, NULL);
    v.progress_done = 9;                                                 /* past the total: drawn as the full bar */
    fzgx_view_draw(&out2, &layer, &v, NULL);
    CHECK(diff(&out, &out2, 0, 0, FZGX_VIEW_W, FZGX_VIEW_H) == 0);

    free(bg.px);
    free(layer.px);
    free(out.px);
    free(out2.px);
    if (g_fail) return 1;
    puts("test_menu_view: OK");
    return 0;
}
