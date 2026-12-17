#version 450
layout(set = 0, binding = 0) uniform sampler2D scene;
layout(set = 0, binding = 1) uniform sampler2D glow;
layout(push_constant) uniform Settings
{
    float brightness;
    float contrast;
    float saturation;
    float exposure;
    float bloomStrength;
    uint toneMapping;
    uint encodeSRGB;
} settings;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 pixel;

void main()
{
    pixel = texture(scene, uv);
    vec3 hdr = max(pixel.rgb, vec3(0.0));
    if (settings.bloomStrength > 0.0)
    {
        hdr += texture(glow, uv).rgb * settings.bloomStrength;
    }
    hdr *= settings.exposure;

    if (settings.toneMapping == 1u)
    {
        hdr = hdr / (1.0 + hdr);
    }
    else if (settings.toneMapping == 2u)
    {
        hdr = (hdr * (2.51 * hdr + 0.03)) / (hdr * (2.43 * hdr + 0.59) + 0.14);
    }

    pixel.rgb = clamp(hdr, 0.0, 1.0);
    if (settings.encodeSRGB != 0u)
    {
        pixel.rgb = mix(12.92 * pixel.rgb, 1.055 * pow(pixel.rgb, vec3(1.0 / 2.4)) - 0.055,
                        greaterThan(pixel.rgb, vec3(0.0031308)));
    }
    float luma = dot(pixel.rgb, vec3(0.2126, 0.7152, 0.0722));
    vec3 color = mix(vec3(luma), pixel.rgb, settings.saturation);
    pixel.rgb = ((color - 0.5) * settings.contrast + 0.5) * settings.brightness;
}
