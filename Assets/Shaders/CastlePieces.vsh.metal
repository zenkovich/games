// Metal twin of CastlePieces.vsh, the vertex shader of the pieces and of the ground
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
                                    constant O2Uniforms& uniforms [[buffer(1)]])
{
    O2VertexIn input = vertices[vertexID];

    SurfaceVaryings output;
    output.position = uniforms.mvpMatrix*float4(input.x, input.y, input.z, 1.0);
    output.color = o2_unpackColor(input.color);
    output.texCoords = input.texCoord0;
    output.normal = input.normal;
    output.world = float3(input.x, input.y, input.z);
    return output;
}
