#version 450
layout(set = 0, binding = 0) uniform sampler2D sourceImage;
layout(push_constant) uniform Settings { vec4 parameters; } settings;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 pixel;

void main()
{
    vec2 stepUV = settings.parameters.xy / vec2(textureSize(sourceImage, 0));
    pixel = texture(sourceImage, uv) * 0.227027;
    for (int i = 1; i <= 4; ++i)
    {
        const float weights[4] = float[](0.194595, 0.121622, 0.054054, 0.016216);
        vec2 delta = float(i) * stepUV;
        pixel += weights[i - 1] * (texture(sourceImage, uv - delta) + texture(sourceImage, uv + delta));
    }
}
