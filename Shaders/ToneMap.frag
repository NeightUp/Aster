#version 450
layout(location = 0) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;
layout(set = 0, binding = 0) uniform texture2D u_HDR;
layout(set = 0, binding = 1) uniform sampler u_Sampler;
layout(push_constant) uniform DisplayConstants { vec4 Parameters; } u_Display;
void main()
{
    vec3 color = clamp(texture(sampler2D(u_HDR, u_Sampler), v_UV).rgb * u_Display.Parameters.x, vec3(0), vec3(16));
    color = clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
    color = mix(12.92 * color, 1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, greaterThan(color, vec3(0.0031308)));
    o_Color = vec4(color, 1);
}
