#include "lights.glsl"
layout(set = 1, binding = 1) uniform sampler2D shadowMap;

const float unlit = 0.0;
const float lit = 1.0;
const float pbr = 2.0;
const float toon = 3.0;
const float pi = 3.14159265;

#include "normal.glsl"

// NOTE: Codes 0, 1 and 255 select unlit, diffuse and toon. PBR uses 2 through 254.
vec4 packSurface(vec3 n, vec3 surface)
{
    vec2 oct = n.xy / dot(abs(n), vec3(1.0));
    if (n.z < 0.0)
    {
        oct = foldOctahedron(oct);
    }

    float code = surface.x == pbr ? 2.0 + round(surface.y * 252.0) : (surface.x == toon ? 255.0 : surface.x);
    return vec4((oct * 127.0 + 128.0) / 255.0, surface.z, code / 255.0);
}

vec3 unpackSurface(vec4 data)
{
    float code = round(data.a * 255.0);
    if (code == 255.0)
    {
        return vec3(toon, 0.0, data.b);
    }
    return vec3(min(code, pbr), max(code - 2.0, 0.0) / 252.0, data.b);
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

    if (surface.x == toon)
    {
        float bands = 0.42 * smoothstep(0.19, 0.21, nl) + 0.48 * smoothstep(0.64, 0.66, nl);
        float highlight = dot(reflect(-light, n), view);
        float gloss = smoothstep(0.90, 0.93, highlight) * step(0.2, nl);
        return albedo.rgb * bands + vec3(0.55 * gloss);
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

// NOTE: Camera-relative softboxes approximate a studio without an environment texture.
vec3 studioLight(vec3 base, vec3 n, vec3 view, float metal, float roughness)
{
    vec3 r = reflect(-view, n);
    float blur = roughness * roughness;
    float width = 0.04 + blur;
    float key = smoothstep(0.86 - width, 0.86 + width, dot(r, normalize(vec3(-0.8, 0.9, -0.2))));
    float edge = smoothstep(0.93 - width, 0.93 + width, dot(r, normalize(vec3(1.0, 0.35, 0.6))));
    vec3 sky = mix(vec3(0.13, 0.09, 0.08), vec3(0.46, 0.59, 0.83), smoothstep(-0.4, 0.7, r.y));
    vec3 panels = vec3(1.6, 1.5, 1.4) * key + vec3(1.6, 2.2, 3.0) * edge;
    vec3 f0 = mix(vec3(0.04), base, metal);
    float grazing = pow(1.0 - clamp(dot(n, view), 0.0, 1.0), 5.0);
    vec3 fresnel = mix(f0, max(f0, vec3(1.0 - roughness)), grazing);
    vec3 diffuse = base * (1.0 - metal) * (0.18 + 0.08 * n.y);
    return diffuse + (sky + panels / (1.0 + 5.0 * blur)) * fresnel;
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
#ifdef FLINT_DEBUG
    switch (lights.debugView)
    {
    case 1u:
        return albedo;
    case 2u:
        return vec4(n * 0.5 + 0.5, 1.0);
    case 3u:
        return vec4(vec3(surface.z), 1.0);
    case 4u:
        return vec4(vec3(surface.x == pbr ? surface.y : 0.0), 1.0);
    case 5u:
        return vec4(vec3(log2(1.0 + position.z) / log2(1.0 + lights.farZ)), 1.0);
    case 6u:
        return vec4(vec3(visibilityAt(position, dot(n, normalize(lights.sunExtent.xyz)))), 1.0);
    }

#endif
    if (surface.x == unlit)
    {
        return albedo;
    }

    vec3 view = normalize(-position);
    vec3 sun = normalize(lights.sunExtent.xyz);
    vec3 color = albedo.rgb * (surface.x == lit ? 0.3 : 0.08);
    if (surface.x == toon)
    {
        float rim = 1.0 - smoothstep(0.17, 0.24, dot(n, view));
        color = albedo.rgb * vec3(0.23, 0.25, 0.38) + vec3(0.35, 0.45, 0.6) * rim;
    }
    if (surface.x == pbr && lights.studio.x > 0.0)
    {
        color += lights.studio.x * studioLight(albedo.rgb, n, view, surface.y, surface.z);
    }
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
