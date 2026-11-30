/*
 * TEV (texture environment) evaluation for one pixel, written in the subset common to C99 and
 * GLSL 4.60: ints and functions, no pointers, no int-as-bool. gx_tev.c includes it
 * as the reference model the tests check; the build appends it to shaders/tev_pre.glsl to make the
 * fragment ubershader. Both therefore compute the same thing by construction.
 *
 * The includer defines TEV_GLOBAL and TEV_FN (storage qualifiers), TEV_CFG(i) (word i of the
 * packed BP state, see fzgx_tev_uniforms), TEV_CFGF(i) (the same word as float bits), TEV_DEPTH
 * (the pixel's 24-bit depth), TEV_TOF(i) (int to float), TEV_EXP2(x), and the hooks tev_fetch_tex(map, coord) and
 * tev_fetch_ras(chan), which fill tev_t0-3 and tev_c0-3 with 8-bit RGBA. It sets the registers
 * (tev_set_reg, tev_set_konst) before calling tev_run.
 *
 * Arithmetic model: a, b and c inputs are 8 bits (the low bits of a register), d is a signed
 * 11-bit value; out = (d +/- lerp(a, b, c) + bias) * scale, rounded, then clamped to 0-255 or to
 * the signed 11-bit range. c is widened to 0-256 so that c = 255 passes b through exactly. The
 * rounding of intermediate fractions is a model still to be checked against console captures.
 *
 * No array is indexed with a run-time value: on the GPU that puts the array in per-warp scratch
 * memory (18 KiB a warp in a first version), which deko3d never checks for a graphics shader.
 * Registers are scalars reached through if-chains instead, which compile to selects.
 */

/* Colour registers PREV, REG0, REG1, REG2 (RGBA each, signed 11 bits), then KCOLOR0-3 (8 bits). */
TEV_GLOBAL int tev_r0, tev_r1, tev_r2, tev_r3, tev_r4, tev_r5, tev_r6, tev_r7;
TEV_GLOBAL int tev_r8, tev_r9, tev_r10, tev_r11, tev_r12, tev_r13, tev_r14, tev_r15;
TEV_GLOBAL int tev_k0, tev_k1, tev_k2, tev_k3, tev_k4, tev_k5, tev_k6, tev_k7;
TEV_GLOBAL int tev_k8, tev_k9, tev_k10, tev_k11, tev_k12, tev_k13, tev_k14, tev_k15;
TEV_GLOBAL int tev_t0, tev_t1, tev_t2, tev_t3;  /* texture colour, RGBA */
TEV_GLOBAL int tev_c0, tev_c1, tev_c2, tev_c3;  /* rasterised colour, RGBA */
TEV_GLOBAL int tev_o0, tev_o1, tev_o2, tev_o3;  /* output */

TEV_FN int tev_bits(int w, int shift, int mask)
{
    return (w >> shift) & mask;
}

TEV_FN int tev_pick4(int i, int x0, int x1, int x2, int x3)
{
    return i == 0 ? x0 : (i == 1 ? x1 : (i == 2 ? x2 : x3));
}

/* Register n * 4 + component: n 0 PREV, 1-3 REG0-2. */
TEV_FN int tev_reg(int n, int comp)
{
    if (n == 0) return tev_pick4(comp, tev_r0, tev_r1, tev_r2, tev_r3);
    if (n == 1) return tev_pick4(comp, tev_r4, tev_r5, tev_r6, tev_r7);
    if (n == 2) return tev_pick4(comp, tev_r8, tev_r9, tev_r10, tev_r11);
    return tev_pick4(comp, tev_r12, tev_r13, tev_r14, tev_r15);
}

TEV_FN void tev_set_reg(int n, int comp, int v)
{
    int i = n * 4 + comp;
    if (i == 0) tev_r0 = v;
    else if (i == 1) tev_r1 = v;
    else if (i == 2) tev_r2 = v;
    else if (i == 3) tev_r3 = v;
    else if (i == 4) tev_r4 = v;
    else if (i == 5) tev_r5 = v;
    else if (i == 6) tev_r6 = v;
    else if (i == 7) tev_r7 = v;
    else if (i == 8) tev_r8 = v;
    else if (i == 9) tev_r9 = v;
    else if (i == 10) tev_r10 = v;
    else if (i == 11) tev_r11 = v;
    else if (i == 12) tev_r12 = v;
    else if (i == 13) tev_r13 = v;
    else if (i == 14) tev_r14 = v;
    else tev_r15 = v;
}

