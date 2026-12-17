#version 450
#extension GL_GOOGLE_include_directive : require
#include "post.glsl"

float crease(vec2 a, vec2 b)
{
    float da = depthAt(a);
    float db = depthAt(b);
    if (da == 1.0 || db == 1.0)
    {
        return da != db ? 1.0 : 0.0;
    }

    float za = linearDepth(da);
    float zb = linearDepth(db);
    float gap = abs(za - zb) / min(za, zb);
    float bend = 1.0 - dot(normalAt(a), normalAt(b));
    return max(smoothstep(0.035, 0.09, gap), smoothstep(0.12, 0.32, bend));
}

void main()
{
    vec2 stepUV = settings.parameters.x / vec2(textureSize(scene, 0));
    float edge;
    if (settings.deferred != 0u)
    {
        vec2 x = vec2(stepUV.x, 0);
        vec2 y = vec2(0, stepUV.y);
        edge = max(crease(uv - x, uv + x), crease(uv - y, uv + y));
    }
    else
    {
        vec3 dx = texture(scene, uv + vec2(stepUV.x, 0)).rgb - texture(scene, uv - vec2(stepUV.x, 0)).rgb;
        vec3 dy = texture(scene, uv + vec2(0, stepUV.y)).rgb - texture(scene, uv - vec2(0, stepUV.y)).rgb;
        edge = smoothstep(0.015, 0.09, dot(dx, dx) + dot(dy, dy));
    }
    pixel = texture(scene, uv);
    pixel.rgb = mix(pixel.rgb, vec3(0.009, 0.006, 0.018), edge * settings.parameters.y);
}
