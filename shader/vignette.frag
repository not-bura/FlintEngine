#version 450
layout(set = 0, binding = 0) uniform sampler2D scene;
layout(push_constant) uniform Settings { vec4 parameters; } settings;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 pixel;

void main()
{
    vec2 p = uv * 2.0 - 1.0;
    pixel = texture(scene, uv);
    pixel.rgb *= 1.0 - settings.parameters.x * smoothstep(0.12, 1.4, dot(p, p));
}
