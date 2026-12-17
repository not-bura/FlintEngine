#version 450
layout(set=0, binding=0) uniform sampler2D atlas;
layout(location=0) in vec4 tint;
layout(location=1) in vec2 uv;
layout(location=0) out vec4 pixel;
void main()
{
    pixel = vec4(tint.rgb, tint.a * textureLod(atlas, uv, 0.0).r);
}
