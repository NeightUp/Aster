#version 450
layout(location=0) in vec2 a_Position;
layout(location=1) in vec2 a_UV;
layout(location=2) in vec4 a_Color;
layout(location=0) out vec2 v_UV;
layout(location=1) out vec4 v_Color;
layout(push_constant) uniform Constants { vec2 Scale; vec2 Translate; } u_Draw;
void main()
{
    gl_Position = vec4(a_Position * u_Draw.Scale + u_Draw.Translate, 0, 1);
    v_UV = a_UV;
    v_Color = a_Color;
}
