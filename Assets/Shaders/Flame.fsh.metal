// Metal twin of Flame.fsh: a tongue of the flamethrower's fire added over the picture
struct TornadoVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 noise;
};

struct FlameParams
{
    float4 u_flame[1]; // x - time
};

static float flameHash(float3 p)
{
    p = fract(p*0.3183099 + 0.1);
    p *= 17.0;
    return fract(p.x*p.y*p.z*(p.x + p.y + p.z));
}

static float flameNoise(float3 x)
{
    float3 i = floor(x);
    float3 f = fract(x);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(mix(flameHash(i), flameHash(i + float3(1.0, 0.0, 0.0)), f.x),
                   mix(flameHash(i + float3(0.0, 1.0, 0.0)), flameHash(i + float3(1.0, 1.0, 0.0)), f.x), f.y),
               mix(mix(flameHash(i + float3(0.0, 0.0, 1.0)), flameHash(i + float3(1.0, 0.0, 1.0)), f.x),
                   mix(flameHash(i + float3(0.0, 1.0, 1.0)), flameHash(i + float3(1.0, 1.0, 1.0)), f.x), f.y), f.z);
}

fragment float4 fragmentShader(TornadoVaryings input [[stage_in]],
                               constant FlameParams& p [[buffer(2)]])
{
    float across = input.texCoords.x;
    float along = input.texCoords.y;
    float seed = input.noise.x*37.0;
    float time = p.u_flame[0].x;

    float width = mix(0.45, 1.0, smoothstep(0.0, 0.55, along));
    float2 shape = float2(across/width, (along - 0.42)*2.0);
    float3 q = float3(across*1.7 + seed, along*2.6 - time*4.5, seed*0.37 + time*0.8);
    float n = flameNoise(q)*0.55 + flameNoise(q*2.3 + 4.1)*0.3 + flameNoise(q*5.3 + 9.7)*0.15;

    float body = 1.0 - smoothstep(0.3, 1.0, length(shape) + (n - 0.5)*0.85);
    float heat = clamp(input.color.a, 0.0, 1.0)*body*(0.75 + 0.5*n);

    float3 color = mix(float3(0.32, 0.05, 0.02), float3(1.0, 0.38, 0.06), smoothstep(0.05, 0.4, heat));
    color = mix(color, float3(1.0, 0.72, 0.26), smoothstep(0.45, 0.8, heat));
    color = mix(color, float3(1.0, 0.97, 0.82), smoothstep(0.86, 1.0, heat));

    float alpha = body*clamp(input.color.a*1.6, 0.0, 1.0)*input.noise.z;
    return float4(color, alpha);
}
