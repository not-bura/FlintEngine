#version 450
layout(set = 0, binding = 0) uniform sampler2D sourceImage;
layout(push_constant) uniform Blur
{
    vec2 offset;
    float threshold;
} blur;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 pixel;

vec3 sampleBright(vec2 location)
{
    vec3 color = texture(sourceImage, location).rgb;
    // NOTE: Extract highlights only on the first pass and preserve their hue.
    float peak = max(max(color.r, color.g), color.b);
    return color * max(0.0, 1.0 - blur.threshold / max(peak, 0.00001));
}

void main()
{
    const float weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
    vec3 sum = sampleBright(uv) * weights[0];
    for (int i = 1; i <= 4; ++i)
    {
        vec2 delta = blur.offset * float(i);
        sum += (sampleBright(uv - delta) + sampleBright(uv + delta)) * weights[i];
    }
    pixel = vec4(sum, 1.0);
}
