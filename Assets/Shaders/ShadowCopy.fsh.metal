// Metal twin of ShadowCopy.fsh
struct CopyVaryings
{
    float4 position [[position]];
};

struct CopyParams
{
    float u_depthShare; // Depth of the target's depth buffer per unit of the map's depth
};

struct CopyOutput
{
    float4 color [[color(0)]];
    float  depth [[depth(any)]];
};

fragment CopyOutput fragmentShader(CopyVaryings input [[stage_in]],
                                   texture2d<float> u_texture [[texture(0)]],
                                   constant CopyParams& params [[buffer(2)]])
{
    float3 bytes = floor(u_texture.read(uint2(input.position.xy)).rgb*255.0 + 0.5);

    CopyOutput output;
    output.depth = dot(bytes, float3(65536.0, 256.0, 1.0))/16777215.0*params.u_depthShare;
    output.color = float4(bytes/255.0, 1.0);
    return output;
}
