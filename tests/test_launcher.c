/* Host tests for the launcher's settings and disc scan (src/launcher/config.c, discscan.c). */
#include "config.h"
#include "discscan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { fprintf(stderr, "%s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); failures++; } } while (0)

static void make_boot(uint8_t *boot, const char *id, uint8_t rev)
{
    memset(boot, 0, 0x440);
    memcpy(boot, id, 6);
    boot[7] = rev;
    boot[0x1C] = 0xC2; boot[0x1D] = 0x33; boot[0x1E] = 0x9F; boot[0x1F] = 0x3D;
}

static void write_file(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (!f) return;
    fwrite(data, 1, n, f);
    fclose(f);
}

static void test_config(const char *dir)
{
    fzgx_config c;
    fzgx_config_defaults(&c);
    EQ(c.aspect, FZGX_ASPECT_4_3_STRETCH);   /* the owner's defaults of 2026-12-12: 4:3 stretch, EFB scale 1, frame skip auto */
    EQ(c.refresh_hz, 60);
    EQ(c.memcard_blocks, 251);
    EQ(c.efb_scale, 1);
    EQ(c.show_fps, 1);
    EQ(c.audio, 1);
    EQ(c.overclock, 0);
    EQ(c.frame_skip, FZGX_SKIP_AUTO);

    EQ(fzgx_config_parse(&c, "aspect = 4:3\r\nrefresh=50\n# comment\n\n  memcard_blocks = 2043  \ndisc = sdmc:/x y\nefb_scale = 1\nshow_fps = 0\naudio = 0\noverclock = 1\nframe_skip = half\n"), 0);
    EQ(c.aspect, FZGX_ASPECT_4_3);
    EQ(c.refresh_hz, 50);
    EQ(c.memcard_blocks, 2043);
    EQ(c.efb_scale, 1);
    EQ(c.show_fps, 0);
    EQ(c.audio, 0);
    EQ(c.overclock, 1);
    EQ(c.frame_skip, FZGX_SKIP_HALF);
    CHECK(!strcmp(c.disc, "sdmc:/x y"));

    EQ(c.online, FZGX_ONLINE_OFF);
    EQ(c.online_delay, 2);
    EQ(c.online_one_view, 1);
    CHECK(!c.online_address[0]);
    EQ(fzgx_config_parse(&c, "online_one_view = 2\n"), 1);
    EQ(c.online_one_view, 1);
    EQ(fzgx_config_parse(&c, "online_one_view = 0\n"), 0);
    EQ(c.online_one_view, 0);
    EQ(fzgx_config_parse(&c, "online = join\nonline_address = 192.168.100.200:41990\nonline_delay = 10\n"), 0);
    EQ(c.online, FZGX_ONLINE_JOIN);
    EQ(c.online_delay, 10);
    CHECK(!strcmp(c.online_address, "192.168.100.200:41990"));
    EQ(fzgx_config_parse(&c, "online = yes\nonline_address = 192.168.100.200.192.168.100\nonline_delay = 0\nonline_delay = 11\n"), 4);
    EQ(c.online, FZGX_ONLINE_JOIN);
    EQ(c.online_delay, 10);
    CHECK(!strcmp(c.online_address, "192.168.100.200:41990"));   /* kept, and saved with the rest below */
    {   /* the longest config there can be is saved and read back whole */
        fzgx_config big = c, r;
        memset(big.disc, 'd', sizeof big.disc - 1);
        big.disc[sizeof big.disc - 1] = 0;
        for (int i = 0; i < FZGX_DBG_COUNT; i++) big.debug[i] = FZGX_DBG_ALWAYS;
        char file[600];
        snprintf(file, sizeof file, "%s/big.ini", dir);
        EQ(fzgx_config_save(&big, file), 0);
        EQ(fzgx_config_load(&r, file), 0);
        CHECK(!memcmp(&big, &r, sizeof r));
        remove(file);
    }

    fzgx_config d;
    fzgx_config_defaults(&d);
    EQ(fzgx_config_parse(&d, "aspect = 21:9\nrefresh = 75\nmemcard_blocks = 250\nbogus\nunknown = 1\nrefresh = 6x\nefb_scale = 3\nshow_fps = 2\naudio = 2\noverclock = 2\nframe_skip = 2\n"), 11);
    EQ(d.aspect, FZGX_ASPECT_4_3_STRETCH);
    EQ(d.refresh_hz, 60);
    EQ(d.memcard_blocks, 251);
    EQ(d.efb_scale, 1);
    EQ(d.show_fps, 1);
    EQ(d.audio, 1);
    EQ(d.overclock, 0);
    EQ(d.frame_skip, FZGX_SKIP_AUTO);
    for (int a = 0; a < FZGX_ASPECT_COUNT; a++) {   /* every aspect parses back from its own name, "4:3 stretch" included */
        char line[40];
        snprintf(line, sizeof line, "aspect = %s\n", fzgx_aspect_name((fzgx_aspect)a));
        EQ(fzgx_config_parse(&d, line), 0);
        EQ(d.aspect, a);
        char text[1024];
        CHECK(fzgx_config_format(&d, text, sizeof text) > 0 && strstr(text, line + 0) != NULL);
    }
    for (int m = 0; m < FZGX_SKIP_COUNT; m++) {
        char line[40];
        snprintf(line, sizeof line, "frame_skip = %s\n", fzgx_skip_name(m));
        EQ(fzgx_config_parse(&d, line), 0);
        EQ(d.frame_skip, m);
    }
    CHECK(!strcmp(fzgx_skip_name(FZGX_SKIP_THIRD), "third") && !strcmp(fzgx_skip_name(99), "off"));

    /* Debug options: off by default, "once" is used up by the launch, "always" stays. */
    for (int i = 0; i < FZGX_DBG_COUNT; i++) EQ(d.debug[i], FZGX_DBG_OFF);
    EQ(fzgx_config_parse(&d, "debug_trace_boot = once\ndebug_gpu_profile = always\ndebug_sync_decode = off\n"), 0);
    EQ(d.debug[FZGX_DBG_TRACE_BOOT], FZGX_DBG_ONCE);
    EQ(d.debug[FZGX_DBG_GPU_PROFILE], FZGX_DBG_ALWAYS);
    EQ(fzgx_config_parse(&d, "debug_trace_boot = sometimes\ndebug_nothing = once\ndebug_ = once\n"), 3);
    EQ(d.debug[FZGX_DBG_TRACE_BOOT], FZGX_DBG_ONCE);
    fzgx_config saved = d;
    unsigned mask = fzgx_config_debug_take(&d);
    EQ(mask, (1u << FZGX_DBG_TRACE_BOOT) | (1u << FZGX_DBG_GPU_PROFILE));
    EQ(d.debug[FZGX_DBG_TRACE_BOOT], FZGX_DBG_OFF);
    EQ(d.debug[FZGX_DBG_GPU_PROFILE], FZGX_DBG_ALWAYS);
    EQ(fzgx_config_debug_take(&d), 1u << FZGX_DBG_GPU_PROFILE);      /* the once option is gone from the next launch */
    CHECK(!strcmp(fzgx_dbg_name(FZGX_DBG_CAPTURE_FRAMES), "capture_frames"));
    EQ(fzgx_dbg_id_from("sync_decode"), FZGX_DBG_SYNC_DECODE);
    EQ(fzgx_dbg_id_from("uber_only"), FZGX_DBG_UBER_ONLY);
    EQ(fzgx_dbg_id_from("no_fmt_reuse"), FZGX_DBG_NO_FMT_REUSE);
    EQ(fzgx_dbg_id_from("dl_copy_all"), FZGX_DBG_DL_COPY_ALL);
    EQ(fzgx_dbg_id_from("desc_rewrite"), FZGX_DBG_DESC_REWRITE);
    EQ(fzgx_dbg_id_from("desc_inplace"), FZGX_DBG_DESC_INPLACE);
    EQ(fzgx_dbg_id_from("dl_check"), FZGX_DBG_DL_CHECK);
    EQ(fzgx_dbg_id_from("state_hash"), FZGX_DBG_STATE_HASH);
    EQ(fzgx_dbg_id_from("deterministic"), FZGX_DBG_DETERMINISTIC);
    EQ(fzgx_dbg_id_from("cpu_pilot"), FZGX_DBG_CPU_PILOT);
    EQ(FZGX_DBG_DL_CHECK, FZGX_DBG_COUNT - 4);   /* each added last: the bits of a saved debug mask and the view's order stay */
    EQ(FZGX_DBG_STATE_HASH, FZGX_DBG_COUNT - 3);
    EQ(FZGX_DBG_DETERMINISTIC, FZGX_DBG_COUNT - 2);
    EQ(FZGX_DBG_CPU_PILOT, FZGX_DBG_COUNT - 1);
    EQ(fzgx_dbg_id_from("nothing"), -1);
    EQ(fzgx_dbg_mode_from("always"), FZGX_DBG_ALWAYS);
    EQ(fzgx_dbg_mode_from("1"), -1);
    fzgx_dbg_set_run(1u << FZGX_DBG_FRAME_UNCACHED);
    CHECK(fzgx_dbg_on(FZGX_DBG_FRAME_UNCACHED) && !fzgx_dbg_on(FZGX_DBG_SYNC_DECODE) && !fzgx_dbg_on(99));
    fzgx_dbg_set_run(0);
    char sbuf[1024];
    CHECK(fzgx_config_format(&saved, sbuf, sizeof sbuf) > 0);
    CHECK(strstr(sbuf, "debug_trace_boot = once\n") && strstr(sbuf, "debug_gpu_profile = always\n"));
    fzgx_config back;
    fzgx_config_defaults(&back);
    EQ(fzgx_config_parse(&back, sbuf), 0);
    CHECK(!memcmp(back.debug, saved.debug, sizeof back.debug));

    char buf[1024];
    CHECK(fzgx_config_format(&c, buf, sizeof buf) > 0);
    fzgx_config e;
    fzgx_config_defaults(&e);
    EQ(fzgx_config_parse(&e, buf), 0);
    CHECK(!memcmp(&e, &c, sizeof c));
    EQ(fzgx_config_format(&c, buf, 10), -1);

    char path[512];
    snprintf(path, sizeof path, "%s/config.ini", dir);
    remove(path);
    EQ(fzgx_config_load(&e, path), 1);
    EQ(e.memcard_blocks, 251);
    EQ(fzgx_config_save(&c, path), 0);
    EQ(fzgx_config_load(&e, path), 0);
    CHECK(!memcmp(&e, &c, sizeof c));

    /* the longest file: a disc path that fills the field and every debug option on */
    fzgx_config big = c;
    memset(big.disc, 'x', sizeof big.disc - 1);
    big.disc[sizeof big.disc - 1] = 0;
    for (int i = 0; i < FZGX_DBG_COUNT; i++) big.debug[i] = FZGX_DBG_ALWAYS;
    EQ(fzgx_config_save(&big, path), 0);
    EQ(fzgx_config_load(&e, path), 0);
    CHECK(!memcmp(&e, &big, sizeof big));

    EQ(fzgx_memcard_mbits(59), 4);
    EQ(fzgx_memcard_mbits(251), 16);
    EQ(fzgx_memcard_mbits(2043), 128);
    EQ(fzgx_memcard_mbits(252), 0);
}

