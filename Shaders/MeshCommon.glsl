layout(set = 0, binding = 0, std140) uniform FrameConstants
{
    mat4 ViewProjection;
    vec4 CameraPosition;
    vec4 LightDirections[4];
    vec4 LightRadiance[4];
    vec4 LightCount;
    mat4 ShadowMatrices[4];
    vec4 ShadowInfo; // number of active shadow layers
    vec4 Environment; // enabled, intensity, sin(rotation), cos(rotation)
    vec4 Specular; // enabled, maximum prefilter LOD
    vec4 Diffuse[9]; // irradiance/pi SH coefficients
} u_Frame;

layout(set = 0, binding = 1, std140) uniform MaterialConstants
{
    vec4 BaseColor;
    vec4 Material; // metallic, roughness, unlit, normal texture present
    vec4 EmissiveNormalScale;
    vec4 AlphaOcclusion; // cutoff, mask, double sided, occlusion strength
    vec4 UVTransform[5]; // offset.xy, scale.zw
    vec4 UVExtra[5]; // rotation, UV set
} u_Material;

layout(push_constant) uniform DrawConstants
{
    mat4 Model;
} u_Draw;
