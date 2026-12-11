// Metal twin of PieceShadow.vsh
struct ShadowVaryings
{
    float4 position [[position]];
    float3 world;
};

vertex ShadowVaryings vertexShader(uint vertexID [[vertex_id]],
                                   constant O2VertexIn* vertices [[buffer(0)]],
                                   constant O2Uniforms& uniforms [[buffer(1)]],
                                   constant float4* u_data [[buffer(3)]])
{
    O2VertexIn input = vertices[vertexID];
    int piece = max(int(length(float3(input.normal)) + 0.5) - 1, 0);
    float4 x = u_data[piece*4];
    float4 y = u_data[piece*4 + 1];
    float4 z = u_data[piece*4 + 2];
    ShadowVaryings output;
    if (u_data[piece*4 + 3].x < -0.5)
    {
        output.position = float4(0.0, 0.0, -2.0, 1.0);
        output.world = float3(0.0);
        return output;
    }

    float3 local = float3(input.x, input.y, input.z);
    float3 world = float3(dot(x.xyz, local) + x.w, dot(y.xyz, local) + y.w, dot(z.xyz, local) + z.w);

    output.position = uniforms.mvpMatrix*float4(world, 1.0);
    output.world = world;
    return output;
}
