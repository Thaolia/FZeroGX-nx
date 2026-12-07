/*
 * XF (transform unit) evaluation for one vertex, written in the subset common to C99 and GLSL 4.60
 * (floats, ints and functions; no pointers, no arrays, no int-as-bool), like gx_tev_core.inc:
 * gx_xf.c includes it as the reference model the tests check, the build appends it to
 * shaders/xf_pre.glsl to make the vertex ubershader.
 *
 * The includer defines XF_GLOBAL and XF_FN (storage qualifiers), XF_W(i) and XF_F(i) (word i of
 * the uniform block as int bits and as float, see fzgx_xf_uniforms), XF_ROWDOT(row, x, y, z, w)
 * (words 4 * row to 4 * row + 3 of the block times x, y, z, w, summed in that order), XF_SQRT(x),
 * XF_TOF(i) (int to float), and the vertex hooks xv_pos(i), xv_nrm(i), xv_bnm(i) and xv_tan(i) (binormal and
 * tangent, 0 without NBT), xv_clr(c, i) (0-1), xv_tex(t, i) and xv_idx(n) (0: position/normal
 * matrix row, 1-8: texture matrix rows of texgens 0-7).
 *
 * Model: position matrix rows from XF 0x000-0x0FF, normal matrix rows from 0x400 (3 words a row),
 * projection from registers 0x1020-0x1026, colour channels 0x1009-0x1011 with the lights at
 * 0x600, texgens 0x103F-0x1047 with dual texture transform 0x1012 and 0x1050-0x1057. The output
 * position is GX clip space (perspective w = -z); converting it to the renderer's clip space is
 * the shader entry point's job. Lighting is computed in floats; the console's fixed-point
 * rounding is not modelled. A missing vertex colour reads as white.
 */

/* Outputs: clip position, colour channels 0 and 1 (RGBA, 0-1), texture coordinates S, T, Q. */
XF_GLOBAL float xo_px, xo_py, xo_pz, xo_pw;
XF_GLOBAL float xo_c0r, xo_c0g, xo_c0b, xo_c0a, xo_c1r, xo_c1g, xo_c1b, xo_c1a;
XF_GLOBAL float xo_s0, xo_t0, xo_q0, xo_s1, xo_t1, xo_q1, xo_s2, xo_t2, xo_q2, xo_s3, xo_t3, xo_q3;
XF_GLOBAL float xo_s4, xo_t4, xo_q4, xo_s5, xo_t5, xo_q5, xo_s6, xo_t6, xo_q6, xo_s7, xo_t7, xo_q7;

/* View-space position, normal, binormal and tangent (the three vectors normalised). */
XF_GLOBAL float xf_vx, xf_vy, xf_vz, xf_nx, xf_ny, xf_nz;
/* Light sums of the channel being lit (xf_light_rgb, xf_light_a). */
XF_GLOBAL float xf_lr, xf_lg, xf_lb, xf_la;
XF_GLOBAL float xf_bx, xf_by, xf_bz, xf_tx, xf_ty, xf_tz;

XF_FN int xf_bits(int w, int shift, int mask)
{
    return (w >> shift) & mask;
}

XF_FN float xf_max(float a, float b)
{
    return a > b ? a : b;
}

XF_FN float xf_clamp01(float a)
{
    return a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a);
}

/* Word of the uniform block that holds XF memory address a: 0x000-0x0FF matrices (0-255),
 * 0x400-0x45F normal matrices (256-351), 0x500-0x5FF post matrices (352-607), 0x600-0x67F lights
 * (608-735). An address past the end of its range wraps inside it. */
XF_FN int xf_mem(int a)
{
    if (a < 0x400) return a & 255;
    if (a < 0x500) return 256 + (a - 0x400) % 96;
    if (a < 0x600) return 352 + ((a - 0x500) & 255);
    return 608 + ((a - 0x600) & 127);
}

XF_FN float xf_memf(int a)
{
    return XF_F(xf_mem(a));
}

