/*
 * EFB-to-texture copy conversion of one pixel, written in the subset common to C99 and GLSL 4.60
 * like gx_tev_core.inc: gx_copy.c includes it as the reference model the tests check, the build
 * puts it between shaders/copy_pre.glsl and shaders/copy_main.glsl to make the copy pass's
 * fragment shader.
 *
 * The renderer keeps a texture copy as an RGBA8 image that texture maps at the copy's address
 * sample whatever format they declare. So the pass writes what the console's texture unit
 * returns for the copied data read in the copy's own texture format, with the same expansions as
 * gx_texture.c: I4 / R4 as (v, v, v, v) on 4 bits, IA as (i, i, i, a), RGB565 and RGB5A3
 * quantised and expanded.
 *
 * Copy control (BP 0x52, encodings from the decomp's GXFrameBuf.c, fn_80034BB8 and fn_8003526C):
 * format bits 4-6 plus bit 3 as its high bit (I4 0, I8 1, IA4/RA4 2, IA8/RA8 3, RGB565 4,
 * RGB5A3 5, RGBA8/YUVA8 6, A8 7, R8 8, G8 9, B8 10, RG8 11, GB8 12), bit 15 the intensity
 * (RGB to YUV) conversion the SDK sets for I4, I8, IA4, IA8 and YUVA8. The PE pixel format comes
 * first: RGB8 and RGB565 have no alpha (it reads 255), RGBA6 keeps 6 bits a component, RGB565 5,
 * 6 and 5.
 *
 * Depth copies: the SDK sets the PE pixel format to Z24 (3) for a Z format, and the pass then
 * reads the pixel's 24-bit depth z instead of its colour. Z4 (code 0) and Z8 (1) keep its high
 * byte, Z8M (9) the middle one, Z8L (10) the low one, read back as I4 / I8; Z16 (11) and Z16L
 * (12) keep the high and middle, or middle and low, bytes, read back as IA8 with the higher byte
 * as alpha; Z24X8 (6) reads back as RGBA8 with red the high byte, then green, blue, alpha 255.
 * This matches the z texturing model of gx_tev_core.inc (8 bits alpha, 16 bits alpha then red,
 * 24 bits red, green, blue): a depth copy used as a z texture gives the same depth back. The byte
 * order of the 16 and 24-bit formats is a model to check against console captures.
 *
 * Model choices to check against console captures: BT.601 studio-range YUV (Y 16-235), RG8 and
 * GB8 read back as IA8 with the first component as intensity, the second as alpha.
 *
 * The includer defines CP_GLOBAL and CP_FN (storage qualifiers).
 */

CP_GLOBAL int cp_r, cp_g, cp_b, cp_a;

CP_FN int cp_q4(int v)
{
    return (v >> 4) * 17;
}

CP_FN int cp_e5(int v)
{
    int x = v >> 3;
    return x * 8 + (x >> 2);
}

CP_FN int cp_e6(int v)
{
    int x = v >> 2;
    return x * 4 + (x >> 4);
}

CP_FN int cp_e3(int v)
{
    int x = v >> 5;
    return x * 32 + x * 4 + (x >> 1);
}

CP_FN void cp_set(int r, int g, int b, int a)
{
    cp_r = r;
    cp_g = g;
    cp_b = b;
    cp_a = a;
}

/* A depth copy of the 24-bit depth z into cp_r/g/b/a. */
CP_FN void cp_depth(int fmt, int z)
{
    int zh = (z >> 16) & 255;
    int zm = (z >> 8) & 255;
    int zl = z & 255;
    if (fmt == 0) {
        int v = cp_q4(zh);
        cp_set(v, v, v, v);
    } else if (fmt == 1) {
        cp_set(zh, zh, zh, zh);
    } else if (fmt == 9) {
        cp_set(zm, zm, zm, zm);
    } else if (fmt == 10) {
        cp_set(zl, zl, zl, zl);
    } else if (fmt == 11) {
        cp_set(zm, zm, zm, zh);
    } else if (fmt == 12) {
        cp_set(zl, zl, zl, zm);
    } else {
        cp_set(zh, zm, zl, 255);
    }
}

/* Converts the EFB pixel (r, g, b, a), 0-255, or for a depth copy (PE pixel format 3) its
 * 24-bit depth z, into cp_r/g/b/a. */
CP_FN void cp_convert(int control, int pe_format, int r, int g, int b, int a, int z)
{
    int fmt = ((control >> 4) & 7) + ((control >> 3) & 1) * 8;
    if (pe_format == 3) {
        cp_depth(fmt, z);
        return;
    }
    if (pe_format == 1) {
        r = cp_e6(r);
        g = cp_e6(g);
        b = cp_e6(b);
        a = cp_e6(a);
    } else if (pe_format == 2) {
        r = cp_e5(r);
        g = cp_e6(g);
        b = cp_e5(b);
        a = 255;
    } else if (pe_format == 0) {
        a = 255;
    }
    int yuv = (control >> 15) & 1;
    int y = ((66 * r + 129 * g + 25 * b + 128) >> 8) + 16;
    int i = yuv != 0 ? y : r;
    if (fmt == 0) {
        int v = cp_q4(i);
        cp_set(v, v, v, v);
    } else if (fmt == 1) {
        cp_set(i, i, i, i);
    } else if (fmt == 2) {
        int v = cp_q4(i);
        cp_set(v, v, v, cp_q4(a));
    } else if (fmt == 3) {
        cp_set(i, i, i, a);
    } else if (fmt == 4) {
        cp_set(cp_e5(r), cp_e6(g), cp_e5(b), 255);
    } else if (fmt == 5) {
        if ((a >> 5) == 7) cp_set(cp_e5(r), cp_e5(g), cp_e5(b), 255);
        else cp_set(cp_q4(r), cp_q4(g), cp_q4(b), cp_e3(a));
    } else if (fmt == 6) {
        if (yuv != 0) {
            int u = ((0 - 38 * r - 74 * g + 112 * b + 128) >> 8) + 128;
            int v = ((112 * r - 94 * g - 18 * b + 128) >> 8) + 128;
            cp_set(y, u, v, a);
        } else {
            cp_set(r, g, b, a);
        }
    } else if (fmt == 7) {
        cp_set(a, a, a, a);
    } else if (fmt == 8) {
        cp_set(r, r, r, r);
    } else if (fmt == 9) {
        cp_set(g, g, g, g);
    } else if (fmt == 10) {
        cp_set(b, b, b, b);
    } else if (fmt == 11) {
        cp_set(r, r, r, g);
    } else if (fmt == 12) {
        cp_set(g, g, g, b);
    } else {
        cp_set(r, g, b, a);
    }
}
