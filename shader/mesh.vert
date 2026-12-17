#version 450
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;
layout(location = 2) in vec2 coordinates;
layout(location = 3) in vec3 normal;
layout(location = 4) out vec3 viewNormal;
layout(location = 0) out vec4 tint;
layout(location = 1) out vec2 uv;

layout(location = 2) out vec3 viewPosition;
layout(location = 3) flat out vec3 surface;

#include "instances.glsl"

void main()
{
    // NOTE: The camera looks toward +Z. Vulkan maps near and far to 0 and 1.
    mat4 transform = objectToView();
    vec4 p = transform * vec4(position, 1.0);
    // NOTE: Cofactors preserve normal direction under nonuniform scale, up to a common sign.
    mat3 m = mat3(transform);
    viewNormal = mat3(cross(m[1], m[2]), cross(m[2], m[0]), cross(m[0], m[1])) * normal;
    vec4 k = camera.projection;
    gl_Position = vec4(k.x * p.x, -k.y * p.y, k.z * p.z + k.w, p.z);
    tint = color * camera.materialTint;
    surface = camera.material.xyz;
    viewPosition = p.xyz;
    uv = coordinates;
}
