#version 450
#extension GL_GOOGLE_include_directive : require
#include "light.glsl"
layout(set = 0, binding = 0) uniform sampler2D colors;
layout(set = 0, binding = 1) uniform sampler2D surfaceData;
layout(set = 0, binding = 2) uniform sampler2D sceneDepth;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 pixel;

void main()
{
    vec4 albedo = texture(colors, uv);
    vec4 data = texture(surfaceData, uv);
    vec3 surface = unpackSurface(data);
    // NOTE: Cleared pixels have no encoded normal, even when inspecting unlit meshes.
    bool skipLighting = surface.x == unlit;
#ifdef FLINT_DEBUG
    skipLighting = skipLighting && lights.debugView == 0u;
#endif
    if (all(equal(data, vec4(0.0))) || skipLighting)
    {
        pixel = albedo;
        return;
    }

    vec2 ndc = uv * 2.0 - 1.0;
    vec4 k = lights.projection;
    float z = k.w / (textureLod(sceneDepth, uv, 0.0).r - k.z);
    vec3 position = vec3(ndc.x / k.x, -ndc.y / k.y, 1.0) * z;
    pixel = shade(albedo, unpackNormal(data.rg), position, surface);
}
