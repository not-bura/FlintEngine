fshader 1
input 0 vec2 position
input 1 vec4 color
varying 0 vec4 tint
output 0 vec4 pixel
param vec2 scale

@vertex
#ifdef GL_ES
uniform mat3 model;
#endif

void main()
{
    vec2 point = position;
#ifdef GL_ES
    // Android submits local coordinates. Vulkan batches screen-space vertices.
    point = (model * vec3(position, 1.0)).xy;
#endif
    gl_Position = vec4(point * scale - 1.0, 0.0, 1.0);
#ifdef GL_ES
    gl_Position.y = -gl_Position.y;
#endif
    tint = color;
}

@fragment
void main()
{
    pixel = tint;
}
