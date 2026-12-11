// Metal twin of PieceShadow.fsh: the depth along the light in 0..1, packed in three bytes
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
    float bits = floor(depth*16777215.0);
    float3 bytes = floor(bits/float3(65536.0, 256.0, 1.0));
    return float4(bytes - float3(0.0, bytes.xy*256.0), 255.0)/255.0;
}
