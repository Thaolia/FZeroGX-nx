#version 460
// Diagnostic fragment shader: texture map 0 at texture coordinate 0, constant indices, no TEV.
layout(binding = 0) uniform sampler2D u_tex[8];

layout(location = 2) in vec3 v_tex[8];

layout(location = 0) out vec4 o_color;

void main()
{
    vec3 stq = v_tex[0];
    o_color = vec4(texture(u_tex[0], stq.xy / stq.z).rgb, 1.0);
}
