/* EFB-to-texture copy conversion: every copy format, depth copies included, and PE pixel format,
 * with copy control words built here from the register layout (format bits 4-6 and 3, intensity
 * bit 15) and expected values worked out by hand. */
#include <stdio.h>

#include "gx_copy.h"

static int g_fail;

/* copy control for a 4-bit format code, with or without the intensity conversion; the top byte
 * (the register number, as the decoder keeps it) must be ignored */
static uint32_t ctl(unsigned fmt, unsigned yuv)
{
    return 0x52u << 24 | (fmt & 7) << 4 | (fmt >> 3) << 3 | (yuv ? 3u : 2u) << 15;
}

static void check(int line, uint32_t control, unsigned pe, int r, int g, int b, int a)
{
    static const uint8_t in[4] = {200, 100, 50, 77};
    uint8_t o[4];
    fzgx_copy_convert(control, pe, in, 0xFFABCDEFu, o); /* depth 0xABCDEF (bits above 24 ignored) */
    if (o[0] != r || o[1] != g || o[2] != b || o[3] != a) {
        fprintf(stderr, "%s:%d: got %d %d %d %d, want %d %d %d %d\n", __FILE__, line, o[0], o[1], o[2], o[3], r, g, b,
                a);
        g_fail = 1;
    }
}
#define CHECK_COPY(...) check(__LINE__, __VA_ARGS__)

enum { PE_RGB8 = 0, PE_RGBA6 = 1, PE_RGB565 = 2, PE_Z24 = 3 };

/* M-153 (console 2026-12-10): in Practice the screen of mode 1 submode 18 copies the EFB at 560x400 to the address
 * (0x00b98f40) where the grid screen's 640x480 copy of the frame before sits. The map of 560x400 read the stale 640x480
 * image (first copy image of that address) and the new image was never read. The values are the log's. */
static void check_pick(void)
{
    const fzgx_copy_key keys[] = {
        {0x00cc4f80u, 320, 224, 1029}, /* the ship window of the grid screen */
        {0x00b98f40u, 640, 480, 1029}, /* the grid screen's snapshot, copied for the last time in frame 1029 */
        {0x00c73b80u, 640, 396, 1031},
        {0x00b98f40u, 560, 400, 1031}, /* the submode 18 copy of frame 1031 */
    };
    int got = fzgx_copy_pick(keys, 4, 0x00b98f40u, 560, 400);
    if (got != 3) {
        fprintf(stderr, "%s: map 560x400 at 0x00b98f40 picked image %d, want 3\n", __FILE__, got);
        g_fail = 1;
    }
    got = fzgx_copy_pick(keys, 4, 0x00b98f40u, 640, 480);
    if (got != 1) {
        fprintf(stderr, "%s: map 640x480 at 0x00b98f40 picked image %d, want 1\n", __FILE__, got);
        g_fail = 1;
    }
    /* no image of the exact size: the most recently copied one at that address */
    got = fzgx_copy_pick(keys, 4, 0x00b98f40u, 320, 200);
    if (got != 3) {
        fprintf(stderr, "%s: map 320x200 at 0x00b98f40 picked image %d, want the newest, 3\n", __FILE__, got);
        g_fail = 1;
    }
    if (fzgx_copy_pick(keys, 4, 0x00123400u, 320, 224) != -1) {
        fprintf(stderr, "%s: an address no copy went to picked an image\n", __FILE__);
        g_fail = 1;
    }
    if (fzgx_copy_pick(keys, 0, 0x00b98f40u, 640, 480) != -1) {
        fprintf(stderr, "%s: no copy images picked one\n", __FILE__);
        g_fail = 1;
    }
}

