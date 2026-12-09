// Metal twin of CastleSplinters.fsh: the splinter cards lit as the pieces are, cut out by the alpha of their texture
#include "ForwardLight.fsh"

struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct PieceParams
{
    FORWARD_LIGHT_PARAMS
    float4 u_burn[2];
};

fragment float4 fragmentShader(SurfaceVaryings input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               texture2d<float> u_shadowMap [[texture(1)]],
                               sampler shadowSampler [[sampler(1)]],
                               constant PieceParams& params [[buffer(2)]])
{
    float4 texel = u_texture.sample(textureSampler, input.texCoords);
    if (texel.a < 0.5)
        discard_fragment();

    float3 albedo = input.color.rgb*texel.rgb;
    return float4(litSurface(params, u_shadowMap, shadowSampler, albedo, normalize(input.normal), input.world,
                             0.0, 0.0, false, input.position.xy), 1.0);
}
