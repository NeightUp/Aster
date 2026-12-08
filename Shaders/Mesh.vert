#version 450
#extension GL_GOOGLE_include_directive : require
#include "MeshCommon.glsl"

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec4 a_Color;
layout(location = 3) in vec2 a_UV0;
layout(location = 4) in vec2 a_UV1;
layout(location = 5) in vec4 a_Tangent;
layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec3 v_Normal;
layout(location = 2) out vec3 v_WorldPosition;
layout(location = 3) out vec2 v_UV0;
layout(location = 4) out vec2 v_UV1;
layout(location = 5) out vec4 v_Tangent;

void main()
{
    vec4 world = u_Draw.Model * vec4(a_Position, 1.0);
    gl_Position = u_Frame.ViewProjection * world;
    v_Color = a_Color * u_Material.BaseColor;
    mat3 normalMatrix = mat3(u_Draw.Model);
    if (abs(determinant(normalMatrix)) > 1e-8)
        normalMatrix = transpose(inverse(normalMatrix));
    v_Normal = normalMatrix * a_Normal;
    v_WorldPosition = world.xyz;
    v_UV0 = a_UV0;
    v_UV1 = a_UV1;
    v_Tangent = vec4(mat3(u_Draw.Model) * a_Tangent.xyz,
        a_Tangent.w * (determinant(mat3(u_Draw.Model)) < 0.0 ? -1.0 : 1.0));
}
