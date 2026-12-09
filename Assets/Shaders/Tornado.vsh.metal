// Metal twin of Tornado.vsh
struct TornadoVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 noise;
};

vertex TornadoVaryings vertexShader(uint vertexID [[vertex_id]],
                                    constant O2VertexIn* vertices [[buffer(0)]],
                                    constant O2Uniforms& uniforms [[buffer(1)]])
{
    O2VertexIn input = vertices[vertexID];

    TornadoVaryings output;
    output.position = uniforms.mvpMatrix*float4(input.x, input.y, input.z, 1.0);
    output.color = o2_unpackColor(input.color);
    output.texCoords = input.texCoord0;
    output.noise = float3(input.normal);
    return output;
}
