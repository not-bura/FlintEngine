fshader 1
input 0 vec3 position
input 1 vec4 color
input 2 vec2 coordinates
input 3 vec3 normal
varying 0 vec4 tint
varying 1 vec2 uv
varying 2 vec3 viewPosition
varying 3 vec3 surface flat
varying 4 vec3 viewNormal
output 0 vec4 pixel

@vertex
#ifdef FLINT_PLAYER
layout(push_constant) uniform Parameters { vec4 clip; };
#elif defined(GL_ES)
layout(location = 4) in mat4 instanceModel;
uniform bool instanced;
uniform mat4 model, projection;
uniform vec3 materialTint;
#else
#include "instances.glsl"
#endif

void main()
{
#ifdef FLINT_PLAYER
    // The desktop batch contains view-space vertices and per-vertex colors.
    gl_Position = vec4(clip.xy * position.xy, clip.z * position.z + clip.w, position.z);
    viewPosition = position;
    tint = color;
#else
#ifdef GL_ES
    mat4 transform = instanced ? model * instanceModel : model;
#else
    mat4 transform = objectToView();
#endif
    vec4 p = transform * vec4(position, 1.0);
    viewPosition = p.xyz;
#ifdef GL_ES
    gl_Position = projection * p;
    tint = vec4(materialTint, 1.0);
#else
    // Cofactors preserve normal direction under nonuniform scale, up to a common sign.
    mat3 m = mat3(transform);
    viewNormal = mat3(cross(m[1], m[2]), cross(m[2], m[0]), cross(m[0], m[1])) * normal;
    vec4 k = camera.projection;
    gl_Position = vec4(k.x * p.x, -k.y * p.y, k.z * p.z + k.w, p.z);
    tint = color * camera.materialTint;
    surface = camera.material.xyz;
    uv = coordinates;
#endif
#endif
}

@fragment
#if defined(GL_ES) || defined(FLINT_PLAYER)
void main()
{
    vec3 n = normalize(cross(dFdy(viewPosition), dFdx(viewPosition)));
    float light = 0.32 + 0.68 * max(0.0, dot(n, normalize(vec3(-0.4, 0.7, -0.6))));
    pixel = vec4(tint.rgb * light, tint.a);
}
#else
#define FLINT_SURFACE_INTERFACE
#define TEXTURED
#include "surface.glsl"
#endif
