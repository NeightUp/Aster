layout(set = 0, binding = 0, std140) uniform AmbientConstants
{
    mat4 ViewProjection;
    mat4 InverseViewProjection;
    vec4 Eye;
    vec4 Parameters; // radius, bias, strength
    vec4 Forward;
} u_Ambient;
layout(set = 0, binding = 1) uniform texture2D u_Depth;
layout(set = 0, binding = 2) uniform texture2D u_Raw;
layout(set = 0, binding = 3) uniform sampler u_Point;

vec3 positionAt(vec2 uv, float depth)
{
    vec4 point = u_Ambient.InverseViewProjection * vec4(uv * 2.0 - 1.0, depth, 1.0);
    return point.xyz / point.w;
}

float depthAt(ivec2 pixel)
{
    ivec2 size = textureSize(sampler2D(u_Depth, u_Point), 0);
    return texelFetch(sampler2D(u_Depth, u_Point), clamp(pixel, ivec2(0), size - 1), 0).r;
}

vec3 pointAt(ivec2 pixel)
{
    ivec2 size = textureSize(sampler2D(u_Depth, u_Point), 0);
    pixel = clamp(pixel, ivec2(0), size - 1);
    return positionAt((vec2(pixel) + 0.5) / vec2(size), depthAt(pixel));
}
