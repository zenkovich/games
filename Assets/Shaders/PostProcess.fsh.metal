// Metal twin of PostProcess.fsh: the hot parts, the blur of the glow and the grading with the rings of explosions
struct PostParams
{
    float4 u_post[3];
    float4 u_tint[2];
    float4 u_shock[2];
};

constant float3 kLuma = float3(0.299, 0.587, 0.114);

static float heat(float3 c)
{
    float luma = dot(c, kLuma);
    float warm = max(c.r - c.b*0.85, 0.0)*luma*2.2;
    float white = max(luma - 0.94, 0.0)*5.0;
    return warm + white;
}

fragment float4 fragmentShader(O2RasterizerData input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               texture2d<float> u_normalsTex [[texture(1)]],
                               sampler glowSampler [[sampler(1)]],
                               constant PostParams& p [[buffer(2)]])
{
    int stage = int(p.u_post[0].z + 0.5);
    float2 texel = p.u_post[0].xy;
    float2 uv0 = input.texCoords;

    if (stage == 0)
    {
        float3 sum = float3(0.0);
        sum += u_texture.sample(textureSampler, uv0 + texel*float2(-0.75, -0.75)).rgb;
        sum += u_texture.sample(textureSampler, uv0 + texel*float2(0.75, -0.75)).rgb;
        sum += u_texture.sample(textureSampler, uv0 + texel*float2(-0.75, 0.75)).rgb;
        sum += u_texture.sample(textureSampler, uv0 + texel*float2(0.75, 0.75)).rgb;
        float3 color = sum*0.25;
        float glow = smoothstep(p.u_post[1].x, p.u_post[1].x + p.u_post[1].y, heat(color));
        return float4(color*glow, 1.0);
    }

    if (stage == 1 || stage == 2)
    {
        float2 direction = stage == 1 ? float2(texel.x, 0.0) : float2(0.0, texel.y);
        float3 sum = u_texture.sample(textureSampler, uv0).rgb*0.2270270;
        sum += u_texture.sample(textureSampler, uv0 + direction*1.3846154).rgb*0.3162162;
        sum += u_texture.sample(textureSampler, uv0 - direction*1.3846154).rgb*0.3162162;
        sum += u_texture.sample(textureSampler, uv0 + direction*3.2307692).rgb*0.0702703;
        sum += u_texture.sample(textureSampler, uv0 - direction*3.2307692).rgb*0.0702703;
        return float4(sum, 1.0);
    }

    float2 pixel = uv0/texel;
    float2 shift = float2(0.0);
    float edge = 0.0;
    for (int i = 0; i < 2; i++)
    {
        float4 wave = p.u_shock[i];
        if (wave.w <= 0.0)
            continue;

        float2 away = pixel - wave.xy;
        float distance = length(away);
        float band = wave.z*0.22 + 6.0;
        float x = (distance - wave.z)/band;
        float bell = exp(-x*x);
        shift -= away/max(distance, 1.0)*wave.w*x*bell*2.0;
        edge += bell*wave.w*0.004;
    }

    float2 uv = uv0 + shift*texel;
    float3 scene = u_texture.sample(textureSampler, uv).rgb*(1.0 + edge);
    float3 glow = u_normalsTex.sample(glowSampler, uv).rgb*p.u_tint[1].rgb;
    if (p.u_post[0].w < 0.0)
        return float4(glow*-p.u_post[0].w, 1.0);

    float3 color = scene + glow*p.u_post[0].w;
    float luma = dot(color, kLuma);
    color = mix(float3(luma), color, p.u_post[1].z);
    color = (color - 0.5)*p.u_post[1].w + 0.5 + p.u_post[2].w;
    color *= mix(p.u_post[2].rgb, p.u_tint[0].rgb, smoothstep(0.1, 0.9, luma));
    return float4(clamp(color, 0.0, 1.0), 1.0);
}