/* XF register 0x1000 + n, n < 0x58 (words 736-823). */
XF_FN int xf_reg(int n)
{
    return XF_W(736 + n);
}

XF_FN float xf_regf(int n)
{
    return XF_F(736 + n);
}

/* A position or texture matrix row: 4 words at XF address a, a multiple of 4 (matrix indices are 6 bits,
 * so a < 0x100 up to the row offsets; the address wraps inside 0x000-0x0FF). One read of the
 * block's 16-byte unit: the general xf_mem read was most of a specialised shader's code (46 KB of
 * the median one, 13 KB with the rows read like this), and each shader switch costs the GPU time to
 * fetch it. */
XF_FN float xf_row4(int a, float x, float y, float z, float w)
{
    return XF_ROWDOT((a & 255) >> 2, x, y, z, w);
}

/* A post-transform matrix row: 4 words at XF address a, a multiple of 4, wrapping inside 0x500-0x5FF
 * (words 352-607 of the block, units 88-151). */
XF_FN float xf_row4_post(int a, float x, float y, float z, float w)
{
    return XF_ROWDOT(88 + (((a - 0x500) & 255) >> 2), x, y, z, w);
}

/* Word of a normal matrix at XF address a, 0x400 up to 0x400 + 95 + 8: past the 96 words the
 * block holds (0x400-0x45F, words 256-351) it wraps to the first. */
XF_FN float xf_nw(int a)
{
    int k = a - 0x400;
    return XF_F(256 + (k >= 96 ? k - 96 : k));
}

XF_FN float xf_row3(int a, float x, float y, float z)
{
    return xf_nw(a) * x + xf_nw(a + 1) * y + xf_nw(a + 2) * z;
}

/* Component comp (0 R ... 3 A) of a colour word 0xRRGGBBAA. */
XF_FN float xf_unpack(int w, int comp)
{
    return XF_TOF(xf_bits(w, 24 - 8 * comp, 255)) / 255.0f;
}

/* Vertex colour c, white when the vertex descriptor (word 824, CP VCD low) does not send it. */
XF_FN float xf_vcolor(int c, int comp)
{
    if (xf_bits(XF_W(824), 13 + 2 * c, 3) == 0) return 1.0f;
    return xv_clr(c, comp);
}

/* Diffuse and attenuation factor of light l for the channel control word ctl. */
XF_FN float xf_light_factor(int ctl, int l)
{
    int base = 0x600 + l * 16;
    float px = xf_memf(base + 10);
    float py = xf_memf(base + 11);
    float pz = xf_memf(base + 12);
    float dx = xf_memf(base + 13);
    float dy = xf_memf(base + 14);
    float dz = xf_memf(base + 15);
    float a0 = xf_memf(base + 4);
    float a1 = xf_memf(base + 5);
    float a2 = xf_memf(base + 6);
    float k0 = xf_memf(base + 7);
    float k1 = xf_memf(base + 8);
    float k2 = xf_memf(base + 9);
    int attn_on = xf_bits(ctl, 9, 1);
    int spot = xf_bits(ctl, 10, 1);
    int diff = xf_bits(ctl, 7, 3);
    float lx = px - xf_vx;
    float ly = py - xf_vy;
    float lz = pz - xf_vz;
    float attn = 1.0f;

    if (attn_on != 0 && spot == 0) {
        /* Specular: the position words hold the light direction, the direction words the
         * half-angle vector. */
        lx = px;
        ly = py;
        lz = pz;
    }
    float d2 = lx * lx + ly * ly + lz * lz;
    float d = XF_SQRT(d2);
    if (d > 0.0f) {
        lx = lx / d;
        ly = ly / d;
        lz = lz / d;
    }
    float nl = lx * xf_nx + ly * xf_ny + lz * xf_nz;
    if (attn_on != 0) {
        float c = 0.0f;
        float k = 0.0f;
        if (spot != 0) {
            c = xf_max(0.0f, lx * dx + ly * dy + lz * dz);
            k = k0 + k1 * d + k2 * d2;
        } else {
            if (nl >= 0.0f) c = xf_max(0.0f, xf_nx * dx + xf_ny * dy + xf_nz * dz);
            k = k0 + k1 * c + k2 * c * c;
        }
        float a = xf_max(0.0f, a0 + a1 * c + a2 * c * c);
        attn = k != 0.0f ? a / k : 0.0f;
    }
    float df = 1.0f;
    if (diff == 1) df = nl;
    else if (diff >= 2) df = xf_max(0.0f, nl);
    return attn * df;
}

