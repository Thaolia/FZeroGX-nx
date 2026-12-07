#version 460
// XF vertex ubershader, first part: interface and hook prototypes. The build appends
// ../gx_xf_core.inc and xf_main.glsl to make xf.vert.

layout(std140, binding = 0) uniform XfUniforms {
    uvec4 w[207];
} u_xf;

// fzgx_xf_vertex
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_nrm;
layout(location = 2) in vec4 a_clr0;
layout(location = 3) in vec4 a_clr1;
layout(location = 4) in vec2 a_tex0;
layout(location = 5) in vec2 a_tex1;
layout(location = 6) in vec2 a_tex2;
layout(location = 7) in vec2 a_tex3;
layout(location = 8) in vec2 a_tex4;
layout(location = 9) in vec2 a_tex5;
layout(location = 10) in vec2 a_tex6;
layout(location = 11) in vec2 a_tex7;
layout(location = 12) in uvec3 a_idx;
layout(location = 13) in vec3 a_bnm;
layout(location = 14) in vec3 a_tan;

layout(location = 0) out vec4 v_color0;
layout(location = 1) out vec4 v_color1;
layout(location = 2) out vec3 v_tex[8];

#define XF_GLOBAL
#define XF_FN
// A vector component picked with a run-time index (v[i & 3]) read component 0 for every i on
// Ryujinx 1.1.1375 (uniform dump of the GX self-test): components are selected explicitly.
uint xf_word(int i)
{
    uvec4 v = u_xf.w[i >> 2];
    int c = i & 3;
    return c == 0 ? v.x : (c == 1 ? v.y : (c == 2 ? v.z : v.w));
}
// Four consecutive words, one unit of the block: the unit index is the only run-time index (no
// component is picked with one).
float xf_rowdot(int row, float x, float y, float z, float w)
{
    vec4 r = uintBitsToFloat(u_xf.w[row]);
    return r.x * x + r.y * y + r.z * z + r.w * w;
}
#define XF_ROWDOT(row, x, y, z, w) xf_rowdot(row, x, y, z, w)
#define XF_W(i) int(xf_word(i))
#define XF_F(i) uintBitsToFloat(xf_word(i))
#define XF_SQRT(x) sqrt(x)
#define XF_TOF(i) float(i)

float xv_pos(int i);
float xv_nrm(int i);
float xv_bnm(int i);
float xv_tan(int i);
float xv_clr(int c, int i);
float xv_tex(int t, int i);
int xv_idx(int n);