int main(void)
{
    /* EFB pixel (200, 100, 50, 77). Y = ((66 * 200 + 129 * 100 + 25 * 50 + 128) >> 8) + 16 = 123;
     * RGB8 has no alpha (255); RGBA6 keeps it, the pixel becoming (203, 101, 48, 77). */
    CHECK_COPY(ctl(1, 1), PE_RGB8, 123, 123, 123, 123);        /* I8 */
    CHECK_COPY(ctl(0, 1), PE_RGB8, 119, 119, 119, 119);        /* I4: 123 >> 4 = 7, x 17 */
    CHECK_COPY(ctl(2, 1), PE_RGB8, 119, 119, 119, 255);        /* IA4 */
    /* RGBA6: (203, 101, 48, 77), then Y = (27755 >> 8) + 16 = 124 */
    CHECK_COPY(ctl(3, 1), PE_RGBA6, 124, 124, 124, 77);        /* IA8 */
    CHECK_COPY(ctl(0, 0), PE_RGB8, 204, 204, 204, 204);        /* R4 */
    CHECK_COPY(ctl(2, 0), PE_RGBA6, 204, 204, 204, 68);        /* RA4 */
    CHECK_COPY(ctl(3, 0), PE_RGBA6, 203, 203, 203, 77);        /* RA8 */
    CHECK_COPY(ctl(4, 0), PE_RGB8, 206, 101, 49, 255);         /* RGB565 */
    CHECK_COPY(ctl(5, 0), PE_RGBA6, 204, 102, 51, 73);         /* RGB5A3, translucent: 4 bits + A3 */
    CHECK_COPY(ctl(5, 0), PE_RGB8, 206, 99, 49, 255);          /* RGB5A3, opaque: 5 bits */
    CHECK_COPY(ctl(6, 0), PE_RGBA6, 203, 101, 48, 77);         /* RGBA8 */
    CHECK_COPY(ctl(6, 0), PE_RGB565, 206, 101, 49, 255);       /* RGBA8 of an RGB565 EFB */
    /* YUVA8 of (203, 101, 48): Y 124, U = (-9684 >> 8) + 128 = 90, V = (12506 >> 8) + 128 = 176 */
    CHECK_COPY(ctl(6, 1), PE_RGBA6, 124, 90, 176, 77);
    CHECK_COPY(ctl(7, 0), PE_RGBA6, 77, 77, 77, 77);           /* A8 */
    CHECK_COPY(ctl(7, 0), PE_RGB8, 255, 255, 255, 255);        /* A8 without EFB alpha */
    CHECK_COPY(ctl(8, 0), PE_RGB8, 200, 200, 200, 200);        /* R8 */
    CHECK_COPY(ctl(9, 0), PE_RGB8, 100, 100, 100, 100);        /* G8 */
    CHECK_COPY(ctl(10, 0), PE_RGB8, 50, 50, 50, 50);           /* B8 */
    CHECK_COPY(ctl(11, 0), PE_RGB8, 200, 200, 200, 100);       /* RG8 */
    CHECK_COPY(ctl(12, 0), PE_RGB8, 100, 100, 100, 50);        /* GB8 */
    CHECK_COPY(ctl(13, 0), PE_RGBA6, 203, 101, 48, 77);        /* no such format: unchanged */
    /* the half-size bit (9) and the clear bit (11) do not change the conversion */
    CHECK_COPY(ctl(1, 1) | 1u << 9 | 1u << 11, PE_RGB8, 123, 123, 123, 123);

    /* depth copies (PE Z24): depth 0xABCDEF, the colour is not read */
    CHECK_COPY(ctl(0, 0), PE_Z24, 170, 170, 170, 170);         /* Z4: 0xAB >> 4 = 10, x 17 */
    CHECK_COPY(ctl(1, 0), PE_Z24, 0xAB, 0xAB, 0xAB, 0xAB);     /* Z8 */
    CHECK_COPY(ctl(9, 0), PE_Z24, 0xCD, 0xCD, 0xCD, 0xCD);     /* Z8M */
    CHECK_COPY(ctl(10, 0), PE_Z24, 0xEF, 0xEF, 0xEF, 0xEF);    /* Z8L */
    CHECK_COPY(ctl(11, 0), PE_Z24, 0xCD, 0xCD, 0xCD, 0xAB);    /* Z16 (code 0xB) as IA8 */
    CHECK_COPY(ctl(12, 0), PE_Z24, 0xEF, 0xEF, 0xEF, 0xCD);    /* Z16L as IA8 */
    CHECK_COPY(ctl(6, 0), PE_Z24, 0xAB, 0xCD, 0xEF, 0xFF);     /* Z24X8 as RGBA8 */
    check_pick();
    if (g_fail) return 1;
    puts("test_gx_copy: OK");
    return 0;
}
