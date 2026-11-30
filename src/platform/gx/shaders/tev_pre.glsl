#version 460
// TEV ubershader, first part: interface and hook prototypes. The build appends
// ../gx_tev_core.inc and tev_main.glsl to make tev.frag.

layout(std140, binding = 0) uniform TevUniforms {
    uvec4 cfg[14];
    ivec4 reg[4];
    ivec4 konst[4];
} u_tev;

layout(binding = 0) uniform sampler2D u_tex[8];

layout(location = 0) in vec4 v_color0;
layout(location = 1) in vec4 v_color1;
layout(location = 2) in vec3 v_tex[8]; // S, T, Q from the XF vertex ubershader

layout(location = 0) out vec4 o_color;

#define TEV_GLOBAL
#define TEV_FN
#define TEV_CFG(i) int(u_tev.cfg[(i) >> 2][(i) & 3])

void tev_fetch_tex(int map, int coord);
void tev_fetch_ras(int chan);

