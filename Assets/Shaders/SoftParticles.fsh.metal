// Metal twin of SoftParticles.fsh. The position of a fragment counts from the top left corner of the target,
// the way the G-buffer is read in Metal
struct ParticleVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 world;
};

struct ParticleParams
{
    float4 u_soft[3]; // [0] xyz - camera position, w - softness; [1] xy - one over the frame size in pixels,
                      // z - read the G-buffer upside down, w - brightness; [2] x - near fade, y - debug view,
                      // z - depth bias towards the camera
};

fragment float4 fragmentShader(ParticleVaryings input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               texture2d<float> u_positionsTex [[texture(1)]],
                               sampler positionsSampler [[sampler(1)]],
                               constant ParticleParams& params [[buffer(2)]])
{
    float4 color = u_texture.sample(textureSampler, input.texCoords)*input.color;

    float2 uv = input.position.xy*params.u_soft[1].xy;
    if (params.u_soft[1].z > 0.5)
        uv.y = 1.0 - uv.y;

    float own = length(input.world - params.u_soft[0].xyz);
    float fade = 1.0;
    float4 scene = u_positionsTex.sample(positionsSampler, uv);
    if (scene.a > 0.5)
        fade = clamp((length(scene.xyz - params.u_soft[0].xyz) - own + params.u_soft[2].z)/max(params.u_soft[0].w, 1.0), 0.0, 1.0);

    fade *= clamp((own - params.u_soft[2].x*0.5)/max(params.u_soft[2].x*0.5, 1.0), 0.0, 1.0);

    if (params.u_soft[2].y > 0.5)
        return float4(1.0 - fade, fade, 0.0, color.a > 0.02 ? 0.8 : 0.0);

    return float4(color.rgb*params.u_soft[1].w, color.a*fade);
}
