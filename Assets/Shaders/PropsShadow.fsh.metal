// Metal twin of PropsShadow.fsh: the props into the shadow map, the leaves cut out of it
struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct PropsShadowParams
{
    float4 u_props[1];      // The atlas in its texture: left, top, right, bottom
    float4 u_shadowAxis[1]; // xyz - direction the light goes, w - depth the map starts from
    float  u_shadowScale;   // One over the depth the map covers
};

constant float kTile = 256.0;
constant float2 kAtlas = float2(2048.0, 2048.0);

fragment float4 fragmentShader(SurfaceVaryings input [[stage_in]],
                               texture2d<float> u_propsTex [[texture(1)]],
                               sampler propsSampler [[sampler(1)]],
                               constant PropsShadowParams& params [[buffer(2)]])
{
    float tile = floor(input.texCoords.x/16.0);
    if (tile >= 16.0)
    {
        float2 uv = float2(input.texCoords.x - tile*16.0 - 1.0, input.texCoords.y);
        float lod = 2.0;
        float size = kTile*exp2(-lod);
        float2 corner = float2(fmod(tile, 8.0)*kTile, floor(tile/8.0)*2.0*kTile + 2.0*kTile*(1.0 - exp2(-lod)));
        float2 share = (corner + fract(uv)*(size - 1.0) + 0.5)/kAtlas;
        float4 rect = params.u_props[0];
        if (u_propsTex.sample(propsSampler, float2(mix(rect.x, rect.z, share.x), mix(rect.y, rect.w, share.y))).a < 0.5)
            discard_fragment();
    }

    float depth = clamp((dot(input.world, params.u_shadowAxis[0].xyz) - params.u_shadowAxis[0].w)*params.u_shadowScale,
                        0.0, 1.0);
    float bits = floor(depth*16777215.0);
    float3 bytes = floor(bits/float3(65536.0, 256.0, 1.0));
    return float4(bytes - float3(0.0, bytes.xy*256.0), 255.0)/255.0;
}
