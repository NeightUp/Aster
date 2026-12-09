#version 450
#extension GL_GOOGLE_include_directive : require
#include "MeshCommon.glsl"
layout(location = 0) in vec4 v_Color;
layout(location = 3) in vec2 v_UV0;
layout(location = 4) in vec2 v_UV1;
layout(set = 0, binding = 2) uniform texture2D u_BaseColor;
layout(set = 0, binding = 11) uniform sampler u_BaseSampler;

void main()
{
    if (u_Material.AlphaOcclusion.y > 0.5)
    {
        vec4 transform = u_Material.UVTransform[0];
        vec4 extra = u_Material.UVExtra[0];
        vec2 uv = (extra.y < 0.5 ? v_UV0 : v_UV1) * transform.zw;
        float c = cos(extra.x), s = sin(extra.x);
        uv = mat2(c, s, -s, c) * uv + transform.xy;
        if (v_Color.a * texture(sampler2D(u_BaseColor, u_BaseSampler), uv).a < u_Material.AlphaOcclusion.x)
            discard;
    }
}
