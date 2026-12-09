// Metal twin of SkyDome.vsh: the dome of the sky around the camera
struct SkyVaryings
{
    float4 position [[position]];
    float2 texCoords;
    float3 direction;
};

struct SkyParams
{
    float4 u_sky[8];
    float4 u_grade[6];
};

vertex SkyVaryings vertexShader(uint vertexID [[vertex_id]],
                                constant O2VertexIn* vertices [[buffer(0)]],
                                constant O2Uniforms& uniforms [[buffer(1)]],
                                constant SkyParams& params [[buffer(2)]])
{
    O2VertexIn input = vertices[vertexID];

    SkyVaryings output;
    output.position = uniforms.mvpMatrix*float4(params.u_sky[0].xyz + float3(input.x, input.y, input.z)*params.u_sky[0].w, 1.0);
    output.texCoords = input.texCoord0;
    output.direction = float3(input.normal);
    return output;
}