/* 8, read from the block (word 825) rather than written as a constant: a loop with a constant
 * bound is unrolled by the shader compiler, and the light loops then inlined 32 copies of the
 * light code (200 KB of vertex shader). */
XF_FN int xf_loop_lights(void)
{
    return XF_W(825);
}

XF_FN int xf_light_on(int ctl, int l)
{
    return l < 4 ? xf_bits(ctl, 2 + l, 1) : xf_bits(ctl, 7 + l, 1);
}

XF_FN float xf_light_color(int l, int comp)
{
    return xf_unpack(XF_W(xf_mem(0x600 + l * 16 + 3)), comp);
}

/* Material and ambient: the register colours (0x100C/0x100D, 0x100A/0x100B) or the vertex's. */
XF_FN float xf_material(int ctl, int chan, int comp)
{
    return xf_bits(ctl, 0, 1) != 0 ? xf_vcolor(chan, comp) : xf_unpack(xf_reg(0x0C + chan), comp);
}

XF_FN float xf_ambient(int ctl, int chan, int comp)
{
    return xf_bits(ctl, 6, 1) != 0 ? xf_vcolor(chan, comp) : xf_unpack(xf_reg(0x0A + chan), comp);
}

XF_FN void xf_set_color(int chan, int comp, float v)
{
    int i = chan * 4 + comp;
    if (i == 0) xo_c0r = v;
    else if (i == 1) xo_c0g = v;
    else if (i == 2) xo_c0b = v;
    else if (i == 3) xo_c0a = v;
    else if (i == 4) xo_c1r = v;
    else if (i == 5) xo_c1g = v;
    else if (i == 6) xo_c1b = v;
    else xo_c1a = v;
}

XF_FN float xf_color(int chan, int comp)
{
    int i = chan * 4 + comp;
    if (i == 0) return xo_c0r;
    if (i == 1) return xo_c0g;
    if (i == 2) return xo_c0b;
    if (i == 3) return xo_c0a;
    if (i == 4) return xo_c1r;
    if (i == 5) return xo_c1g;
    if (i == 6) return xo_c1b;
    return xo_c1a;
}

/* Light l's contribution to the RGB (control word cc) or alpha (ac) sums, when the control word
 * enables it. */
XF_FN void xf_light_rgb(int cc, int l)
{
    if (xf_light_on(cc, l) != 0) {
        float f = xf_light_factor(cc, l);
        xf_lr += f * xf_light_color(l, 0);
        xf_lg += f * xf_light_color(l, 1);
        xf_lb += f * xf_light_color(l, 2);
    }
}

XF_FN void xf_light_a(int ac, int l)
{
    if (xf_light_on(ac, l) != 0) xf_la += xf_light_factor(ac, l) * xf_light_color(l, 3);
}

/* A specialised shader (src/tools/tev_spec.py) replaces these loops with one call per light,
 * channel or texgen: with its control words constant, the compiler then keeps only the lights
 * a channel enables. The ubershader keeps the loops (see xf_loop_lights). */
