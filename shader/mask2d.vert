#version 450
layout(push_constant) uniform Frame { vec2 scale; } frame;
layout(location=0) in vec2 position;
layout(location=1) in vec4 color;
layout(location=2) in vec2 texcoord;
layout(location=0) out vec4 tint;
layout(location=1) out vec2 uv;
void main()
{
    gl_Position = vec4(position * frame.scale - 1.0, 0, 1);
    tint = color;
    uv = texcoord;
}
