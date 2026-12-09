#version 450
layout(location = 0) out vec2 v_NDC;
void main()
{
    v_NDC = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0;
    gl_Position = vec4(v_NDC, 0, 1);
}
