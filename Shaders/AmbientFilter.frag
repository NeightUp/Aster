#version 450
#extension GL_GOOGLE_include_directive : require
#include "AmbientCommon.glsl"
layout(location = 0) in vec2 v_UV;
layout(location = 0) out float o_Occlusion;

void main()
{
    ivec2 size = textureSize(sampler2D(u_Depth, u_Point), 0);
    ivec2 pixel = ivec2(v_UV * vec2(size));
    o_Occlusion = 1.0;
    if (depthAt(pixel) >= 1.0) return;
    vec3 center = positionAt(v_UV, depthAt(pixel));
    float value = 0.0, total = 0.0;
    for (int y = -2; y <= 2; ++y)
        for (int x = -2; x <= 2; ++x)
        {
            ivec2 p = pixel + ivec2(x, y);
            if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size)) || depthAt(p) >= 1.0) continue;
            vec3 point = pointAt(p);
            float separation = abs(dot(point - center, u_Ambient.Forward.xyz));
            float weight = exp(-float(x*x+y*y) / 8.0) * exp(-separation / (u_Ambient.Parameters.x * 0.1));
            value += texelFetch(sampler2D(u_Raw, u_Point), p, 0).r * weight;
            total += weight;
        }
    o_Occlusion = total > 0.0 ? value / total : 1.0;
}
