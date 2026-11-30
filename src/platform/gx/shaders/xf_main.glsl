
// XF vertex ubershader, last part: hooks and entry point.

float xv_pos(int i)
{
    return a_pos[i];
}

float xv_nrm(int i)
{
    return a_nrm[i];
}

float xv_clr(int c, int i)
{
    return c == 0 ? a_clr0[i] : a_clr1[i];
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
    return v[i];
}

// 0: position/normal matrix row; 1-8: texgen 0-7 matrix row (fzgx_xf_vertex.idx).
int xv_idx(int n)
{
    uint w = n < 4 ? a_idx.x : (n < 8 ? a_idx.y : a_idx.z);
    return int((w >> uint(8 * (n & 3))) & 255u);
}

// GX clip space to deko3d's (device defaults: depth 0..1, origin upper left): GX's NDC depth runs
// -1..0, so z + w maps it to 0..1 (the viewport's near/far then give GX's z range, see
// fzgx_fr_raster_from), and Y is flipped because GX's viewport has a negative Y scale.
void main()
{
    xf_run();
    gl_Position = vec4(xo_px, -xo_py, xo_pz + xo_pw, xo_pw);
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
