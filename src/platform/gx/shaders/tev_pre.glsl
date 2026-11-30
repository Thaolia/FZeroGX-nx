#version 460
// TEV ubershader, first part: interface and hook prototypes. The build appends
// ../gx_tev_core.inc and tev_main.glsl to make tev.frag.

layout(std140, binding = 0) uniform TevUniforms {
    uvec4 cfg[23];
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
// A vector component picked with a run-time index (v[i & 3]) read component 0 for every i on
// Ryujinx 1.1.1375 (uniform dump of the GX self-test): components are selected explicitly.
uint tev_word(int i)
{
    uvec4 v = u_tev.cfg[i >> 2];
    int c = i & 3;
    return c == 0 ? v.x : (c == 1 ? v.y : (c == 2 ? v.z : v.w));
}
#define TEV_CFG(i) int(tev_word(i))
#define TEV_CFGF(i) uintBitsToFloat(tev_word(i))
#define TEV_DEPTH tev_depth()
#define TEV_TOF(i) float(i)
#define TEV_TOI(x) int(x)
#define TEV_FLOORI(x) int(floor(x))
#define TEV_EXP2(x) exp2(x)
int tev_depth();

float tev_coord_s(int coord);
float tev_coord_t(int coord);
void tev_fetch_tex(int map, float s, float t, float us, float ut, int lod_unmodified);
void tev_fetch_ras(int chan);

