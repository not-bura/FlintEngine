#version 450
#extension GL_GOOGLE_include_directive : require
#include "post.glsl"
layout(set = 0, binding = 1) uniform sampler2D blurred;

layout(set = 0, binding = 2) uniform sampler2D mask;

void main()
{
    // NOTE: Match compute pixel centers even at odd framebuffer sizes.
    vec2 center = gl_FragCoord.xy / vec2(textureSize(scene, 0));
    float fade = textureLod(mask, center, 0.0).r * settings.parameters.x;
    pixel = mix(textureLod(scene, center, 0.0), textureLod(blurred, center, 0.0), fade);
}