#ifndef XF_LIGHTS_RGB
#define XF_LIGHTS_RGB(cc) for (int l = 0; l < xf_loop_lights(); l++) xf_light_rgb(cc, l)
#endif
#ifndef XF_LIGHTS_A
#define XF_LIGHTS_A(ac) for (int l = 0; l < xf_loop_lights(); l++) xf_light_a(ac, l)
#endif
#ifndef XF_RUN_CHANNELS
#define XF_RUN_CHANNELS(n) for (int c = 0; c < (n); c++) xf_channel(c)
#endif
#ifndef XF_RUN_TEXGENS
#define XF_RUN_TEXGENS(n) for (int i = 0; i < (n); i++) xf_texgen(i)
#endif

/* Colour channel chan: RGB under control register 0x100E + chan, alpha under 0x1010 + chan. */
XF_FN void xf_channel(int chan)
{
    int cc = xf_reg(0x0E + chan);
    int ac = xf_reg(0x10 + chan);
    float r = xf_material(cc, chan, 0);
    float g = xf_material(cc, chan, 1);
    float b = xf_material(cc, chan, 2);
    float a = xf_material(ac, chan, 3);
    if (xf_bits(cc, 1, 1) != 0) {
        xf_lr = xf_ambient(cc, chan, 0);
        xf_lg = xf_ambient(cc, chan, 1);
        xf_lb = xf_ambient(cc, chan, 2);
        XF_LIGHTS_RGB(cc);
        r = r * xf_clamp01(xf_lr);
        g = g * xf_clamp01(xf_lg);
        b = b * xf_clamp01(xf_lb);
    }
    if (xf_bits(ac, 1, 1) != 0) {
        xf_la = xf_ambient(ac, chan, 3);
        XF_LIGHTS_A(ac);
        a = a * xf_clamp01(xf_la);
    }
    xf_set_color(chan, 0, r);
    xf_set_color(chan, 1, g);
    xf_set_color(chan, 2, b);
    xf_set_color(chan, 3, a);
}

XF_FN void xf_set_tex(int t, float s, float tt, float q)
{
    if (t == 0) { xo_s0 = s; xo_t0 = tt; xo_q0 = q; }
    else if (t == 1) { xo_s1 = s; xo_t1 = tt; xo_q1 = q; }
    else if (t == 2) { xo_s2 = s; xo_t2 = tt; xo_q2 = q; }
    else if (t == 3) { xo_s3 = s; xo_t3 = tt; xo_q3 = q; }
    else if (t == 4) { xo_s4 = s; xo_t4 = tt; xo_q4 = q; }
    else if (t == 5) { xo_s5 = s; xo_t5 = tt; xo_q5 = q; }
    else if (t == 6) { xo_s6 = s; xo_t6 = tt; xo_q6 = q; }
    else { xo_s7 = s; xo_t7 = tt; xo_q7 = q; }
}

/* Component comp (0 S, 1 T, 2 Q) of texgen t's output. */
XF_FN float xf_tex_out(int t, int comp)
{
    if (t == 0) return comp == 0 ? xo_s0 : (comp == 1 ? xo_t0 : xo_q0);
    if (t == 1) return comp == 0 ? xo_s1 : (comp == 1 ? xo_t1 : xo_q1);
    if (t == 2) return comp == 0 ? xo_s2 : (comp == 1 ? xo_t2 : xo_q2);
    if (t == 3) return comp == 0 ? xo_s3 : (comp == 1 ? xo_t3 : xo_q3);
    if (t == 4) return comp == 0 ? xo_s4 : (comp == 1 ? xo_t4 : xo_q4);
    if (t == 5) return comp == 0 ? xo_s5 : (comp == 1 ? xo_t5 : xo_q5);
    if (t == 6) return comp == 0 ? xo_s6 : (comp == 1 ? xo_t6 : xo_q6);
    return comp == 0 ? xo_s7 : (comp == 1 ? xo_t7 : xo_q7);
}

