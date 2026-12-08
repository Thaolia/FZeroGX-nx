
// XF vertex ubershader, last part: hooks and entry point.

// Components picked explicitly, never v[i] (see xf_word in xf_pre.glsl).
float pick4(vec4 v, int i)
{
    return i == 0 ? v.x : (i == 1 ? v.y : (i == 2 ? v.z : v.w));
}

float xv_pos(int i)
{
    return pick4(vec4(a_pos, 0.0), i);
}

float xv_nrm(int i)
{
    return pick4(vec4(a_nrm, 0.0), i);
}

float xv_bnm(int i)
{
    return pick4(vec4(a_bnm, 0.0), i);
}

float xv_tan(int i)
{
    return pick4(vec4(a_tan, 0.0), i);
}

float xv_clr(int c, int i)
{
    return pick4(c == 0 ? a_clr0 : a_clr1, i);
}

float xv_tex(int t, int i)
{
    vec2 v = a_tex7;
    if (t == 0) v = a_tex0;
    else if (t == 1) v = a_tex1;
    else if (t == 2) v = a_tex2;
    else if (t == 3) v = a_tex3;
    else if (t == 4) v = a_tex4;
    else if (t == 5) v = a_tex5;
    else if (t == 6) v = a_tex6;
    return i == 0 ? v.x : v.y;
}

// 0: position/normal matrix row; 1-8: texgen 0-7 matrix row (fzgx_xf_vertex.idx).
int xv_idx(int n)
{
    uint w = n < 4 ? a_idx.x : (n < 8 ? a_idx.y : a_idx.z);
    return int((w >> uint(8 * (n & 3))) & 255u);
}

// GX clip space to deko3d's (device defaults: depth 0..1, origin upper left): GX's NDC depth runs
// -1..0, so z + w maps it to 0..1 (the viewport's near/far then give GX's z range, see
// fzgx_fr_raster_from). Y stays: NDC +1 is the top row with deko3d as with GX (measured on
// Ryujinx with the GX self-test). For 16:9 the renderer stretches the EFB to the whole screen
// and narrows perspective projections by word 826 (0.75): the 3D scene keeps its proportions
// and shows more on the sides, while orthographic drawing (HUD, menus, full-screen effects) is
// stretched, as with Dolphin's widescreen hack.
void main()
{
    xf_run();
    float hscale = xf_reg(0x26) == 0 ? XF_F(826) : 1.0;
    // An orthographic draw is never clipped by depth: the GameCube clamps it into the viewport's range, and a 2D quad just
    // in front of the near plane (the story movie's, z -0.0001 of a range of hundreds) is drawn there. deko3d clips it away
    // whole, so the depth is clamped here; w is 1 for such a projection, and a perspective draw keeps its clipping (a vertex
    // behind the eye has no meaning clamped).
    float zc = xo_pz + xo_pw;
    if (xf_reg(0x26) != 0) zc = clamp(zc, 0.0, xo_pw);
    gl_Position = vec4(xo_px * hscale, xo_py, zc, xo_pw);
    gl_PointSize = XF_F(827); // dkCmdBufSetPointSize alone drew 1-pixel points on Ryujinx
    v_color0 = vec4(xo_c0r, xo_c0g, xo_c0b, xo_c0a);
    v_color1 = vec4(xo_c1r, xo_c1g, xo_c1b, xo_c1a);
    v_tex[0] = vec3(xo_s0, xo_t0, xo_q0);
    v_tex[1] = vec3(xo_s1, xo_t1, xo_q1);
    v_tex[2] = vec3(xo_s2, xo_t2, xo_q2);
    v_tex[3] = vec3(xo_s3, xo_t3, xo_q3);
    v_tex[4] = vec3(xo_s4, xo_t4, xo_q4);
    v_tex[5] = vec3(xo_s5, xo_t5, xo_q5);
    v_tex[6] = vec3(xo_s6, xo_t6, xo_q6);
    v_tex[7] = vec3(xo_s7, xo_t7, xo_q7);
}
