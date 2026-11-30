#version 460
// Diagnostic vertex shader: the XF ubershader's interface without its uniforms; position from
// the attribute for a 640x480 EFB (top-left origin), colour 0 passed through.
layout(location = 0) in vec3 a_pos;
layout(location = 2) in vec4 a_clr0;

layout(location = 0) out vec4 v_color0;
layout(location = 1) out vec4 v_color1;
layout(location = 2) out vec3 v_tex[8];

void main()
{
    gl_Position = vec4(a_pos.x / 320.0 - 1.0, 1.0 - a_pos.y / 240.0, 0.5, 1.0);
    v_color0 = a_clr0;
    v_color1 = vec4(0.0);
    for (int i = 0; i < 8; i++) v_tex[i] = vec3(0.0, 0.0, 1.0);
}
