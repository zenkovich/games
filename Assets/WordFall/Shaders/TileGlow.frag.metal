// The Metal twin of TileGlow.frag: the world position comes in texCoords2 (TileGlow.vert.metal)

struct O2TileGlowParams
{
    float  u_time;
    float4 u_color1;
    float4 u_color2;
    float  u_mode;
    float  u_intensity;
    float  u_halo;
    float  u_rim;
    float  u_face;
    float  u_glint;
    float  u_pulse;
    float  u_speed;
    float  u_plate;
    float  u_radius;
};

constant float TAU = 6.2831853;

static float TileGlowRoundBox(float2 p, float halfSize, float radius)
{
    float2 q = abs(p) - float2(halfSize - radius);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
}

static float3 TileGlowHue(float h)
{
    return clamp(abs(fract(h + float3(1.0, 2.0/3.0, 1.0/3.0))*6.0 - 3.0) - 1.0, 0.0, 1.0);
}

fragment float4 fragmentShader(O2RasterizerData input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               constant O2TileGlowParams& params [[buffer(2)]])
{
    float2 p = input.texCoords - 0.5;
    float d = TileGlowRoundBox(p, params.u_plate, params.u_radius);
    float margin = 0.5 - params.u_plate;
    float wave = dot(input.texCoords2, float2(0.0021, 0.0013));
    float t = params.u_time*params.u_speed;

    float3 color = params.u_color1.rgb;
    if (params.u_mode > 1.5)
        color = mix(TileGlowHue(t*0.2 - wave + (p.x - p.y)*0.6), float3(1.0), 0.3);
    else if (params.u_mode > 0.5)
        color = mix(params.u_color1.rgb, params.u_color2.rgb, 0.5 + 0.5*sin((t*0.5 - wave*2.0)*TAU));

    float breath = 1.0 - params.u_pulse*(0.5 + 0.5*sin(t*0.5*TAU));

    float outside = step(0.0, d);
    float halo = outside*exp(-d/max(params.u_halo, 0.001))*(1.0 - smoothstep(margin*0.55, margin, d));
    float rim = (1.0 - outside)*smoothstep(-0.07, 0.0, d)*params.u_rim;
    float face = (1.0 - outside)*params.u_face;

    float glintAt = fract(t*0.2 + wave)*3.0 - 1.5;
    float glint = (1.0 - outside)*params.u_glint*smoothstep(0.09, 0.0, abs(p.x + p.y - glintAt));

    float alpha = ((halo + rim)*breath + face + glint)*params.u_intensity;
    float3 rgb = mix(color, float3(1.0), clamp(glint*0.8, 0.0, 1.0));
    return float4(rgb, clamp(alpha, 0.0, 1.0))*input.color;
}
