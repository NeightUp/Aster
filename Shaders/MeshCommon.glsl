layout(set = 0, binding = 0, std140) uniform FrameConstants
{
    mat4 ViewProjection;
    vec4 CameraPosition;
    vec4 LightDirection;
    vec4 LightColor;
} u_Frame;

layout(push_constant) uniform DrawConstants
{
    mat4 Model;
    vec4 BaseColor;
    vec4 Material; // metallic, roughness, unlit, UV set
    vec4 UVTransform; // offset.xy, scale.zw
    vec4 Extra; // UV rotation, alpha cutoff, alpha mode, double sided
} u_Draw;