static void test_boot(void)
{
    uint8_t boot[0x440];
    char id[7];
    uint8_t rev;
    make_boot(boot, "GFZE01", 0);
    EQ(fzgx_parse_boot(boot, sizeof boot, id, &rev), 1);
    CHECK(!strcmp(id, "GFZE01"));
    EQ(fzgx_parse_boot(boot, 0x43F, id, &rev), 0);
    make_boot(boot, "GALE01", 0);
    EQ(fzgx_parse_boot(boot, sizeof boot, id, &rev), 0);
    make_boot(boot, "GFZP01", 2);
    boot[0x1F] ^= 1;
    EQ(fzgx_parse_boot(boot, sizeof boot, id, &rev), 0);
    CHECK(!strcmp(fzgx_region("GFZJ01"), "JAP"));
    CHECK(fzgx_region("GFZX01") == NULL);
}

static void test_scan(const char *dir)
{
    char root[512], p[700];
    snprintf(root, sizeof root, "%s/scan", dir);
    mkdir(root, 0777);
    snprintf(p, sizeof p, "%s/disc", root); mkdir(p, 0777);
    snprintf(p, sizeof p, "%s/disc/GFZE01", root); mkdir(p, 0777);
    snprintf(p, sizeof p, "%s/disc/GFZE01/sys", root); mkdir(p, 0777);
    snprintf(p, sizeof p, "%s/disc/GFZE01/le", root); mkdir(p, 0777);
    snprintf(p, sizeof p, "%s/disc/junk", root); mkdir(p, 0777);
    uint8_t boot[0x440];
    make_boot(boot, "GFZE01", 0);
    snprintf(p, sizeof p, "%s/disc/GFZE01/sys/boot.bin", root);
    write_file(p, boot, sizeof boot);
    snprintf(p, sizeof p, "%s/disc/GFZE01/le/manifest.json", root);
    write_file(p, "{}", 2);
    make_boot(boot, "GFZP01", 1);
    snprintf(p, sizeof p, "%s/F-Zero GX.ISO", root);
    write_file(p, boot, sizeof boot);
    make_boot(boot, "GALE01", 0);
    snprintf(p, sizeof p, "%s/other.iso", root);
    write_file(p, boot, sizeof boot);
    snprintf(p, sizeof p, "%s/short.gcm", root);
    write_file(p, boot, 0x100);

    fzgx_disc discs[FZGX_MAX_DISCS];
    int n = fzgx_scan_discs(root, discs, FZGX_MAX_DISCS);
    EQ(n, 2);
    int folder = -1, image = -1;
    for (int i = 0; i < n; i++) {
        if (discs[i].kind == FZGX_DISC_FOLDER) folder = i;
        else image = i;
    }
    CHECK(folder >= 0 && image >= 0);
    if (folder >= 0) {
        CHECK(!strcmp(discs[folder].game_id, "GFZE01"));
        EQ(discs[folder].has_le, 1);
    }
    if (image >= 0) {
        CHECK(!strcmp(discs[image].game_id, "GFZP01"));
        EQ(discs[image].revision, 1);
    }
    EQ(fzgx_scan_discs(root, discs, 1), 1);
    snprintf(p, sizeof p, "%s/nothing-here", dir);
    EQ(fzgx_scan_discs(p, discs, FZGX_MAX_DISCS), 0);
}

