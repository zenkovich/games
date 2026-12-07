// Metal twin of PieceShadow.fsh: the depth along the light in 0..1, split in two channels
struct ShadowVaryings
{
    float4 position [[position]];
    float3 world;
};

struct ShadowParams
{
    float4 u_shadowAxis[1]; // xyz - direction the light goes, w - depth the map starts from
    float  u_shadowScale;   // One over the depth the map covers
};

fragment float4 fragmentShader(ShadowVaryings input [[stage_in]],
                               constant ShadowParams& params [[buffer(2)]])
{
    float depth = clamp((dot(input.world, params.u_shadowAxis[0].xyz) - params.u_shadowAxis[0].w)*params.u_shadowScale, 0.0, 1.0);
    float high = floor(depth*1024.0)/1024.0;
    return float4(high, (depth - high)*1024.0, 0.0, 1.0);
}
