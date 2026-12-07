// Metal twin of Surface.fsh: the plain surfaces of the world lit
#include "ForwardLight.fsh"

struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct SurfaceParams
{
    FORWARD_LIGHT_PARAMS
};

fragment float4 fragmentShader(SurfaceVaryings input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               texture2d<float> u_shadowMap [[texture(1)]],
                               sampler shadowSampler [[sampler(1)]],
                               constant SurfaceParams& params [[buffer(2)]])
{
    float4 texel = u_texture.sample(textureSampler, input.texCoords);
    float3 albedo = input.color.rgb*texel.rgb;
    return float4(litSurface(params, u_shadowMap, shadowSampler, albedo, normalize(input.normal), input.world, 0.0, 0.0,
                             false, input.position.xy), 1.0);
}
