// Metal twin of SoftParticles.vsh
struct ParticleVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 world;
};

vertex ParticleVaryings vertexShader(uint vertexID [[vertex_id]],
                                     constant O2VertexIn* vertices [[buffer(0)]],
                                     constant O2Uniforms& uniforms [[buffer(1)]])
{
    O2VertexIn input = vertices[vertexID];

    ParticleVaryings output;
    output.position = uniforms.mvpMatrix*float4(input.x, input.y, input.z, 1.0);
    output.color = o2_unpackColor(input.color);
    output.texCoords = input.texCoord0;
    output.world = float3(input.x, input.y, input.z);
    return output;
}
