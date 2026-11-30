/* EFB-to-texture copy conversion: every copy format and PE pixel format, with copy control words
 * built here from the register layout (format bits 4-6 and 3, intensity bit 15) and expected
 * values worked out by hand. */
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
    fzgx_copy_convert(control, pe, in, o);
    if (o[0] != r || o[1] != g || o[2] != b || o[3] != a) {
        fprintf(stderr, "%s:%d: got %d %d %d %d, want %d %d %d %d\n", __FILE__, line, o[0], o[1], o[2], o[3], r, g, b,
                a);
        g_fail = 1;
    }
}
#define CHECK_COPY(...) check(__LINE__, __VA_ARGS__)

enum { PE_RGB8 = 0, PE_RGBA6 = 1, PE_RGB565 = 2, PE_Z24 = 3 };

int main(void)
{
    /* EFB pixel (200, 100, 50, 77). Y = ((66 * 200 + 129 * 100 + 25 * 50 + 128) >> 8) + 16 = 123;
     * RGB8 has no alpha (255); Z24 (a depth copy, copied as colour) keeps the pixel as it is. */
    CHECK_COPY(ctl(1, 1), PE_RGB8, 123, 123, 123, 123);        /* I8 */
    CHECK_COPY(ctl(0, 1), PE_RGB8, 119, 119, 119, 119);        /* I4: 123 >> 4 = 7, x 17 */
    CHECK_COPY(ctl(2, 1), PE_RGB8, 119, 119, 119, 255);        /* IA4 */
    /* RGBA6: (203, 101, 48, 77), then Y = (27755 >> 8) + 16 = 124 */
    CHECK_COPY(ctl(3, 1), PE_RGBA6, 124, 124, 124, 77);        /* IA8 */
    CHECK_COPY(ctl(0, 0), PE_RGB8, 204, 204, 204, 204);        /* R4 */
    CHECK_COPY(ctl(2, 0), PE_Z24, 204, 204, 204, 68);          /* RA4 */
    CHECK_COPY(ctl(3, 0), PE_Z24, 200, 200, 200, 77);          /* RA8 */
    CHECK_COPY(ctl(4, 0), PE_RGB8, 206, 101, 49, 255);         /* RGB565 */
    CHECK_COPY(ctl(5, 0), PE_Z24, 204, 102, 51, 73);           /* RGB5A3, translucent: 4 bits + A3 */
    CHECK_COPY(ctl(5, 0), PE_RGB8, 206, 99, 49, 255);          /* RGB5A3, opaque: 5 bits */
    CHECK_COPY(ctl(6, 0), PE_Z24, 200, 100, 50, 77);           /* RGBA8 */
    CHECK_COPY(ctl(6, 0), PE_RGB565, 206, 101, 49, 255);       /* RGBA8 of an RGB565 EFB */
    /* YUVA8: U = (-9272 >> 8) + 128 = 91, V = (12228 >> 8) + 128 = 175 */
    CHECK_COPY(ctl(6, 1), PE_Z24, 123, 91, 175, 77);
    CHECK_COPY(ctl(7, 0), PE_Z24, 77, 77, 77, 77);             /* A8 */
    CHECK_COPY(ctl(7, 0), PE_RGB8, 255, 255, 255, 255);        /* A8 without EFB alpha */
    CHECK_COPY(ctl(8, 0), PE_RGB8, 200, 200, 200, 200);        /* R8 */
    CHECK_COPY(ctl(9, 0), PE_RGB8, 100, 100, 100, 100);        /* G8 */
    CHECK_COPY(ctl(10, 0), PE_RGB8, 50, 50, 50, 50);           /* B8 */
    CHECK_COPY(ctl(11, 0), PE_RGB8, 200, 200, 200, 100);       /* RG8 */
    CHECK_COPY(ctl(12, 0), PE_RGB8, 100, 100, 100, 50);        /* GB8 */
    CHECK_COPY(ctl(13, 0), PE_Z24, 200, 100, 50, 77);          /* no such format: unchanged */
    /* the half-size bit (9) and the clear bit (11) do not change the conversion */
    CHECK_COPY(ctl(1, 1) | 1u << 9 | 1u << 11, PE_RGB8, 123, 123, 123, 123);
    if (g_fail) return 1;
    puts("test_gx_copy: OK");
    return 0;
}
