
// EFB-to-texture copy pass, last part: one target pixel from its EFB pixel, or the average of its
// 2x2 EFB pixels when the copy halves (control bit 9), converted to what the copy's format reads
// back as. A depth copy (PE pixel format 3) reads the depth buffer instead, averaged the same way
// (a model to check against console captures).
void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    ivec2 src = u_copy.a.xy;
    int control = u_copy.a.z;
    int pe = u_copy.a.w;
    vec4 c = vec4(0.0);
    float d = 0.0;
    if (((control >> 9) & 1) != 0) {
        ivec2 q = src + p * 2;
        if (pe == 3) {
            d = (texelFetch(u_depth, q, 0).r + texelFetch(u_depth, q + ivec2(1, 0), 0).r +
                 texelFetch(u_depth, q + ivec2(0, 1), 0).r + texelFetch(u_depth, q + ivec2(1, 1), 0).r) * 0.25;
        } else {
            c = (texelFetch(u_efb, q, 0) + texelFetch(u_efb, q + ivec2(1, 0), 0) + texelFetch(u_efb, q + ivec2(0, 1), 0) +
                 texelFetch(u_efb, q + ivec2(1, 1), 0)) * 0.25;
        }
    } else if (pe == 3) {
        d = texelFetch(u_depth, src + p, 0).r;
    } else {
        c = texelFetch(u_efb, src + p, 0);
    }
    ivec4 v = ivec4(round(clamp(c, 0.0, 1.0) * 255.0));
    // min: at depth 1.0 the float sum 16777215.5 rounds to 2^24, whose high byte reads 0
    int z = min(int(clamp(d, 0.0, 1.0) * 16777215.0 + 0.5), 16777215);
    cp_convert(control, pe, v.r, v.g, v.b, v.a, z);
    o_color = vec4(cp_r, cp_g, cp_b, cp_a) / 255.0;
}
