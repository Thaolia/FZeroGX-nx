
// TEV ubershader, last part: hooks and entry point.

// Texture map and coordinate are picked with constant indices: a run-time index into the sampler
// array or the input array gave a white texture on Ryujinx 1.1.1375 (GX self-test, where the
// same texture sampled with constant indices was right), as for vector components.
vec3 tev_coord(int coord)
{
    if (coord == 0) return v_tex[0];
    if (coord == 1) return v_tex[1];
    if (coord == 2) return v_tex[2];
    if (coord == 3) return v_tex[3];
    if (coord == 4) return v_tex[4];
    if (coord == 5) return v_tex[5];
    if (coord == 6) return v_tex[6];
    return v_tex[7];
}

vec4 tev_sample(int map, vec2 st)
{
    if (map == 0) return texture(u_tex[0], st);
    if (map == 1) return texture(u_tex[1], st);
    if (map == 2) return texture(u_tex[2], st);
    if (map == 3) return texture(u_tex[3], st);
    if (map == 4) return texture(u_tex[4], st);
    if (map == 5) return texture(u_tex[5], st);
    if (map == 6) return texture(u_tex[6], st);
    return texture(u_tex[7], st);
}

void tev_fetch_tex(int map, int coord)
{
    vec3 stq = tev_coord(coord);
    vec2 st = stq.xy / (stq.z != 0.0 ? stq.z : 1.0);
    ivec4 t = ivec4(round(clamp(tev_sample(map, st), 0.0, 1.0) * 255.0));
    tev_t0 = t.r;
    tev_t1 = t.g;
    tev_t2 = t.b;
    tev_t3 = t.a;
}

// The pixel's depth in 24 bits: the viewport's depth range is GX's z range over 2^24 - 1.
int tev_depth()
{
    return int(gl_FragCoord.z * 16777215.0 + 0.5);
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
        ivec4 r = u_tev.reg[i];
        ivec4 k = u_tev.konst[i] & 255;
        tev_set_reg(i, 0, r.x);
        tev_set_reg(i, 1, r.y);
        tev_set_reg(i, 2, r.z);
        tev_set_reg(i, 3, r.w);
        tev_set_konst(i, 0, k.x);
        tev_set_konst(i, 1, k.y);
        tev_set_konst(i, 2, k.z);
        tev_set_konst(i, 3, k.w);
    }
    if (tev_run() == 0) discard;
    o_color = vec4(tev_o0, tev_o1, tev_o2, tev_o3) / 255.0;
}
