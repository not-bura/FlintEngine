#include "light.glsl"
#ifdef TEXTURED
layout(set = 0, binding = 0) uniform sampler2D baseColor;
#endif
#ifndef FLINT_SURFACE_INTERFACE
layout(location = 0) in vec4 tint;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec3 viewPosition;
layout(location = 3) flat in vec3 surface;
layout(location = 4) in vec3 viewNormal;
layout(location = 0) out vec4 pixel;
#endif
#ifdef DEFERRED
layout(location = 1) out vec4 surfaceData;
#endif

void main()
{
    vec4 albedo = tint;
#ifdef TEXTURED
    albedo *= texture(baseColor, uv);
#endif

    // NOTE: Procedural meshes can omit normals to request flat shading.
    vec3 face = cross(dFdx(viewPosition), dFdy(viewPosition));
    vec3 n = normalize(dot(viewNormal, viewNormal) > 0.0 ? viewNormal : face);
    if (dot(n, viewPosition) > 0.0)
    {
        n = -n;
    }

#ifdef DEFERRED
    pixel = albedo;
    surfaceData = packSurface(n, surface);
#else
    pixel = shade(albedo, n, viewPosition, surface);
#endif
}