TEV_FN int tev_kreg(int n, int comp)
{
    if (n == 0) return tev_pick4(comp, tev_k0, tev_k1, tev_k2, tev_k3);
    if (n == 1) return tev_pick4(comp, tev_k4, tev_k5, tev_k6, tev_k7);
    if (n == 2) return tev_pick4(comp, tev_k8, tev_k9, tev_k10, tev_k11);
    return tev_pick4(comp, tev_k12, tev_k13, tev_k14, tev_k15);
}

TEV_FN void tev_set_konst(int n, int comp, int v)
{
    int i = n * 4 + comp;
    if (i == 0) tev_k0 = v;
    else if (i == 1) tev_k1 = v;
    else if (i == 2) tev_k2 = v;
    else if (i == 3) tev_k3 = v;
    else if (i == 4) tev_k4 = v;
    else if (i == 5) tev_k5 = v;
    else if (i == 6) tev_k6 = v;
    else if (i == 7) tev_k7 = v;
    else if (i == 8) tev_k8 = v;
    else if (i == 9) tev_k9 = v;
    else if (i == 10) tev_k10 = v;
    else if (i == 11) tev_k11 = v;
    else if (i == 12) tev_k12 = v;
    else if (i == 13) tev_k13 = v;
    else if (i == 14) tev_k14 = v;
    else tev_k15 = v;
}

TEV_FN int tev_tex(int comp)
{
    return tev_pick4(comp, tev_t0, tev_t1, tev_t2, tev_t3);
}

TEV_FN int tev_ras(int comp)
{
    return tev_pick4(comp, tev_c0, tev_c1, tev_c2, tev_c3);
}

/* Konstant selection: 0-7 are the fractions 1, 7/8 ... 1/8; 12-15 a KCOLOR's RGB (or A for the
 * alpha combiner); 16-31 one component of a KCOLOR broadcast (16 + 4 * component + index). */
TEV_FN int tev_konst(int sel, int comp)
{
    if (sel < 4) return sel == 0 ? 255 : 255 - 32 * sel;
    if (sel < 8) return (8 - sel) * 32;
    if (sel < 12) return 0;
    if (sel < 16) return tev_kreg(sel - 12, comp);
    return tev_kreg(sel & 3, (sel - 16) >> 2);
}

TEV_FN int tev_color_in(int sel, int comp, int ksel)
{
    if (sel < 8) return tev_reg(sel >> 1, (sel & 1) != 0 ? 3 : comp);
    if (sel == 8) return tev_tex(comp);
    if (sel == 9) return tev_t3;
    if (sel == 10) return tev_ras(comp);
    if (sel == 11) return tev_c3;
    if (sel == 12) return 255;
    if (sel == 13) return 128;
    if (sel == 14) return tev_konst(ksel, comp);
    return 0;
}

TEV_FN int tev_alpha_in(int sel, int ksel)
{
    if (sel < 4) return tev_reg(sel, 3);
    if (sel == 4) return tev_t3;
    if (sel == 5) return tev_c3;
    if (sel == 6) return tev_konst(ksel, 3);
    return 0;
}

TEV_FN int tev_clamp(int v, int clamp)
{
    if (clamp != 0) return v < 0 ? 0 : (v > 255 ? 255 : v);
    return v < -1024 ? -1024 : (v > 1023 ? 1023 : v);
}

TEV_FN int tev_combine(int a, int b, int c, int d, int bias, int sub, int scale, int clamp)
{
    c = c + (c >> 7);
    int lerp = a * (256 - c) + b * c;
    int v = d * 256 + (sub != 0 ? -lerp : lerp);
    if (bias == 1) v += 128 * 256;
    else if (bias == 2) v -= 128 * 256;
    if (scale == 1) v *= 2;
    else if (scale == 2) v *= 4;
    else if (scale == 3) v >>= 1;
    v = (v + (sub != 0 ? 127 : 128)) >> 8;
    return tev_clamp(v, clamp);
}

TEV_FN int tev_cmp(int gt, int x, int y)
{
    if (gt != 0) return x > y ? 1 : 0;
    return x == y ? 1 : 0;
}

/* Compare mode (bias 3): op = scale * 2 + sub. Kinds 0-2 compare R, GR or BGR of the colour
 * inputs a and b as one number (for the alpha combiner too); kind 3 compares component x of a
 * with component y of b. */
TEV_FN int tev_compare(int op, int ar, int ag, int ab, int br, int bg, int bb, int x, int y)
{
    int gt = (op & 1) == 0 ? 1 : 0;
    int kind = op >> 1;
    if (kind == 0) return tev_cmp(gt, ar, br);
    if (kind == 1) return tev_cmp(gt, ag * 256 + ar, bg * 256 + br);
    if (kind == 2) return tev_cmp(gt, ab * 65536 + ag * 256 + ar, bb * 65536 + bg * 256 + br);
    return tev_cmp(gt, x, y);
}