/* Texgen register 0x1040 + i: bit 1 STQ (3 rows) or ST (2 rows), bit 2 input ABC1 or AB11,
 * bits 4-6 type (0 matrix, 1 bump, 2-3 colour channel 0-1), bits 7-11 source row (0 position,
 * 1 normal, 3 binormal, 4 tangent, 5-12 texture coordinates 0-7), bits 12-14 bump source texgen,
 * bits 15-17 bump light (encodings from the decomp's GXSetTexCoordGen2).
 *
 * Bump (emboss): the source texgen's S, T, Q (computed before this one) plus the direction from
 * the vertex to the light's position (view space, normalised) projected on the tangent for S and
 * on the binormal for T. Which vector offsets which coordinate is a model to be checked against
 * console captures. */
XF_FN void xf_texgen(int i)
{
    int g = xf_reg(0x40 + i);
    int stq = xf_bits(g, 1, 1);
    int abc1 = xf_bits(g, 2, 1);
    int type = xf_bits(g, 4, 7);
    int row = xf_bits(g, 7, 31);
    float a = 0.0f;
    float b = 0.0f;
    float c = 1.0f;
    float s = 0.0f;
    float t = 0.0f;
    float q = 1.0f;

    if (row == 0) {
        a = xv_pos(0);
        b = xv_pos(1);
        c = xv_pos(2);
    } else if (row == 1) {
        a = xv_nrm(0);
        b = xv_nrm(1);
        c = xv_nrm(2);
    } else if (row == 3) {
        a = xv_bnm(0);
        b = xv_bnm(1);
        c = xv_bnm(2);
    } else if (row == 4) {
        a = xv_tan(0);
        b = xv_tan(1);
        c = xv_tan(2);
    } else if (row >= 5 && row <= 12) {
        a = xv_tex(row - 5, 0);
        b = xv_tex(row - 5, 1);
    }
    if (abc1 == 0) c = 1.0f;

    if (type == 0) {
        int m = xv_idx(1 + i) * 4;
        s = xf_row4(m, a, b, c, 1.0f);
        t = xf_row4(m + 4, a, b, c, 1.0f);
        if (stq != 0) q = xf_row4(m + 8, a, b, c, 1.0f);
        if (xf_bits(xf_reg(0x12), 0, 1) != 0) {
            int p = xf_reg(0x50 + i);
            if (xf_bits(p, 8, 1) != 0) {
                float len = XF_SQRT(s * s + t * t + q * q);
                if (len > 0.0f) {
                    s = s / len;
                    t = t / len;
                    q = q / len;
                }
            }
            int pm = 0x500 + xf_bits(p, 0, 63) * 4;
            float s2 = xf_row4_post(pm, s, t, q, 1.0f);
            float t2 = xf_row4_post(pm + 4, s, t, q, 1.0f);
            q = xf_row4_post(pm + 8, s, t, q, 1.0f);
            s = s2;
            t = t2;
        }
    } else if (type == 1) {
        int src = xf_bits(g, 12, 7);
        int lb = 0x600 + xf_bits(g, 15, 7) * 16;
        float lx = xf_memf(lb + 10) - xf_vx;
        float ly = xf_memf(lb + 11) - xf_vy;
        float lz = xf_memf(lb + 12) - xf_vz;
        float ld = XF_SQRT(lx * lx + ly * ly + lz * lz);
        if (ld > 0.0f) {
            lx = lx / ld;
            ly = ly / ld;
            lz = lz / ld;
        }
        s = xf_tex_out(src, 0) + lx * xf_tx + ly * xf_ty + lz * xf_tz;
        t = xf_tex_out(src, 1) + lx * xf_bx + ly * xf_by + lz * xf_bz;
        q = xf_tex_out(src, 2);
    } else if (type <= 3) {
        s = xf_color(type - 2, 0);
        t = xf_color(type - 2, 1);
    }
    xf_set_tex(i, s, t, q);
}

