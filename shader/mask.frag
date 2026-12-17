#version 450
layout(push_constant) uniform Settings { vec4 parameters; } settings;
layout(location = 0) in vec2 uv;
layout(location = 0) out float mask;

void main()
{
    mask = smoothstep(settings.parameters.x, settings.parameters.y, length(uv - 0.5));
}
