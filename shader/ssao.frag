#version 450
#extension GL_GOOGLE_include_directive : require
#include "post.glsl"

void main()
{
    pixel = texture(scene, uv);
    if (settings.deferred == 0u)
    {
        return;
    }

    float depth = depthAt(uv);
    if (depth >= 1.0)
    {
        return;
    }

    vec3 center = viewPosition(uv, depth);
    vec3 normal = normalAt(uv);
    float radius = max(settings.parameters.x, 0.001);
    vec2 footprint = 0.5 * settings.projection.xy * radius / center.z;
    float sum = 0.0;
    // NOTE: Rotate per pixel to break up bands without introducing frame-to-frame flicker.
    const int samples = 48;
    float angle = 6.2831853 * fract(52.982 * fract(dot(gl_FragCoord.xy, vec2(0.06711, 0.005837))));
    vec2 direction = vec2(cos(angle), sin(angle));
    const mat2 turn = mat2(-0.737369, 0.675490, -0.675490, -0.737369);
    for (int i = 0; i < samples; ++i)
    {
        vec2 p = uv + footprint * direction * ((float(i) + 0.5) / float(samples));
        direction = turn * direction;
        if (any(lessThan(p, vec2(0))) || any(greaterThanEqual(p, vec2(1))))
        {
            continue;
        }
        float d = depthAt(p);
        if (d >= 1.0)
        {
            continue;
        }
        // NOTE: Reconstruct at the sampled texel center to avoid self-occlusion on sloped planes.
        vec2 size = vec2(textureSize(depthMap, 0));
        vec2 sampleUV = (floor(p * size) + 0.5) / size;
        vec3 delta = viewPosition(sampleUV, d) - center;
        float distance2 = max(dot(delta, delta), 1e-8);
        float weight = max(1.0 - distance2 / (radius * radius), 0.0);
        sum += weight * max(dot(normal, delta) * inversesqrt(distance2) - 0.06, 0.0);
    }
    pixel.rgb *= 1.0 - clamp(settings.parameters.y * sum / float(samples), 0.0, 0.8);
}
