#version 450
layout(location = 0) out vec2 v_UV;
void main()
{
    vec2 position = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0;
    gl_Position = vec4(position, 0, 1);
    // NVRHI uses a negative viewport height; image row zero is at the top.
    v_UV = vec2(position.x * 0.5 + 0.5, 0.5 - position.y * 0.5);
}
