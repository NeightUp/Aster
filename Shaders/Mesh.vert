#version 450

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 0) out vec4 v_Color;

layout(push_constant) uniform DrawConstants
{
    mat4 ViewProjectionModel;
    vec4 BaseColor;
} u_Draw;

void main()
{
    gl_Position = u_Draw.ViewProjectionModel * vec4(a_Position, 1.0);
    v_Color = a_Color * u_Draw.BaseColor;
}
