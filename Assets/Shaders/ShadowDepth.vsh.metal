// Metal twin of ShadowDepth.vsh
struct ShadowVaryings
{
    float4 position [[position]];
    float3 world;
};

vertex ShadowVaryings vertexShader(uint vertexID [[vertex_id]],
                                   constant O2VertexIn* vertices [[buffer(0)]],
                                   constant O2Uniforms& uniforms [[buffer(1)]])
{
    O2VertexIn input = vertices[vertexID];

    ShadowVaryings output;
    output.position = uniforms.mvpMatrix*float4(input.x, input.y, input.z, 1.0);
    output.world = float3(input.x, input.y, input.z);
    return output;
}
