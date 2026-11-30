#version 460
// EFB-to-texture copy pass, first part: interface. The build appends ../gx_copy_core.inc and
// copy_main.glsl to make copy.frag.

// a: source x and y in the EFB render target (its scale), the copy control (BP 0x52), the PE
// pixel format
layout(std140, binding = 0) uniform CopyUniforms {
    ivec4 a;
} u_copy;

layout(binding = 0) uniform sampler2D u_efb;
layout(binding = 1) uniform sampler2D u_depth; // the EFB's Z24S8 depth, read as 0-1 in red

layout(location = 0) out vec4 o_color;

#define CP_GLOBAL
#define CP_FN
