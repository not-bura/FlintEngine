#version 450
layout(set = 0, binding = 0, rgba32f) readonly uniform image2D history;
layout(location = 0) out vec4 pixel;

void main()
{
    pixel = imageLoad(history, ivec2(gl_FragCoord.xy));
}
