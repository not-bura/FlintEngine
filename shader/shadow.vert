#version 450
#extension GL_GOOGLE_include_directive : require
#include "lights.glsl"
layout(location = 0) in vec3 position;
#include "instances.glsl"

void main()
{
    vec3 p = (toView(position)).xyz;
    gl_Position = vec4(shadowPosition(p), 1.0);
}