/* The PAL NRO sits in its own folder: the discs of the data folder come first, its own folder's after. */
static void test_scan_dirs(const char *dir)
{
    char data[512], own[512], p[700];
    snprintf(data, sizeof data, "%s/data", dir);
    snprintf(own, sizeof own, "%s/own", dir);
    mkdir(data, 0777);
    mkdir(own, 0777);
    uint8_t boot[0x440];
    make_boot(boot, "GFZE01", 0);
    snprintf(p, sizeof p, "%s/usa.iso", data);
    write_file(p, boot, sizeof boot);
    make_boot(boot, "GFZP01", 0);
    snprintf(p, sizeof p, "%s/pal.iso", own);
    write_file(p, boot, sizeof boot);

    fzgx_disc discs[FZGX_MAX_DISCS];
    EQ(fzgx_scan_disc_dirs(data, own, discs, FZGX_MAX_DISCS), 2);
    CHECK(!strcmp(discs[0].game_id, "GFZE01"));
    CHECK(!strcmp(discs[1].game_id, "GFZP01"));
    EQ(fzgx_scan_disc_dirs(data, NULL, discs, FZGX_MAX_DISCS), 1);
    EQ(fzgx_scan_disc_dirs(data, "", discs, FZGX_MAX_DISCS), 1);
    EQ(fzgx_scan_disc_dirs(data, data, discs, FZGX_MAX_DISCS), 1); /* never listed twice */
    snprintf(p, sizeof p, "%s/", data);
    EQ(fzgx_scan_disc_dirs(data, p, discs, FZGX_MAX_DISCS), 1);
    EQ(fzgx_scan_disc_dirs(data, own, discs, 1), 1);
    CHECK(!strcmp(discs[0].game_id, "GFZE01"));
    EQ(fzgx_scan_disc_dirs(data, p, discs, FZGX_MAX_DISCS), 1);
    CHECK(strstr(discs[0].path, "//") == NULL);
    EQ(fzgx_scan_discs(p, discs, FZGX_MAX_DISCS), 1); /* a folder given with its slash */
    CHECK(strstr(discs[0].path, "//") == NULL);

    /* One folder on the SD card, whatever the case argv[0] spells it with (two folders here, to see the skip). */
    char upper[512];
    snprintf(upper, sizeof upper, "%s/DATA", dir);
    mkdir(upper, 0777);
    make_boot(boot, "GFZJ01", 0);
    snprintf(p, sizeof p, "%s/jpn.iso", upper);
    write_file(p, boot, sizeof boot);
    EQ(fzgx_scan_disc_dirs(data, upper, discs, FZGX_MAX_DISCS), 1);

    char d[64];
    EQ(fzgx_program_dir("sdmc:/switch/fzerogx_pal/fzerogx.nro", d, sizeof d), 1);
    CHECK(!strcmp(d, "sdmc:/switch/fzerogx_pal"));
    EQ(fzgx_program_dir("sdmc:/fzerogx.nro", d, sizeof d), 1);
    CHECK(!strcmp(d, "sdmc:/"));
    EQ(fzgx_program_dir("fzerogx.nro", d, sizeof d), 0);
    EQ(fzgx_program_dir(NULL, d, sizeof d), 0);
    EQ(fzgx_program_dir("sdmc:/switch/fzerogx_pal/fzerogx.nro", d, 8), 0); /* does not fit */
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    test_config(dir);
    test_boot();
    test_scan(dir);
    test_scan_dirs(dir);
    if (failures) {
        fprintf(stderr, "test_launcher: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_launcher: OK\n");
    return 0;
}
