vec2 foldOctahedron(vec2 v)
{
    return (1.0 - abs(v.yx)) * mix(vec2(-1.0), vec2(1.0), greaterThanEqual(v, vec2(0.0)));
}

vec3 unpackNormal(vec2 encoded)
{
    vec2 oct = (encoded * 255.0 - 128.0) / 127.0;
    vec3 n = vec3(oct, 1.0 - dot(abs(oct), vec2(1.0)));
    if (n.z < 0.0)
    {
        n.xy = foldOctahedron(n.xy);
    }
    return normalize(n);
}
