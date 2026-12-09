// Metal twin of Flame.fsh: the flamethrower's jet - tube shells around the way of the fuel cut by a riding noise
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
    float time = p.u_flame[0].x;
    float shell = input.color.r;
    float facing = input.color.g;
    float heat = clamp(input.color.a, 0.0, 1.0);
    float along = input.texCoords.y;

    float3 q = input.noise + float3(time*0.35, -time*0.25, time*2.4);
    float n = flameNoise(q)*0.55 + flameNoise(q*2.13 + float3(4.1, 1.7, 7.3))*0.3 +
              flameNoise(q*4.7 + float3(9.7, 3.1, 2.3))*0.15;

    float threshold = mix(mix(0.22, 0.5, shell), mix(0.6, 0.8, shell), 1.0 - heat);
    float density = smoothstep(threshold - 0.1, threshold + 0.12, n);

    float edge = smoothstep(0.0, 0.55, facing);
    float ends = smoothstep(0.0, 0.08, along)*(1.0 - smoothstep(0.72, 1.0, along + (n - 0.5)*0.35));
    float temperature = clamp(heat*(1.02 - shell*0.45)*(0.6 + 0.6*density) + (n - 0.5)*0.2, 0.0, 1.0);

    float3 color = mix(float3(0.42, 0.06, 0.02), float3(1.0, 0.36, 0.05), smoothstep(0.1, 0.42, temperature));
    color = mix(color, float3(1.0, 0.7, 0.22), smoothstep(0.45, 0.75, temperature));
    color = mix(color, float3(1.0, 0.95, 0.78), smoothstep(0.82, 1.0, temperature));

    float strength = mix(0.55, 0.42, shell);
    return float4(color, density*edge*ends*strength*clamp(heat*1.5, 0.0, 1.0));
}
