#version 450
#extension GL_GOOGLE_include_directive : require
#include "AmbientCommon.glsl"
layout(location = 0) in vec2 v_UV;
layout(location = 0) out float o_Occlusion;

void main()
{
    ivec2 size = textureSize(sampler2D(u_Depth, u_Point), 0);
    ivec2 pixel = ivec2(v_UV * vec2(size));
    float depth = depthAt(pixel);
    o_Occlusion = 1.0;
    if (depth >= 1.0 || u_Ambient.Parameters.z <= 0.0) return;
    vec3 p = positionAt(v_UV, depth);
    vec3 left = p - pointAt(pixel - ivec2(1, 0)), right = pointAt(pixel + ivec2(1, 0)) - p;
    vec3 top = p - pointAt(pixel - ivec2(0, 1)), bottom = pointAt(pixel + ivec2(0, 1)) - p;
    vec3 dx = dot(left, left) < dot(right, right) ? left : right;
    vec3 dy = dot(top, top) < dot(bottom, bottom) ? top : bottom;
    vec3 n = cross(dx, dy);
    vec3 eyeDelta = u_Ambient.Eye.xyz - p;
    vec3 fallback = length(eyeDelta) > 1e-12 ? normalize(eyeDelta) : vec3(0, 0, 1);
    n = length(n) > 1e-12 ? normalize(n) : fallback;
    if (dot(n, u_Ambient.Eye.xyz - p) < 0.0) n = -n;
    vec3 tangent = normalize(cross(abs(n.z) < 0.99 ? vec3(0, 0, 1) : vec3(0, 1, 0), n));
    vec3 bitangent = cross(n, tangent);
    float rotation = fract(sin(dot(vec2(pixel), vec2(12.9898, 78.233))) * 43758.5453) * 6.283185307;
    float occluded = 0.0, radius = u_Ambient.Parameters.x;
    for (int index = 0; index < 16; ++index)
    {
        float t = (float(index) + 0.5) / 16.0;
        float angle = rotation + float(index) * 2.39996323;
        float r = sqrt(1.0 - t * t);
        vec3 direction = tangent * (r * cos(angle)) + bitangent * (r * sin(angle)) + n * t;
        vec3 candidate = p + direction * radius * (0.1 + 0.9 * t * t);
        vec4 clip = u_Ambient.ViewProjection * vec4(candidate, 1.0);
        if (clip.w <= 0.0) continue;
        vec3 ndc = clip.xyz / clip.w;
        vec2 uv = ndc.xy * 0.5 + 0.5;
        if (any(lessThan(uv, vec2(0))) || any(greaterThanEqual(uv, vec2(1))) || ndc.z < 0.0 || ndc.z > 1.0) continue;
        ivec2 samplePixel = ivec2(uv * vec2(size));
        float sampleDepth = depthAt(samplePixel);
        if (sampleDepth >= 1.0) continue;
        vec3 actual = positionAt((vec2(samplePixel) + 0.5) / vec2(size), sampleDepth);
        float delta = abs(dot(actual - p, u_Ambient.Forward.xyz));
        float range = smoothstep(0.0, 1.0, radius / max(delta, 1e-4));
        if (dot(actual - candidate, u_Ambient.Forward.xyz) < -u_Ambient.Parameters.y) occluded += range;
    }
    o_Occlusion = pow(clamp(1.0 - occluded / 16.0, 0.0, 1.0), u_Ambient.Parameters.z);
}
