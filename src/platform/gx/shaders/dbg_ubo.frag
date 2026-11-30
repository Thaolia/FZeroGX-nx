#version 460
// Diagnostic fragment shader: writes the TEV and XF uniform blocks as the GPU reads them, 16 bits
// per 8x8 cell of the EFB render target (red = low byte, green = high byte, blue = 0x5A marker),
// cells in rows of 160: words 0-55 the TEV block (cfg), then the 828 words of the XF block.
// The word is read as the ubershaders read it (tev_word/xf_word in tev_pre.glsl/xf_pre.glsl).
layout(std140, binding = 0) uniform TevUniforms {
    uvec4 cfg[14];
    ivec4 reg[4];
    ivec4 konst[4];
} u_tev;

layout(std140, binding = 1) uniform XfUniforms {
    uvec4 w[207];
} u_xf;

layout(location = 0) out vec4 o_color;

uint pick(uvec4 v, int c)
{
    return c == 0 ? v.x : (c == 1 ? v.y : (c == 2 ? v.z : v.w));
}

void main()
{
    int cell = (int(gl_FragCoord.y) / 8) * 160 + int(gl_FragCoord.x) / 8;
    int i = cell >> 1;
    uint w = 0u;
    if (i < 56) {
        w = pick(u_tev.cfg[i >> 2], i & 3);
    } else if (i < 56 + 828) {
        int j = i - 56;
        w = pick(u_xf.w[j >> 2], j & 3);
    }
    uint h = (cell & 1) != 0 ? (w >> 16) : (w & 0xFFFFu);
    o_color = vec4(float(h & 255u) / 255.0, float(h >> 8) / 255.0, float(0x5A) / 255.0, 1.0);
}