/* Swap table t: KSEL[2t] bits 0-1 and 2-3 pick the sources of R and G, KSEL[2t+1] those of B and
 * A. */
TEV_FN int tev_swap_sel(int table, int comp)
{
    return tev_bits(TEV_CFG(41 + table * 2 + (comp >> 1)), (comp & 1) * 2, 3);
}

TEV_FN int tev_result(int e, int a, int b, int c, int d, int cmp)
{
    int bias = tev_bits(e, 16, 3);
    int clamp = tev_bits(e, 19, 1);
    if (bias == 3) return tev_clamp(d + (cmp != 0 ? c : 0), clamp);
    return tev_combine(a, b, c, d, bias, tev_bits(e, 18, 1), tev_bits(e, 20, 3), clamp);
}

TEV_FN void tev_stage(int s)
{
    int ce = TEV_CFG(1 + s);
    int ae = TEV_CFG(17 + s);
    int tref = tev_bits(TEV_CFG(33 + (s >> 1)), (s & 1) * 12, 4095);
    int ksel = tev_bits(TEV_CFG(41 + (s >> 1)), 4 + (s & 1) * 10, 1023);
    int kc = ksel & 31;
    int ka = ksel >> 5;

    if (tev_bits(tref, 6, 1) != 0) {
        tev_fetch_tex(tref & 7, tev_bits(tref, 3, 7));
    } else {
        tev_t0 = 0;
        tev_t1 = 0;
        tev_t2 = 0;
        tev_t3 = 0;
    }
    tev_fetch_ras(tev_bits(tref, 7, 7));
    int ts = tev_bits(ae, 2, 3);
    int rs = tev_bits(ae, 0, 3);
    int x0 = tev_tex(tev_swap_sel(ts, 0));
    int x1 = tev_tex(tev_swap_sel(ts, 1));
    int x2 = tev_tex(tev_swap_sel(ts, 2));
    int x3 = tev_tex(tev_swap_sel(ts, 3));
    tev_t0 = x0;
    tev_t1 = x1;
    tev_t2 = x2;
    tev_t3 = x3;
    x0 = tev_ras(tev_swap_sel(rs, 0));
    x1 = tev_ras(tev_swap_sel(rs, 1));
    x2 = tev_ras(tev_swap_sel(rs, 2));
    x3 = tev_ras(tev_swap_sel(rs, 3));
    tev_c0 = x0;
    tev_c1 = x1;
    tev_c2 = x2;
    tev_c3 = x3;

    int sa = tev_bits(ce, 12, 15);
    int sb = tev_bits(ce, 8, 15);
    int sc = tev_bits(ce, 4, 15);
    int sd = tev_bits(ce, 0, 15);
    int ar = tev_color_in(sa, 0, kc) & 255;
    int ag = tev_color_in(sa, 1, kc) & 255;
    int ab = tev_color_in(sa, 2, kc) & 255;
    int br = tev_color_in(sb, 0, kc) & 255;
    int bg = tev_color_in(sb, 1, kc) & 255;
    int bb = tev_color_in(sb, 2, kc) & 255;
    int cr = tev_color_in(sc, 0, kc) & 255;
    int cg = tev_color_in(sc, 1, kc) & 255;
    int cb = tev_color_in(sc, 2, kc) & 255;
    int aa = tev_alpha_in(tev_bits(ae, 13, 7), ka) & 255;
    int ba = tev_alpha_in(tev_bits(ae, 10, 7), ka) & 255;
    int ca = tev_alpha_in(tev_bits(ae, 7, 7), ka) & 255;
    int da = tev_alpha_in(tev_bits(ae, 4, 7), ka);

    int cop = tev_bits(ce, 20, 3) * 2 + tev_bits(ce, 18, 1);
    int aop = tev_bits(ae, 20, 3) * 2 + tev_bits(ae, 18, 1);
    int qr = tev_compare(cop, ar, ag, ab, br, bg, bb, ar, br);
    int qg = tev_compare(cop, ar, ag, ab, br, bg, bb, ag, bg);
    int qb = tev_compare(cop, ar, ag, ab, br, bg, bb, ab, bb);
    int qa = tev_compare(aop, ar, ag, ab, br, bg, bb, aa, ba);
    tev_o0 = tev_result(ce, ar, br, cr, tev_color_in(sd, 0, kc), qr);
    tev_o1 = tev_result(ce, ag, bg, cg, tev_color_in(sd, 1, kc), qg);
    tev_o2 = tev_result(ce, ab, bb, cb, tev_color_in(sd, 2, kc), qb);
    tev_o3 = tev_result(ae, aa, ba, ca, da, qa);

    int cd = tev_bits(ce, 22, 3);
    tev_set_reg(cd, 0, tev_o0);
    tev_set_reg(cd, 1, tev_o1);
    tev_set_reg(cd, 2, tev_o2);
    tev_set_reg(tev_bits(ae, 22, 3), 3, tev_o3);
}

