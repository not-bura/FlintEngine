#include "normal.glsl"

layout(set = 0, binding = 0) uniform sampler2D scene;
layout(set = 1, binding = 0) uniform sampler2D albedoMap;
layout(set = 1, binding = 1) uniform sampler2D surfaceMap;
layout(set = 1, binding = 2) uniform sampler2D depthMap;
layout(push_constant) uniform Settings
{
    vec4 parameters;
    vec4 projection;
    uint deferred;
} settings;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 pixel;

float depthAt(vec2 p)
{
    return textureLod(depthMap, p, 0.0).r;
}

float linearDepth(float depth)
{
    return settings.projection.w / (depth - settings.projection.z);
}

vec3 viewPosition(vec2 p, float depth)
{
    vec2 xy = (p * 2.0 - 1.0) / settings.projection.xy;
    return vec3(xy.x, -xy.y, 1.0) * linearDepth(depth);
}

vec3 normalAt(vec2 p)
{
    return unpackNormal(textureLod(surfaceMap, p, 0.0).rg);
}
