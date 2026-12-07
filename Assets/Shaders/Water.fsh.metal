// Metal twin of Water.fsh: the shallowness kept as the length of the normal, the wet sand at the very bank
struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct SurfaceOut
{
    float4 albedo [[color(0)]];
    float4 normal [[color(1)]];
    float4 position [[color(2)]];
};

fragment SurfaceOut fragmentShader(SurfaceVaryings input [[stage_in]])
{
    float shallow = 1.0 - clamp(input.texCoords.x/max(input.texCoords.y, 1.0), 0.0, 1.0);
    float3 albedo = mix(input.color.rgb, float3(0.52, 0.5, 0.4), smoothstep(0.86, 1.0, shallow)*0.8);

    SurfaceOut output;
    output.albedo = float4(albedo, 1.0);
    output.normal = float4(normalize(input.normal)*(0.25 + 0.5*shallow), 1.0);
    output.position = float4(input.world, 1.0);
    return output;
}
