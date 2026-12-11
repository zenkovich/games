// Metal twin of PieceInstances.vsh: the castle pieces placed by their elements of the data
struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

vertex SurfaceVaryings vertexShader(uint vertexID [[vertex_id]],
                                    constant O2VertexIn* vertices [[buffer(0)]],
                                    constant O2Uniforms& uniforms [[buffer(1)]],
                                    constant float4* u_data [[buffer(3)]])
{
    O2VertexIn input = vertices[vertexID];
    float3 encodedNormal = float3(input.normal);
    float encoded = length(encodedNormal);
    int piece = max(int(encoded + 0.5) - 1, 0);
    float4 x = u_data[piece*4];
    float4 y = u_data[piece*4 + 1];
    float4 z = u_data[piece*4 + 2];
    float4 look = u_data[piece*4 + 3];
    SurfaceVaryings output;
    // Glass has its shade below zero: its own pass draws it over the frame behind it
    if (look.x < -0.5)
    {
        output.position = float4(0.0, 0.0, -2.0, 1.0);
        output.color = float4(0.0);
        output.texCoords = float2(0.0);
        output.normal = float3(0.0, 0.0, 1.0);
        output.world = float3(0.0);
        return output;
    }

    float3 local = float3(input.x, input.y, input.z);
    float3 world = float3(dot(x.xyz, local) + x.w, dot(y.xyz, local) + y.w, dot(z.xyz, local) + z.w);
    float3 normal = encodedNormal/encoded;
    float4 color = o2_unpackColor(input.color);

    output.position = uniforms.mvpMatrix*float4(world, 1.0);
    float3 shaded = mix(min(color.rgb*look.x, float3(1.0)), float3(1.0, 0.36, 0.22), look.z*0.7);
    output.color = float4(mix(shaded, float3(0.42, 1.0, 0.36), look.w*0.7), look.y);
    output.texCoords = input.texCoord0;
    output.normal = float3(dot(x.xyz, normal), dot(y.xyz, normal), dot(z.xyz, normal));
    output.world = world;
    return output;
}
