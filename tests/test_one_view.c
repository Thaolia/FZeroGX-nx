/* One player per screen: the change of the game's view layout (src/launcher/one_view.c). */
#include "one_view.h"

#include <stdio.h>
#include <string.h>

static int g_failed;
#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            printf("%s:%d: FAILED: %s\n", __FILE__, __LINE__, #c);  \
            g_failed++;                                             \
        }                                                           \
    } while (0)

static float asp(const uint8_t *cameras, int i)
{
    float v;
    memcpy(&v, cameras + i * 0x1FC + 0x0C, sizeof v);
    return v;
}

/* The display of the view shown is enlarged onto the whole screen, the other views' is hidden. */
static void test_hud(void)
{
    static fzgx_sprite s[8];
    memset(s, 0, sizeof s);
    for (int i = 0; i < 8; i++) s[i].alpha = 1.0f, s[i].scale_x = s[i].scale_y = 1.0f;
    s[0].x = 160, s[0].y = 120;                        /* 0: a message in the middle of the top left quarter */
    s[1].x = 480, s[1].y = 120;                        /* 1: the same in the top right one */
    s[2].x = 320, s[2].y = 240, s[2].image = 0x9457;   /* 2: the dividing lines */
    s[3].x = 20, s[3].y = 30, s[3].image = 0x9401, s[3].flags = 0x8000000, s[3].wide_anchor_x = 10; /* 3: energy, top left corner */
    s[4].x = 500, s[4].y = 200, s[4].image = 0x940F;   /* 4: an energy light drawn after the views, top right */
    s[5].x = 320, s[5].y = 240, s[5].image = 0x1234;   /* 5: something else drawn after the views */
    const fzgx_view_range ranges[2] = { { 0, 2, 0 }, { 2, 4, 0 } }; /* 0-1 drawn by view 0 (hmm: by position), 2-3 too */
    const fzgx_view_range split[3] = { { 0, 1, 0 }, { 1, 2, 1 }, { 2, 4, 0 } };
    (void)ranges;
    fzgx_one_view_hud(s, 6, split, 3, 0);
    CHECK(s[0].x == 320 && s[0].y < 240 && s[0].alpha == 1.0f && s[0].scale_x == 1.25f); /* twice, then 0.625 */
    CHECK(s[1].alpha == 0.0f);
    CHECK(s[2].alpha == 0.0f);
    CHECK(s[3].alpha == 1.0f && s[3].scale_x == 2.0f * 0.6f && s[3].x < 320 && s[3].wide_anchor_x < 320);
    CHECK(s[4].alpha == 0.0f);              /* the other view's light */
    CHECK(s[5].x == 320 && s[5].y == 240 && s[5].alpha == 1.0f && s[5].scale_x == 1.0f);
    memset(s, 0, sizeof s);
    s[4].x = 500, s[4].y = 200, s[4].image = 0x940F, s[4].alpha = 1.0f, s[4].scale_x = s[4].scale_y = 1.0f;
    fzgx_one_view_hud(s, 5, split, 3, 1);
    CHECK(s[4].alpha == 1.0f && s[4].x != 500);
}

int main(void)
{
    test_hud();
    static uint8_t manager[0x78], cameras[4 * 0x1FC], before[4 * 0x1FC];
    const float full = 4.0f / 3.0f, stacked = full * 2.0f, side = full * 0.5f;
    for (int mode = 0; mode <= 11; mode++) {
        const float a = mode == 2 ? side : stacked;
        for (int i = 0; i < 4; i++) memcpy(cameras + i * 0x1FC + 0x0C, &a, sizeof a);
        memcpy(before, cameras, sizeof before);
        memset(manager, 0, sizeof manager);
        manager[0x48] = (uint8_t)mode;
        manager[0x49] = 2;
        fzgx_one_view_layout(manager, cameras, 1);
        if (mode == 1 || mode == 2) { /* two views, stacked or side by side: quarters, which have the screen's shape */
            CHECK(manager[0x48] == 8 && manager[0x49] == 2);
            CHECK(asp(cameras, 0) == full && asp(cameras, 1) == full);
            CHECK(asp(cameras, 2) == a && asp(cameras, 3) == a);
        } else {
            CHECK(manager[0x48] == mode && manager[0x49] == 2 && memcmp(cameras, before, sizeof before) == 0);
        }
    }
    /* Run again on quarters: nothing changes a second time; once the race is over the game's layout comes back. */
    for (int mode = 1; mode <= 2; mode++) {
        const float a = mode == 2 ? side : stacked;
        for (int i = 0; i < 4; i++) memcpy(cameras + i * 0x1FC + 0x0C, &a, sizeof a);
        memcpy(before, cameras, sizeof before);
        manager[0x48] = (uint8_t)mode;
        fzgx_one_view_layout(manager, cameras, 1);
        fzgx_one_view_layout(manager, cameras, 1);
        CHECK(manager[0x48] == 8 && asp(cameras, 0) == full);
        fzgx_one_view_layout(manager, cameras, 0);
        CHECK(manager[0x48] == mode && memcmp(cameras, before, sizeof before) == 0);
        fzgx_one_view_layout(manager, cameras, 0);
        CHECK(manager[0x48] == mode && memcmp(cameras, before, sizeof before) == 0);
    }
    /* Quarters the game chose itself (four players) are its own. */
    manager[0x48] = 1;
    fzgx_one_view_layout(manager, cameras, 1);
    manager[0x48] = 6; /* the game sets another layout */
    fzgx_one_view_layout(manager, cameras, 0);
    manager[0x48] = 8;
    memcpy(before, cameras, sizeof before);
    fzgx_one_view_layout(manager, cameras, 0);
    CHECK(manager[0x48] == 8 && memcmp(cameras, before, sizeof before) == 0);
    fzgx_one_view_layout(NULL, cameras, 1);
    fzgx_one_view_layout(manager, NULL, 1);
    if (g_failed) {
        printf("test_one_view: %d failed\n", g_failed);
        return 1;
    }
    printf("test_one_view: OK\n");
    return 0;
}
