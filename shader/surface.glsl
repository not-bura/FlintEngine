#include "light.glsl"
#ifdef TEXTURED
layout(set = 0, binding = 0) uniform sampler2D baseColor;
#endif
layout(location = 0) in vec4 tint;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec3 viewPosition;
layout(location = 3) flat in vec3 surface;
layout(location = 0) out vec4 pixel;
#ifdef DEFERRED
layout(location = 1) out vec4 surfaceData;
#endif

void main()
{
    vec4 albedo = tint;
#ifdef TEXTURED
    albedo *= texture(baseColor, uv);
#endif

    // NOTE: Face the geometric normal toward the camera for two-sided meshes.
    vec3 n = normalize(cross(dFdx(viewPosition), dFdy(viewPosition)));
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