TEV_FN int tev_alpha_func(int func, int alpha, int ref)
{
    if (func == 0) return 0;
    if (func == 1) return alpha < ref ? 1 : 0;
    if (func == 2) return alpha == ref ? 1 : 0;
    if (func == 3) return alpha <= ref ? 1 : 0;
    if (func == 4) return alpha > ref ? 1 : 0;
    if (func == 5) return alpha != ref ? 1 : 0;
    if (func == 6) return alpha >= ref ? 1 : 0;
    return 1;
}

/* Fog after the TEV (colour only). Words 50-55: a (float), the B mantissa and shift, c (float),
 * projection | function << 1, colour. Derived from the SDK's GXSetFog encoding: in perspective
 * the eye depth fraction is a * 2^24 / (b_m - (z >> b_s)) - c, which is (d - start) / (end -
 * start); in orthographic a * z / 2^24 - c. Functions: 2 linear, 4 exp, 5 exp2, 6 backexp,
 * 7 backexp2 (base 2, factor 8: a model still to be checked against console captures); others
 * are off. The colour moves towards the fog colour by round(fog * 256) / 256. */
TEV_FN void tev_fog(void)
{
    int mode = TEV_CFG(54);
    int fsel = tev_bits(mode, 1, 7);
    if (fsel != 2 && fsel < 4) return;
    float a = TEV_CFGF(50);
    float c = TEV_CFGF(53);
    int z = TEV_DEPTH;
    float ze = 0.0f;
    if (tev_bits(mode, 0, 1) == 0) {
        int den = TEV_CFG(51) - (z >> tev_bits(TEV_CFG(52), 0, 31));
        ze = den > 0 ? a * 16777216.0f / TEV_TOF(den) : 1.0e30f;
    } else {
        ze = a * TEV_TOF(z) / 16777216.0f;
    }
    ze = ze - c;
    float fog = ze;
    if (fsel == 4) fog = 1.0f - TEV_EXP2(-8.0f * ze);
    else if (fsel == 5) fog = 1.0f - TEV_EXP2(-8.0f * ze * ze);
    else if (fsel == 6) fog = TEV_EXP2(-8.0f * (1.0f - ze));
    else if (fsel == 7) fog = TEV_EXP2(-8.0f * (1.0f - ze) * (1.0f - ze));
    fog = fog < 0.0f ? 0.0f : (fog > 1.0f ? 1.0f : fog);
    int f = TEV_TOI(fog * 256.0f + 0.5f);
    int col = TEV_CFG(55);
    tev_o0 = (tev_o0 * (256 - f) + tev_bits(col, 16, 255) * f) >> 8;
    tev_o1 = (tev_o1 * (256 - f) + tev_bits(col, 8, 255) * f) >> 8;
    tev_o2 = (tev_o2 * (256 - f) + tev_bits(col, 0, 255) * f) >> 8;
}

/* Runs the active stages; tev_o0-3 get the last stage's result, whatever register it was written
 * to, reduced to its low 8 bits, then fogged. Returns 1 when the pixel passes the alpha test. */
TEV_FN int tev_run(void)
{
    int n = tev_bits(TEV_CFG(0), 10, 15) + 1;
    for (int s = 0; s < n; s++) tev_stage(s);
    tev_o0 = tev_o0 & 255;
    tev_o1 = tev_o1 & 255;
    tev_o2 = tev_o2 & 255;
    tev_o3 = tev_o3 & 255;

    int ac = TEV_CFG(49);
    int p0 = tev_alpha_func(tev_bits(ac, 16, 7), tev_o3, tev_bits(ac, 0, 255));
    int p1 = tev_alpha_func(tev_bits(ac, 19, 7), tev_o3, tev_bits(ac, 8, 255));
    int logic = tev_bits(ac, 22, 3);
    int pass = 1 - (p0 ^ p1);
    if (logic == 0) pass = p0 & p1;
    else if (logic == 1) pass = p0 | p1;
    else if (logic == 2) pass = p0 ^ p1;
    tev_fog();
    return pass;
}
