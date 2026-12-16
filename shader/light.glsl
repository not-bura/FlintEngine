#include "lights.glsl"
layout(set = 1, binding = 1) uniform sampler2D shadowMap;

const float unlit = 0.0;
const float lit = 1.0;
const float pbr = 2.0;
const float pi = 3.14159265;

vec2 foldOctahedron(vec2 v)
{
    return (1.0 - abs(v.yx)) * mix(vec2(-1.0), vec2(1.0), greaterThanEqual(v, vec2(0.0)));
}

// NOTE: Reserve alpha codes 0 and 1 for background/unlit and diffuse surfaces.
vec4 packSurface(vec3 n, vec3 surface)
{
    vec2 oct = n.xy / dot(abs(n), vec3(1.0));
    if (n.z < 0.0)
    {
        oct = foldOctahedron(oct);
    }

    float code = surface.x == pbr ? 2.0 + round(surface.y * 253.0) : surface.x;
    return vec4((oct * 127.0 + 128.0) / 255.0, surface.z, code / 255.0);
}

vec3 unpackNormal(vec2 encoded)
{
    vec2 oct = (encoded * 255.0 - 128.0) / 127.0;
    vec3 n = vec3(oct, 1.0 - dot(abs(oct), vec2(1.0)));
    if (n.z < 0.0)
    {
        n.xy = foldOctahedron(n.xy);
    }
    return normalize(n);
}

vec3 unpackSurface(vec4 data)
{
    float code = round(data.a * 255.0);
    return vec3(min(code, pbr), max(code - 2.0, 0.0) / 253.0, data.b);
}

float smithG1(float cosine, float k)
{
    return cosine / (cosine * (1.0 - k) + k);
}

vec3 directLight(vec4 albedo, vec3 n, vec3 view, vec3 surface, vec3 light)
{
    float nl = max(dot(n, light), 0.0);
    if (surface.x == lit)
    {
        return albedo.rgb * (0.7 * nl);
    }

    // NOTE: Clamp the GGX lobe width to keep zero roughness finite.
    float metallic = surface.y;
    float roughness = max(surface.z, 0.05);
    if (nl == 0.0 || dot(light, view) < -0.99999)
    {
        return vec3(0.0);
    }
    vec3 h = normalize(light + view);
    float nv = max(dot(n, view), 0.0001);
    float nh = clamp(dot(n, h), 0.0, 1.0);
    float vh = clamp(dot(view, h), 0.0, 1.0);
    float a = roughness * roughness;
    float a2 = a * a;
    float d = (1.0 - nh * nh) + nh * nh * a2;
    float distribution = a2 / (pi * d * d);
    float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    float visibility = smithG1(nv, k) * smithG1(nl, k);
    vec3 f0 = mix(vec3(0.04), albedo.rgb, metallic);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
    vec3 specular = distribution * visibility * fresnel / max(4.0 * nv * nl, 0.0001);
    vec3 diffuse = (1.0 - fresnel) * (1.0 - metallic) * albedo.rgb / pi;
    return (diffuse + specular) * nl * pi;
}

float visibilityAt(vec3 position, float nl)
{
    if (lights.resolution == 0u)
    {
        return 1.0;
    }

    vec3 p = shadowPosition(position);
    p.xy = p.xy * 0.5 + 0.5;
    if (any(lessThan(p, vec3(0.0))) || any(greaterThan(p, vec3(1.0))))
    {
        return 1.0;
    }

    float texel = 1.0 / float(lights.resolution);
    float bias = texel * (0.35 + 1.5 * (1.0 - clamp(nl, 0.0, 1.0)));
    float sum = 0.0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            float depth = textureLod(shadowMap, p.xy + vec2(x, y) * texel, 0.0).r;
            sum += step(p.z - bias, depth);
        }
    }
    return sum / 9.0;
}

vec4 shade(vec4 albedo, vec3 n, vec3 position, vec3 surface)
{
    if (surface.x == unlit)
    {
        return albedo;
    }

    vec3 view = normalize(-position);
    vec3 sun = normalize(lights.sunExtent.xyz);
    vec3 color = albedo.rgb * (surface.x == lit ? 0.3 : 0.08);
    color += directLight(albedo, n, view, surface, sun) * lights.colorIntensity.rgb *
             lights.colorIntensity.w * visibilityAt(position, dot(n, sun));

    for (uint i = 0u; i < lights.count; ++i)
    {
        PointLight point = lights.points[i];
        vec3 delta = point.positionRadius.xyz - position;
        float r = point.positionRadius.w;
        float distance2 = dot(delta, delta);
        if (distance2 < r * r && distance2 > 1e-8)
        {
            float fade = 1.0 - distance2 / (r * r);
            color += directLight(albedo, n, view, surface, delta * inversesqrt(distance2)) *
                     point.colorIntensity.rgb * point.colorIntensity.w * fade * fade;
        }
    }
    return vec4(color, albedo.a);
}
