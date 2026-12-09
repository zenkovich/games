// Metal twin of Tornado.fsh: the wisps of a tornado's funnel cut out of a running noise
struct TornadoVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 noise;
};

struct TornadoParams
{
    float4 u_tornado[1]; // x - how much of the noise is kept, times the vertex alpha, y - softness of their edges, z - lightning flash
};

static float tornadoHash(float3 p)
{
    p = fract(p*0.3183099 + 0.1);
    p *= 17.0;
    return fract(p.x*p.y*p.z*(p.x + p.y + p.z));
}

static float tornadoNoise(float3 x)
{
    float3 i = floor(x);
    float3 f = fract(x);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(mix(tornadoHash(i), tornadoHash(i + float3(1.0, 0.0, 0.0)), f.x),
                   mix(tornadoHash(i + float3(0.0, 1.0, 0.0)), tornadoHash(i + float3(1.0, 1.0, 0.0)), f.x), f.y),
               mix(mix(tornadoHash(i + float3(0.0, 0.0, 1.0)), tornadoHash(i + float3(1.0, 0.0, 1.0)), f.x),
                   mix(tornadoHash(i + float3(0.0, 1.0, 1.0)), tornadoHash(i + float3(1.0, 1.0, 1.0)), f.x), f.y), f.z);
}

fragment float4 fragmentShader(TornadoVaryings input [[stage_in]],
                               constant TornadoParams& p [[buffer(2)]])
{
    float3 q = input.noise;
    float n = tornadoNoise(q)*0.55 + tornadoNoise(q*2.07 + float3(7.1, 3.3, 1.7))*0.3 +
        tornadoNoise(q*4.3 + float3(2.9, 8.1, 5.3))*0.15;

    float threshold = mix(0.98, 0.0, clamp(input.color.a*p.u_tornado[0].x, 0.0, 1.0));
    float soft = p.u_tornado[0].y;
    float shape = smoothstep(threshold - soft, threshold + soft, n);
    float thick = smoothstep(threshold, threshold + 0.3, n);

    float3 tint = input.color.rgb;
    float3 light = tint + (float3(1.0) - tint)*input.texCoords.x;
    float3 color = mix(tint*0.62, light, thick);

    float lip = shape*(1.0 - smoothstep(threshold + soft, threshold + soft*5.0, n));
    color = mix(color, light, lip*0.7);

    // Thin strands along the contours of the noise, the ribbons of the wind: lit over the bands, wisps in their gaps
    float strand = abs(fract(q.z*0.9 + n*3.1) - 0.5)*2.0;
    float lines = smoothstep(0.8, 0.96, strand)*clamp(input.color.a*1.4, 0.0, 1.0);
    color = mix(color, light*1.08, lines*0.55);
    color = mix(color, float3(0.8, 0.86, 1.0), p.u_tornado[0].z*0.55);
    return float4(color, max(shape, lines*0.55)*input.texCoords.y);
}
