layout(set = 2, binding = 0, std430) readonly buffer Models
{
    mat4 models[];
};

layout(set = 2, binding = 1, std430) readonly buffer Visible
{
    uint visible[];
};

layout(push_constant) uniform Camera
{
    mat4 modelView;
    vec4 projection;
    vec4 materialTint;
    vec4 material;
    uint instanceStart;
} camera;

vec4 toView(vec3 position)
{
    vec4 p = vec4(position, 1.0);
    // NOTE: Zero selects a regular mesh. The two compacted lists use one-based offsets.
    if (camera.instanceStart != 0u)
    {
        uint index = visible[camera.instanceStart - 1u + gl_InstanceIndex];
        p = models[index] * p;
    }
    return camera.modelView * p;
}
