
// TEV ubershader, last part: hooks and entry point.

void tev_fetch_tex(int map, int coord)
{
    vec3 stq = v_tex[coord];
    vec2 st = stq.xy / (stq.z != 0.0 ? stq.z : 1.0);
    ivec4 t = ivec4(round(clamp(texture(u_tex[map], st), 0.0, 1.0) * 255.0));
    tev_t0 = t.r;
    tev_t1 = t.g;
    tev_t2 = t.b;
    tev_t3 = t.a;
}

// Channel 0 is COLOR0A0, 1 COLOR1A1; 5 and 6 (bump alpha) and 7 give zero.
void tev_fetch_ras(int chan)
{
    vec4 c = chan == 0 ? v_color0 : (chan == 1 ? v_color1 : vec4(0.0));
    ivec4 q = ivec4(round(clamp(c, 0.0, 1.0) * 255.0));
    tev_c0 = q.r;
    tev_c1 = q.g;
    tev_c2 = q.b;
    tev_c3 = q.a;
}

void main()
{
    for (int i = 0; i < 4; i++) {
        for (int c = 0; c < 4; c++) {
            tev_set_reg(i, c, u_tev.reg[i][c]);
            tev_set_konst(i, c, u_tev.konst[i][c] & 255);
        }
    }
    if (tev_run() == 0) discard;
    o_color = vec4(tev_o0, tev_o1, tev_o2, tev_o3) / 255.0;
}
