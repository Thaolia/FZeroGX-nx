/* Draws the launcher's screens into PPM files on the host, with the code the console runs (menu_model.c,
 * menu_view.c, paint.c): the way to see a layout change without a console.
 *
 *     ui_preview OUT_DIR       writes OUT_DIR/main.ppm, main_pal.ppm, main_wrong_nro.ppm, nodisc.ppm, debug.ppm, quit.ppm, notice.ppm,
 *                              compile.ppm, compiled.ppm, online_row.ppm, online_host.ppm and online_join.ppm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu_model.h"
#include "net_session.h"

static void write_ppm(const char *dir, const char *name, const fzgx_canvas *c)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE *f = fopen(path, "wb");
    if (!f) {
        perror(path);
        exit(1);
    }
    fprintf(f, "P6\n%d %d\n255\n", c->w, c->h);
    for (int i = 0; i < c->w * c->h; i++) {
        uint32_t p = c->px[i];
        fputc((int)(p & 255), f);
        fputc((int)((p >> 8) & 255), f);
        fputc((int)((p >> 16) & 255), f);
    }
    fclose(f);
}

static void add_disc(menu *m, const char *id, fzgx_disc_kind kind, const char *path, int rev, int le)
{
    fzgx_disc *d = &m->discs[m->ndiscs++];
    memset(d, 0, sizeof *d);
    d->kind = kind;
    snprintf(d->path, sizeof d->path, "%s", path);
    snprintf(d->game_id, sizeof d->game_id, "%s", id);
    d->revision = (uint8_t)rev;
    d->has_le = le;
}

static void base_menu(menu *m)
{
    memset(m, 0, sizeof *m);
    fzgx_config_defaults(&m->cfg);
    snprintf(m->build, sizeof m->build, "912d294, linked 2026-12-11T21:17Z");
    snprintf(m->players[0], sizeof m->players[0], "handheld");
    m->player_on[0] = true;
    for (int i = 1; i < 4; i++) snprintf(m->players[i], sizeof m->players[i], "-");
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s OUT_DIR\n", argv[0]);
        return 2;
    }
    size_t n = (size_t)FZGX_VIEW_W * FZGX_VIEW_H;
    uint32_t *bg_px = malloc(n * 4), *layer_px = malloc(n * 4), *out_px = malloc(n * 4);
    fzgx_canvas bg, layer, out;
    fzgx_canvas_init(&bg, bg_px, FZGX_VIEW_W, FZGX_VIEW_H);
    fzgx_canvas_init(&layer, layer_px, FZGX_VIEW_W, FZGX_VIEW_H);
    fzgx_canvas_init(&out, out_px, FZGX_VIEW_W, FZGX_VIEW_H);
    fzgx_view_paint_background(&bg);

    menu m;
    fzgx_view v;
    fzgx_view_anim a;

    base_menu(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01", 0, 1);
    m.card_state = 1;
    m.card_blocks = 251;
    m.card_free = 188;
    snprintf(m.card_path, sizeof m.card_path, FZGX_ROOT "/MemoryCardA.USA.raw");
    m.row = ROW_START;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_anim_reset(&a, &v);
    fzgx_view_draw(&out, &layer, &v, &a);
    write_ppm(argv[1], "main", &out);

    /* A PAL image among two discs, a setting selected, the card missing, a message. */
    add_disc(&m, "GFZP01", FZGX_DISC_IMAGE, FZGX_ROOT "/F-Zero GX (Europe) (En,Fr,De,Es,It).iso", 0, 0);
    m.disc = 1;
    m.card_state = 0;
    snprintf(m.card_path, sizeof m.card_path, FZGX_ROOT "/MemoryCardA.EUR.raw");
    m.row = ROW_FRAME_SKIP;
    m.cfg.frame_skip = FZGX_SKIP_HALF;
    m.cfg.overclock = 1;
    m.shaders_pending = 12;
    snprintf(m.message, sizeof m.message, "The game could not start (-1). This build has no game code yet.");
    snprintf(m.players[1], sizeof m.players[1], "Pro");
    m.player_on[1] = true;
    snprintf(m.players[2], sizeof m.players[2], "Joy-Con pair");
    m.player_on[2] = true;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_anim_reset(&a, &v);
    fzgx_view_draw(&out, &layer, &v, &a);
    write_ppm(argv[1], "main_pal", &out);

    /* The same PAL disc in the USA NRO: marked in the row and the panel, Start greyed, the toast says why. */
    snprintf(m.built_id, sizeof m.built_id, "GFZE01");
    m.row = ROW_START;
    menu_can_start(&m);
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_anim_reset(&a, &v);
    fzgx_view_draw(&out, &layer, &v, &a);
    write_ppm(argv[1], "main_wrong_nro", &out);
    m.built_id[0] = 0;

    base_menu(&m);
    m.row = ROW_DISC;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_anim_reset(&a, &v);
    fzgx_view_draw(&out, &layer, &v, &a);
    write_ppm(argv[1], "nodisc", &out);

    base_menu(&m);
    m.view = VIEW_DEBUG;
    m.drow = 14;
    m.cfg.debug[2] = FZGX_DBG_ONCE;
    m.cfg.debug[12] = FZGX_DBG_ALWAYS;
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_anim_reset(&a, &v);
    fzgx_view_draw(&out, &layer, &v, &a);
    write_ppm(argv[1], "debug", &out);

    /* Minus held for 1.2 s over the main screen. */
    base_menu(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01", 0, 1);
    m.row = ROW_ASPECT;
    menu_build_view(&m, 1800, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_anim_reset(&a, &v);
    fzgx_view_draw(&out, &layer, &v, &a);
    write_ppm(argv[1], "quit", &out);

    base_menu(&m);
    add_disc(&m, "GFZE01", FZGX_DISC_FOLDER, FZGX_ROOT "/disc/GFZE01", 0, 1);
    m.row = ROW_ONLINE;
    m.cfg.online = FZGX_ONLINE_JOIN;
    snprintf(m.cfg.online_address, sizeof m.cfg.online_address, "192.168.100.200:41990");
    menu_build_view(&m, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_anim_reset(&a, &v);
    fzgx_view_draw(&out, &layer, &v, &a);
    write_ppm(argv[1], "online_row", &out);

    menu_build_online(m.build, FZGX_ONLINE_HOST, "192.168.1.200", FZGX_NET_LISTEN, 0, 0, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_draw(&out, &layer, &v, NULL);
    write_ppm(argv[1], "online_host", &out);
    menu_build_online(m.build, FZGX_ONLINE_JOIN, "192.168.1.200", FZGX_NET_CARD, 700, 2048, -1, 3000, &v);
    fzgx_view_draw(&out, &layer, &v, NULL);
    write_ppm(argv[1], "online_join", &out);

    static const char *const LINES[] = { "FZeroGX-nx needs the memory of application mode.",
                                          "Start it by holding R while launching a game, not from the album.",
                                          "Press + to quit." };
    menu_build_notice("912d294, linked 2026-12-11T21:17Z", LINES, 3, -1, 3000, &v);
    fzgx_view_paint_static(&layer, &bg, v.screen);
    fzgx_view_draw(&out, &layer, &v, NULL);
    write_ppm(argv[1], "notice", &out);
    menu_build_progress("912d294, linked 2026-12-11T21:17Z", 4, 12, 0, "tev", 6400, 31000, &v);
    fzgx_view_draw(&out, &layer, &v, NULL);
    write_ppm(argv[1], "compile", &out);
    menu_build_progress("912d294, linked 2026-12-11T21:17Z", 12, 12, 1, "", 2100, 96000, &v);
    fzgx_view_draw(&out, &layer, &v, NULL);
    write_ppm(argv[1], "compiled", &out);
    free(bg_px);
    free(layer_px);
    free(out_px);
    return 0;
}
