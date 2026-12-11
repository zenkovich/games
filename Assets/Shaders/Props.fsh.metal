// Metal twin of Props.fsh: the props painted with their tiles of the props atlas, the leaves cut out, lit
#include "ForwardLight.fsh"

struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct PropsParams
{
    FORWARD_LIGHT_PARAMS
    float4 u_props[1]; // The atlas in its texture: left, top, right, bottom
};

constant float kTile = 256.0;
constant float2 kAtlas = float2(2048.0, 2048.0);
constant float kGain = 1.163;

// One level of a tile: the texels are kept half a texel inside, so no neighbour bleeds in
static float4 propsLevel(constant PropsParams& params, texture2d<float> atlas, sampler atlasSampler, float tile, float2 uv,
                         float lod)
{
    float size = kTile*exp2(-lod);
    float2 corner = float2(fmod(tile, 8.0)*kTile, floor(tile/8.0)*2.0*kTile + 2.0*kTile*(1.0 - exp2(-lod)));
    float2 share = (corner + fract(uv)*(size - 1.0) + 0.5)/kAtlas;
    float4 rect = params.u_props[0];
    return atlas.sample(atlasSampler, float2(mix(rect.x, rect.z, share.x), mix(rect.y, rect.w, share.y)));
}

fragment float4 fragmentShader(SurfaceVaryings input [[stage_in]],
                               texture2d<float> u_propsTex [[texture(1)]],
                               sampler propsSampler [[sampler(1)]],
                               texture2d<float> u_shadowMap [[texture(2)]],
                               sampler shadowSampler [[sampler(2)]],
                               constant PropsParams& params [[buffer(2)]])
{
    float tile = floor(input.texCoords.x/16.0);
    float2 uv = float2(input.texCoords.x - tile*16.0 - 1.0, input.texCoords.y);
    float2 footprint = float2(length(dfdx(uv)), length(dfdy(uv)));
    float lod = clamp(log2(max(max(footprint.x, footprint.y)*kTile, 1e-4)) - 0.3, 0.0, 7.0);
    float low = floor(lod);
    float4 texel = mix(propsLevel(params, u_propsTex, propsSampler, tile, uv, low),
                       propsLevel(params, u_propsTex, propsSampler, tile, uv, low + 1.0), lod - low);
#ifndef PROPS_SOLID
    if (texel.a < 0.5)
        discard_fragment();
#endif

    float3 albedo = input.color.rgb*texel.rgb*(tile < 16.0 ? kGain : 1.0);
    return float4(litSurface(params, u_shadowMap, shadowSampler, albedo, normalize(input.normal), input.world, 0.0, 0.0,
                             false, input.position.xy), 1.0);
}
