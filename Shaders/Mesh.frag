#version 450
#extension GL_GOOGLE_include_directive : require
#include "MeshCommon.glsl"

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec3 v_Normal;
layout(location = 2) in vec3 v_WorldPosition;
layout(location = 3) in vec2 v_UV0;
layout(location = 4) in vec2 v_UV1;
layout(location = 5) in vec4 v_Tangent;
layout(set = 0, binding = 2) uniform texture2D u_BaseColor;
layout(set = 0, binding = 3) uniform texture2D u_MetallicRoughness;
layout(set = 0, binding = 4) uniform texture2D u_Normal;
layout(set = 0, binding = 5) uniform texture2D u_Occlusion;
layout(set = 0, binding = 6) uniform texture2D u_Emissive;
layout(set = 0, binding = 7) uniform textureCube u_Environment;
layout(set = 0, binding = 8) uniform texture2D u_BRDF;
layout(set = 0, binding = 9) uniform texture2DArray u_Shadows;
layout(set = 0, binding = 10) uniform texture2D u_Ambient;
layout(set = 0, binding = 11) uniform sampler u_BaseSampler;
layout(set = 0, binding = 12) uniform sampler u_MetallicSampler;
layout(set = 0, binding = 13) uniform sampler u_NormalSampler;
layout(set = 0, binding = 14) uniform sampler u_OcclusionSampler;
layout(set = 0, binding = 15) uniform sampler u_EmissiveSampler;
layout(set = 0, binding = 16) uniform sampler u_EnvironmentSampler;
layout(location = 0) out vec4 o_Color;

const float PI = 3.141592653589793;

vec2 materialUV(int index)
{
    vec4 transform = u_Material.UVTransform[index];
    vec4 extra = u_Material.UVExtra[index];
    vec2 uv = (extra.y < 0.5 ? v_UV0 : v_UV1) * transform.zw;
    float c = cos(extra.x), s = sin(extra.x);
    return mat2(c, s, -s, c) * uv + transform.xy;
}

vec3 environmentDirection(vec3 direction)
{
    float s = u_Frame.Environment.z, c = u_Frame.Environment.w;
    return vec3(c * direction.x - s * direction.z, direction.y, s * direction.x + c * direction.z);
}

vec3 diffuseEnvironment(vec3 normal)
{
    vec3 n = environmentDirection(normal);
    float basis[9] = float[9](0.2820947918, 0.4886025119*n.y, 0.4886025119*n.z, 0.4886025119*n.x,
        1.0925484306*n.x*n.y, 1.0925484306*n.y*n.z, 0.3153915653*(3.0*n.z*n.z-1.0),
        1.0925484306*n.x*n.z, 0.5462742153*(n.x*n.x-n.y*n.y));
    vec3 irradiance = vec3(0);
    for (int index = 0; index < 9; ++index) irradiance += u_Frame.Diffuse[index].rgb * basis[index];
    return max(irradiance, vec3(0)) * u_Frame.Environment.y;
}

float shadowVisibility(int index, float nl)
{
    if (index >= int(u_Frame.ShadowInfo.x)) return 1.0;
    vec4 projected = u_Frame.ShadowMatrices[index] * vec4(v_WorldPosition, 1.0);
    if (projected.w <= 0.0) return 1.0;
    vec3 ndc = projected.xyz / projected.w;
    vec2 uv = ndc.xy * 0.5 + 0.5;
    if (any(lessThan(uv, vec2(0))) || any(greaterThan(uv, vec2(1))) || ndc.z < 0.0 || ndc.z > 1.0)
        return 1.0;
    ivec2 size = textureSize(sampler2DArray(u_Shadows, u_EnvironmentSampler), 0).xy;
    vec2 pixel = uv * vec2(size) - 0.5;
    ivec2 origin = ivec2(floor(pixel));
    vec2 fraction = fract(pixel);
    float depth = ndc.z - (0.0003 + 0.001 * (1.0 - nl));
    float visibility = 0.0;
    // A 3x3 kernel of bilinear depth comparisons gives smooth sub-texel edges.
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            vec4 taps;
            for (int tap = 0; tap < 4; ++tap)
            {
                ivec2 p = origin + ivec2(x, y) + ivec2(tap & 1, tap >> 1);
                taps[tap] = any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size)) ? 1.0 :
                    (depth <= texelFetch(sampler2DArray(u_Shadows, u_EnvironmentSampler), ivec3(p, index), 0).r ? 1.0 : 0.0);
            }
            visibility += mix(mix(taps.x, taps.y, fraction.x), mix(taps.z, taps.w, fraction.x), fraction.y);
        }
    return visibility / 9.0;
}

