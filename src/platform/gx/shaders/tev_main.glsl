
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

vec4 tev_sample(int map, vec2 st, vec2 dx, vec2 dy)
{
    if (map == 0) return textureGrad(u_tex[0], st, dx, dy);
    if (map == 1) return textureGrad(u_tex[1], st, dx, dy);
    if (map == 2) return textureGrad(u_tex[2], st, dx, dy);
    if (map == 3) return textureGrad(u_tex[3], st, dx, dy);
    if (map == 4) return textureGrad(u_tex[4], st, dx, dy);
    if (map == 5) return textureGrad(u_tex[5], st, dx, dy);
    if (map == 6) return textureGrad(u_tex[6], st, dx, dy);
    return textureGrad(u_tex[7], st, dx, dy);
}

// S and T over q. The vertex shader writes q = 1 for a 2x4 geometry texgen, and the divide is 12 instructions of every
// texture read: word 94 of the TEV configuration says (bit = the coordinate) which texgens can have another q, and it is part
// of the specialisation key, so a shader that reads only plain texgens has no divide at all.
vec2 tev_st(int coord)
{
    vec3 stq = tev_coord(coord);
    if (((uint(TEV_STRUCT(94)) >> uint(coord)) & 1u) == 0u) return stq.xy;
    return stq.xy / (stq.z != 0.0 ? stq.z : 1.0);
}

float tev_coord_s(int coord) { return tev_st(coord).x; }
float tev_coord_t(int coord) { return tev_st(coord).y; }

// Every read is in uniform control flow (the branches test uniform words), so the derivatives
// are defined. The level of detail comes from the coordinate read (or from the unmodified one
// when the indirect command asks for it), as with an implicit texture().
void tev_fetch_tex(int map, float s, float t, float us, float ut, int lod_unmodified)
{
    vec2 st = vec2(s, t);
    vec2 lod = lod_unmodified != 0 ? vec2(us, ut) : st;
    ivec4 c = ivec4(round(clamp(tev_sample(map, st, dFdx(lod), dFdy(lod)), 0.0, 1.0) * 255.0));
    tev_t0 = c.r;
    tev_t1 = c.g;
    tev_t2 = c.b;
    tev_t3 = c.a;
}

// The pixel's depth in 24 bits: the viewport's depth range is GX's z range over 2^24 - 1. min: at
// depth 1.0 the float sum 16777215.5 rounds to 2^24, which fog and z texturing would read as 0.
int tev_depth()
{
    return min(int(gl_FragCoord.z * 16777215.0 + 0.5), 16777215);
}

// Channel 0 is COLOR0A0, 1 COLOR1A1, others zero (the core handles bump alpha, 5 and 6).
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
#ifdef TEV_ZTEX
    // Only the tev_z_fsh variant writes the depth: a shader that writes it loses early depth tests.
    gl_FragDepth = float(tev_z) / 16777215.0;
#endif
}