XF_FN void xf_run(void)
{
    int pm = xv_idx(0) * 4;
    float x = xv_pos(0);
    float y = xv_pos(1);
    float z = xv_pos(2);
    xf_vx = xf_row4(pm, x, y, z, 1.0f);
    xf_vy = xf_row4(pm + 4, x, y, z, 1.0f);
    xf_vz = xf_row4(pm + 8, x, y, z, 1.0f);

    int nm = 0x400 + (xv_idx(0) & 31) * 3;
    float nx = xv_nrm(0);
    float ny = xv_nrm(1);
    float nz = xv_nrm(2);
    xf_nx = xf_row3(nm, nx, ny, nz);
    xf_ny = xf_row3(nm + 3, nx, ny, nz);
    xf_nz = xf_row3(nm + 6, nx, ny, nz);
    float nlen = XF_SQRT(xf_nx * xf_nx + xf_ny * xf_ny + xf_nz * xf_nz);
    if (nlen > 0.0f) {
        xf_nx = xf_nx / nlen;
        xf_ny = xf_ny / nlen;
        xf_nz = xf_nz / nlen;
    }
    float bx = xv_bnm(0);
    float by = xv_bnm(1);
    float bz = xv_bnm(2);
    xf_bx = xf_row3(nm, bx, by, bz);
    xf_by = xf_row3(nm + 3, bx, by, bz);
    xf_bz = xf_row3(nm + 6, bx, by, bz);
    float blen = XF_SQRT(xf_bx * xf_bx + xf_by * xf_by + xf_bz * xf_bz);
    if (blen > 0.0f) {
        xf_bx = xf_bx / blen;
        xf_by = xf_by / blen;
        xf_bz = xf_bz / blen;
    }
    float tx = xv_tan(0);
    float ty = xv_tan(1);
    float tz = xv_tan(2);
    xf_tx = xf_row3(nm, tx, ty, tz);
    xf_ty = xf_row3(nm + 3, tx, ty, tz);
    xf_tz = xf_row3(nm + 6, tx, ty, tz);
    float tlen = XF_SQRT(xf_tx * xf_tx + xf_ty * xf_ty + xf_tz * xf_tz);
    if (tlen > 0.0f) {
        xf_tx = xf_tx / tlen;
        xf_ty = xf_ty / tlen;
        xf_tz = xf_tz / tlen;
    }

    float p0 = xf_regf(0x20);
    float p1 = xf_regf(0x21);
    float p2 = xf_regf(0x22);
    float p3 = xf_regf(0x23);
    float p4 = xf_regf(0x24);
    float p5 = xf_regf(0x25);
    if (xf_reg(0x26) == 0) {
        xo_px = p0 * xf_vx + p1 * xf_vz;
        xo_py = p2 * xf_vy + p3 * xf_vz;
        xo_pz = p4 * xf_vz + p5;
        xo_pw = -xf_vz;
    } else {
        xo_px = p0 * xf_vx + p1;
        xo_py = p2 * xf_vy + p3;
        xo_pz = p4 * xf_vz + p5;
        xo_pw = 1.0f;
    }

    xo_c0r = 0.0f;
    xo_c0g = 0.0f;
    xo_c0b = 0.0f;
    xo_c0a = 0.0f;
    xo_c1r = 0.0f;
    xo_c1g = 0.0f;
    xo_c1b = 0.0f;
    xo_c1a = 0.0f;
    int ncol = xf_bits(xf_reg(0x09), 0, 3);
    if (ncol > 2) ncol = 2;
    XF_RUN_CHANNELS(ncol);

    xf_set_tex(0, 0.0f, 0.0f, 1.0f);
    xf_set_tex(1, 0.0f, 0.0f, 1.0f);
    xf_set_tex(2, 0.0f, 0.0f, 1.0f);
    xf_set_tex(3, 0.0f, 0.0f, 1.0f);
    xf_set_tex(4, 0.0f, 0.0f, 1.0f);
    xf_set_tex(5, 0.0f, 0.0f, 1.0f);
    xf_set_tex(6, 0.0f, 0.0f, 1.0f);
    xf_set_tex(7, 0.0f, 0.0f, 1.0f);
    int ntex = xf_bits(xf_reg(0x3F), 0, 15);
    if (ntex > 8) ntex = 8;
    XF_RUN_TEXGENS(ntex);
}
