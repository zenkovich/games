// The Metal twin of TileGlow.frag (see it for the light and the corner colours' meaning): the world position comes in
// texCoords2 (TileGlow.vert.metal)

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
    float  u_pitchX;
    float  u_pitchY;
};

constant float TAU = 6.2831853;

static float TileGlowBit(float mask, float bit)
{
    return fmod(floor(mask/bit), 2.0);
}

static float TileGlowBox(float2 q, float2 lo, float2 hi, float radius)
{
    float2 d = abs(q - (lo + hi)*0.5) - (hi - lo)*0.5 + radius;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - radius;
}

static float TileGlowCorner(float2 q, float from)
{
    float2 d = float2(from) - q;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

static float TileGlowKeep(float2 s, float2 n, float joined)
{
    return joined > 0.5 ? step(dot(s, s), dot(s - n, s - n)) : 1.0;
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
    float2 q = input.color.rg - 0.5;
    float mask = floor(input.color.b*255.0 + 0.5);
    float h = params.u_plate;

    float left = TileGlowBit(mask, 1.0), right = TileGlowBit(mask, 2.0), down = TileGlowBit(mask, 4.0), up = TileGlowBit(mask, 8.0);
    float leftDown = TileGlowBit(mask, 16.0), rightDown = TileGlowBit(mask, 32.0);
    float leftUp = TileGlowBit(mask, 64.0), rightUp = TileGlowBit(mask, 128.0);
    float d = TileGlowBox(q, float2(left > 0.5 ? -4.0 : -h, down > 0.5 ? -4.0 : -h),
                          float2(right > 0.5 ? 4.0 : h, up > 0.5 ? 4.0 : h), params.u_radius);
    float knot = h - 0.02;
    if (leftDown > 0.5)
        d = min(d, TileGlowCorner(-q, knot));
    if (rightDown > 0.5)
        d = min(d, TileGlowCorner(float2(q.x, -q.y), knot));
    if (leftUp > 0.5)
        d = min(d, TileGlowCorner(float2(-q.x, q.y), knot));
    if (rightUp > 0.5)
        d = min(d, TileGlowCorner(q, knot));

    float mine = 1.0;
    if (mask > 0.5)
    {
        float2 s = q/max(float2(params.u_pitchX, params.u_pitchY), 0.01);
        mine = TileGlowKeep(s, float2(-1.0, 0.0), left)*TileGlowKeep(s, float2(1.0, 0.0), right)*
               TileGlowKeep(s, float2(0.0, -1.0), down)*TileGlowKeep(s, float2(0.0, 1.0), up)*
               TileGlowKeep(s, float2(-1.0, -1.0), leftDown)*TileGlowKeep(s, float2(1.0, -1.0), rightDown)*
               TileGlowKeep(s, float2(-1.0, 1.0), leftUp)*TileGlowKeep(s, float2(1.0, 1.0), rightUp);
    }

    float margin = 0.5 - h;
    float wave = dot(input.texCoords2, float2(0.0021, 0.0013));
    float t = params.u_time*params.u_speed;

    float3 color = params.u_color1.rgb;
    if (params.u_mode > 1.5)
        color = mix(TileGlowHue(t*0.2 + dot(input.texCoords2, float2(0.0016, -0.001))), float3(1.0), 0.3);
    else if (params.u_mode > 0.5)
        color = mix(params.u_color1.rgb, params.u_color2.rgb, 0.5 + 0.5*sin((t*0.5 - wave*2.0)*TAU));

    float breath = 1.0 - params.u_pulse*(0.5 + 0.5*sin(t*0.5*TAU));

    float outside = step(0.0, d);
    float halo = outside*exp(-d/max(params.u_halo, 0.001))*(1.0 - smoothstep(margin*0.55, margin, d));
    float rim = (1.0 - outside)*smoothstep(-0.07, 0.0, d)*params.u_rim;
    float face = (1.0 - outside)*params.u_face;

    float band = fract(dot(input.texCoords2, float2(0.0015, 0.0015)) - t*0.2);
    float glint = (1.0 - outside)*params.u_glint*smoothstep(0.04, 0.0, abs(band - 0.5));

    float alpha = ((halo + rim)*breath + face + glint)*params.u_intensity*mine;
    float3 rgb = mix(color, float3(1.0), clamp(glint*0.8, 0.0, 1.0));
    return float4(rgb, clamp(alpha, 0.0, 1.0)*input.color.a);
}
