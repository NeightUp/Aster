#version 450
layout(location = 0) in vec2 v_NDC;
layout(location = 0) out vec4 o_Color;
layout(set = 0, binding = 0) uniform texture2D u_Radiance;
layout(set = 0, binding = 1) uniform sampler u_Sampler;
layout(push_constant) uniform SkyConstants
{
    mat4 InverseViewProjection;
    vec4 Eye;
    vec4 Environment; // intensity, sin(rotation), cos(rotation)
} u_Sky;
void main()
{
    // Public projection flips Y; NVRHI's fullscreen viewport has negative height.
    vec4 farPoint = u_Sky.InverseViewProjection * vec4(v_NDC.x, -v_NDC.y, 1, 1);
    vec3 ray = farPoint.xyz - u_Sky.Eye.xyz * farPoint.w;
    ray = length(ray) > 1e-8 ? normalize(ray) : vec3(0,0,-1);
    float s = u_Sky.Environment.y, c = u_Sky.Environment.z;
    vec3 direction = vec3(c * ray.x - s * ray.z, ray.y, s * ray.x + c * ray.z);
    vec2 uv = vec2(0.5 + atan(direction.z, direction.x) / 6.28318530718,
        acos(clamp(direction.y, -1.0, 1.0)) / 3.14159265359);
    vec3 color = texture(sampler2D(u_Radiance, u_Sampler), uv).rgb * u_Sky.Environment.x;
    o_Color = vec4(clamp(color, vec3(0), vec3(65504)), 1);
}