void main()
{
    vec4 base = v_Color * texture(sampler2D(u_BaseColor, u_BaseSampler), materialUV(0));
    if (u_Material.AlphaOcclusion.y > 0.5 && u_Material.AlphaOcclusion.y < 1.5 && base.a < u_Material.AlphaOcclusion.x)
        discard;
    base.a = u_Material.AlphaOcclusion.y > 1.5 ? clamp(base.a, 0.0, 1.0) : 1.0;
    if (u_Material.Material.z > 0.5)
    {
        o_Color = vec4(clamp(base.rgb, vec3(0), vec3(65504)), base.a);
        return;
    }
    vec3 n = length(v_Normal) > 1e-6 ? normalize(v_Normal) : vec3(0, 1, 0);
    vec3 tangent = v_Tangent.xyz - n * dot(n, v_Tangent.xyz);
    if (length(tangent) < 1e-6) tangent = cross(n, abs(n.x) < 0.9 ? vec3(1,0,0) : vec3(0,1,0));
    tangent = normalize(tangent);
    vec3 bitangent = cross(n, tangent) * (v_Tangent.w < 0.0 ? -1.0 : 1.0);
    if (u_Material.AlphaOcclusion.z > 0.5 && !gl_FrontFacing)
    {
        n = -n;
        tangent = -tangent;
        bitangent = -bitangent;
    }
    if (u_Material.Material.w > 0.5)
    {
        vec3 mapped = texture(sampler2D(u_Normal, u_NormalSampler), materialUV(2)).xyz * 2.0 - 1.0;
        mapped.xy *= u_Material.EmissiveNormalScale.w;
        mapped /= max(max(abs(mapped.x), max(abs(mapped.y), abs(mapped.z))), 1e-20);
        vec3 worldNormal = mat3(tangent, bitangent, n) * mapped;
        if (length(worldNormal) > 1e-6) n = normalize(worldNormal);
    }
    vec3 viewDelta = u_Frame.CameraPosition.xyz - v_WorldPosition;
    vec3 v = length(viewDelta) > 1e-6 ? normalize(viewDelta) : vec3(0, 0, 1);
    vec4 mr = texture(sampler2D(u_MetallicRoughness, u_MetallicSampler), materialUV(1));
    float metallic = clamp(u_Material.Material.x * mr.b, 0.0, 1.0);
    float roughness = clamp(u_Material.Material.y * mr.g, 0.04, 1.0);
    float nv = clamp(dot(n, v), 0.0001, 1.0);
    vec3 f0 = mix(vec3(0.04), base.rgb, metallic);
    vec3 direct = vec3(0);
    for (int lightIndex = 0; lightIndex < int(u_Frame.LightCount.x); ++lightIndex)
    {
        vec3 l = normalize(u_Frame.LightDirections[lightIndex].xyz);
        vec3 halfDelta = v + l;
        vec3 h = length(halfDelta) > 1e-6 ? normalize(halfDelta) : n;
        float nl = clamp(dot(n, l), 0.0, 1.0);
        float nh = clamp(dot(n, h), 0.0, 1.0), vh = clamp(dot(v, h), 0.0, 1.0);
        float a = roughness * roughness, a2 = a * a;
        float denominator = nh * nh * (a2 - 1.0) + 1.0;
        float distribution = a2 / max(PI * denominator * denominator, 1e-6);
        float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
        float geometry = (nv / (nv * (1.0 - k) + k)) * (nl / max(nl * (1.0 - k) + k, 1e-6));
        vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
        vec3 specular = distribution * geometry * fresnel / max(4.0 * nv * nl, 1e-6);
        vec3 diffuse = (1.0 - fresnel) * (1.0 - metallic) * base.rgb / PI;
        direct += (diffuse + specular) * u_Frame.LightRadiance[lightIndex].rgb * nl * shadowVisibility(lightIndex, nl);
    }
    float occlusion = mix(1.0, texture(sampler2D(u_Occlusion, u_OcclusionSampler), materialUV(3)).r,
        clamp(u_Material.AlphaOcclusion.w, 0.0, 1.0));
    vec3 emission = texture(sampler2D(u_Emissive, u_EmissiveSampler), materialUV(4)).rgb * u_Material.EmissiveNormalScale.rgb;
    vec3 ambient = 0.03 * base.rgb * (1.0 - metallic);
    if (u_Frame.Environment.x > 0.5)
    {
        vec3 environmentFresnel = f0 + (1.0 - f0) * pow(1.0 - nv, 5.0);
        ambient = (1.0 - environmentFresnel) * base.rgb * (1.0 - metallic) * diffuseEnvironment(n);
        if (u_Frame.Specular.x > 0.5)
        {
            vec3 reflected = environmentDirection(reflect(-v, n));
            vec3 filtered = textureLod(samplerCube(u_Environment, u_EnvironmentSampler), reflected,
                roughness * u_Frame.Specular.y).rgb;
            vec2 integral = texture(sampler2D(u_BRDF, u_EnvironmentSampler), vec2(nv, roughness)).rg;
            ambient += filtered * (f0 * integral.x + integral.y) * u_Frame.Environment.y;
        }
    }
    float screenOcclusion = u_Frame.ShadowInfo.y > 0.5 ?
        textureLod(sampler2D(u_Ambient, u_EnvironmentSampler), gl_FragCoord.xy /
            vec2(textureSize(sampler2D(u_Ambient, u_EnvironmentSampler), 0)), 0).r : 1.0;
    vec3 radiance = direct + occlusion * screenOcclusion * ambient + emission;
    o_Color = vec4(clamp(radiance, vec3(0), vec3(65504)), base.a);
}
