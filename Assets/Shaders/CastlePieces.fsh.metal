// Metal twin of CastlePieces.fsh: the char and the glowing coal of burning wood, the glow kept as the length of
// the normal
struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct SurfaceOut
{
    float4 albedo [[color(0)]];
    float4 normal [[color(1)]];
    float4 position [[color(2)]];
};

struct PieceParams
{
    float4 u_burn[2]; // [0] x - time, y - left of the strip, z - width of a tile, w - the char tile;
                      // [1] x - bottom of the strip, y - its height, z - glow strength
};

static float hash(float2 p)
{
    return fract(sin(dot(p, float2(127.1, 311.7)))*43758.5453);
}

static float2 coal(float2 p)
{
    float2 cell = floor(p);
    float2 inside = fract(p);
    float best = 8.0;
    float id = 0.0;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            float2 offset = float2(float(x), float(y));
            float2 center = offset + 0.15 + 0.7*float2(hash(cell + offset), hash(cell + offset + 17.3)) - inside;
            float distance = dot(center, center);
            if (distance < best)
            {
                best = distance;
                id = hash(cell + offset + 41.7);
            }
        }
    }

    return float2(sqrt(best), id);
}

fragment SurfaceOut fragmentShader(SurfaceVaryings input [[stage_in]],
                                   texture2d<float> u_texture [[texture(0)]],
                                   sampler textureSampler [[sampler(0)]],
                                   constant PieceParams& params [[buffer(2)]])
{
    float3 albedo = input.color.rgb*u_texture.sample(textureSampler, input.texCoords).rgb;
    float burnt = clamp((1.0 - input.color.a)*1.275, 0.0, 1.0);
    float glow = 0.0;

    if (burnt > 0.003)
    {
        float strip = (input.texCoords.x - params.u_burn[0].y)/params.u_burn[0].z;
        float tile = floor(strip);
        float2 local = float2(strip - tile, (input.texCoords.y - params.u_burn[1].x)/params.u_burn[1].y);
        float3 charred = u_texture.sample(textureSampler, float2(input.texCoords.x + (params.u_burn[0].w - tile)*params.u_burn[0].z,
                                                                 input.texCoords.y)).rgb;
        float charLuma = dot(charred, float3(0.299, 0.587, 0.114));
        float2 cells = coal(local*5.0);

        float patches = cells.y*0.3 + hash(floor(local*float2(3.0, 2.0)) + tile)*0.2;
        float charAmount = smoothstep(0.0, 0.2, burnt*1.7 - 0.22 - patches);
        float3 scorched = albedo*mix(float3(1.0), float3(0.52, 0.34, 0.22), smoothstep(0.0, 0.35, burnt));
        float3 color = mix(scorched, charred*0.9, charAmount);

        float ash = smoothstep(0.72, 1.0, burnt);
        color = mix(color, float3(0.44, 0.42, 0.4)*(0.6 + charLuma*2.0), ash*0.7);

        float time = params.u_burn[0].x;
        float wave = sin(input.world.x*0.013 + sin(input.world.y*0.011)*2.0) + sin(input.world.z*0.017 + input.world.y*0.006);
        float crack = smoothstep(0.12, 0.06, charLuma);
        float hot = smoothstep(0.6, 0.95, cells.y)*smoothstep(0.55, 0.12, cells.x);
        float breathe = 0.5 + 0.5*sin(time*2.1 + wave*2.5 + cells.y*2.0);
        float flicker = 0.65 + 0.35*sin(time*7.3 + cells.y*19.0 + local.x*9.0);
        float heat = smoothstep(0.22, 0.5, burnt)*(1.0 - 0.75*smoothstep(0.82, 1.0, burnt));
        glow = heat*charAmount*(crack*(0.25 + 0.6*breathe) + hot*flicker*(0.4 + 0.4*breathe))*params.u_burn[1].z;
        albedo = color;
    }

    SurfaceOut output;
    output.albedo = float4(albedo, 1.0);
    output.normal = float4(normalize(input.normal)*(1.0 + clamp(glow, 0.0, 1.0)*8.0), 1.0);
    output.position = float4(input.world, 1.0);
    return output;
}
