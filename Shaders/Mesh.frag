#version 450
#extension GL_GOOGLE_include_directive : require
#include "MeshCommon.glsl"

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec3 v_Normal;
layout(location = 2) in vec3 v_WorldPosition;
layout(location = 3) in vec2 v_UV;
layout(set = 0, binding = 1) uniform texture2D u_BaseColor;
layout(set = 0, binding = 2) uniform sampler u_Sampler;
layout(location = 0) out vec4 o_Color;

const float PI = 3.141592653589793;

vec3 toSRGB(vec3 value)
{
    value = max(value, vec3(0));
    return mix(12.92 * value, 1.055 * pow(value, vec3(1.0 / 2.4)) - 0.055, greaterThan(value, vec3(0.0031308)));
}

vec3 tonemap(vec3 color)
{
    return clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
}

void main()
{
    vec4 base = v_Color * texture(sampler2D(u_BaseColor, u_Sampler), v_UV);
    if (u_Draw.Extra.z > 0.5 && base.a < u_Draw.Extra.y)
        discard;
    base.a = 1.0; // Opaque and mask passes do not blend coverage alpha.
    if (u_Draw.Material.z > 0.5)
    {
        o_Color = vec4(toSRGB(base.rgb), base.a);
        return;
    }
    vec3 n = length(v_Normal) > 1e-6 ? normalize(v_Normal) : vec3(0, 1, 0);
    if (u_Draw.Extra.w > 0.5 && !gl_FrontFacing) n = -n;
    vec3 viewDelta = u_Frame.CameraPosition.xyz - v_WorldPosition;
    vec3 v = length(viewDelta) > 1e-6 ? normalize(viewDelta) : vec3(0, 0, 1);
    vec3 l = normalize(u_Frame.LightDirection.xyz);
    vec3 halfDelta = v + l;
    vec3 h = length(halfDelta) > 1e-6 ? normalize(halfDelta) : n;
    float metallic = clamp(u_Draw.Material.x, 0.0, 1.0);
    float roughness = clamp(u_Draw.Material.y, 0.04, 1.0);
    float nv = max(dot(n, v), 0.0001), nl = max(dot(n, l), 0.0);
    float nh = max(dot(n, h), 0.0), vh = max(dot(v, h), 0.0);
    float a = roughness * roughness, a2 = a * a;
    float denominator = nh * nh * (a2 - 1.0) + 1.0;
    float distribution = a2 / max(PI * denominator * denominator, 1e-6);
    float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    float geometry = (nv / (nv * (1.0 - k) + k)) * (nl / max(nl * (1.0 - k) + k, 1e-6));
    vec3 f0 = mix(vec3(0.04), base.rgb, metallic);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
    vec3 specular = distribution * geometry * fresnel / max(4.0 * nv * nl, 1e-6);
    vec3 diffuse = (1.0 - fresnel) * (1.0 - metallic) * base.rgb / PI;
    vec3 radiance = (diffuse + specular) * u_Frame.LightColor.rgb * nl + 0.03 * base.rgb * (1.0 - metallic);
    o_Color = vec4(toSRGB(tonemap(radiance)), base.a);
}
