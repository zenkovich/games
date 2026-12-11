// Metal twin of ShadowCopy.vsh
struct CopyVaryings
{
    float4 position [[position]];
};

vertex CopyVaryings vertexShader(uint vertexID [[vertex_id]],
                                 constant O2VertexIn* vertices [[buffer(0)]],
                                 constant O2Uniforms& uniforms [[buffer(1)]])
{
    O2VertexIn input = vertices[vertexID];

    CopyVaryings output;
    output.position = float4(input.x, input.y, 0.5, 1.0);
    return output;
}
