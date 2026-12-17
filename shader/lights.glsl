struct PointLight
{
    vec4 positionRadius;
    vec4 colorIntensity;
};

layout(set = 1, binding = 0, std140) uniform Lights
{
    vec4 sunExtent;
    vec4 colorIntensity;
    PointLight points[8];
    uint count;
    uint resolution;
    uint debugView;
    float farZ;
    vec4 projection;
    vec4 studio;
} lights;

mat3 shadowBasis()
{
    vec3 sun = normalize(lights.sunExtent.xyz);
    vec3 up = abs(sun.y) < 0.99 ? vec3(0, 1, 0) : vec3(1, 0, 0);
    vec3 x = normalize(cross(up, sun));
    vec3 y = cross(sun, x);
    return mat3(x, y, sun);
}

vec3 shadowPosition(vec3 position)
{
    mat3 basis = shadowBasis();
    float extent = lights.sunExtent.w;
    return vec3(dot(basis[0], position) / extent, dot(basis[1], position) / extent,
                0.5 - dot(basis[2], position) / (4.0 * extent));
}
