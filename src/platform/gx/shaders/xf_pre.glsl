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

layout(location = 0) out vec4 v_color0;
layout(location = 1) out vec4 v_color1;
layout(location = 2) out vec3 v_tex[8];

#define XF_GLOBAL
#define XF_FN
#define XF_W(i) int(u_xf.w[(i) >> 2][(i) & 3])
#define XF_F(i) uintBitsToFloat(u_xf.w[(i) >> 2][(i) & 3])
#define XF_SQRT(x) sqrt(x)
#define XF_TOF(i) float(i)

float xv_pos(int i);
float xv_nrm(int i);
float xv_clr(int c, int i);
float xv_tex(int t, int i);
int xv_idx(int n);

