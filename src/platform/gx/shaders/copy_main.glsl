
// EFB-to-texture copy pass, last part: one target pixel from its EFB pixel, or the average of its
// 2x2 EFB pixels when the copy halves (control bit 9), converted to what the copy's format reads
// back as.
void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    ivec2 src = u_copy.a.xy;
    int control = u_copy.a.z;
    vec4 c;
    if (((control >> 9) & 1) != 0) {
        ivec2 q = src + p * 2;
        c = (texelFetch(u_efb, q, 0) + texelFetch(u_efb, q + ivec2(1, 0), 0) + texelFetch(u_efb, q + ivec2(0, 1), 0) +
             texelFetch(u_efb, q + ivec2(1, 1), 0)) * 0.25;
    } else {
        c = texelFetch(u_efb, src + p, 0);
    }
    ivec4 v = ivec4(round(clamp(c, 0.0, 1.0) * 255.0));
    cp_convert(control, u_copy.a.w, v.r, v.g, v.b, v.a);
    o_color = vec4(cp_r, cp_g, cp_b, cp_a) / 255.0;
}
