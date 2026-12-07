// Metal twin of Sky.fsh: the painted sky around the camera by the direction of every pixel, the sun's glow, two rows
// of distant hills and the far plains sinking into the haze of the horizon
struct SkyParams
{
    float4 u_sky[10];
};

constant float kPi = 3.14159265;

static float3 skyAt(constant SkyParams& p, texture2d<float> sky, sampler skySampler, float heading, float elevation)
{
    float u = fract(heading/(2.0*kPi)*p.u_sky[5].x);
    float v = clamp(elevation/p.u_sky[4].w, 0.0, 1.0);
    float4 rect = p.u_sky[7];
    float3 painted = sky.sample(skySampler, float2(mix(rect.x, rect.z, u), mix(rect.w, rect.y, v*0.995 + 0.002))).rgb*p.u_sky[8].rgb;
    painted = mix(painted, p.u_sky[9].rgb*(0.86 + 0.28*dot(painted, float3(0.33))), p.u_sky[8].w);
    return mix(painted, p.u_sky[6].rgb*p.u_sky[8].rgb, smoothstep(0.85, 1.25, elevation/p.u_sky[4].w));
}

static float4 hillsAt(constant SkyParams& p, texture2d<float> hills, sampler hillsSampler, float heading, float elevation,
                      float wraps, float shift, float rise)
{
    float sink = p.u_sky[5].w;
    float v = (elevation + sink)/(rise + sink);
    if (v > 1.0 || v < 0.0)
        return float4(0.0);

    float u = fract(heading/(2.0*kPi)*wraps + shift);
    float4 texel = hills.sample(hillsSampler, float2(u, v*0.996 + 0.002));
    texel.a *= smoothstep(0.0, 0.18, v);
    return texel;
}

static float hash1(float x)
{
    return fract(sin(x*127.1)*43758.5453);
}

static float noise1(float x)
{
    float i = floor(x);
    float f = fract(x);
    return mix(hash1(i), hash1(i + 1.0), f*f*(3.0 - 2.0*f));
}

fragment float4 fragmentShader(O2RasterizerData input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler skySampler [[sampler(0)]],
                               texture2d<float> u_normalsTex [[texture(1)]],
                               sampler hillsSampler [[sampler(1)]],
                               constant SkyParams& p [[buffer(2)]])
{
    float2 ndc = input.texCoords*2.0 - 1.0;
    if (p.u_sky[0].w > 0.5)
        ndc.y = -ndc.y;

    float3 direction = normalize(p.u_sky[0].xyz + p.u_sky[1].xyz*ndc.x + p.u_sky[2].xyz*ndc.y);
    float heading = atan2(direction.x, direction.y);
    float elevation = asin(clamp(direction.z, -1.0, 1.0))*57.29578;

    float3 haze = p.u_sky[4].rgb;
    float3 color = skyAt(p, u_texture, skySampler, heading, max(elevation, 0.0));
    color = mix(color, haze, (1.0 - smoothstep(0.0, 9.0, elevation))*0.55);

    float toSun = max(dot(direction, normalize(p.u_sky[3].xyz)), 0.0);
    color += float3(1.0, 0.86, 0.62)*(pow(toSun, 6.0)*0.22 + pow(toSun, 60.0)*0.35)*p.u_sky[3].w*(1.0 - p.u_sky[8].w*0.7);

    float4 far = hillsAt(p, u_normalsTex, hillsSampler, heading + 1.3, elevation, p.u_sky[5].y*1.7, 0.37, p.u_sky[5].z*0.7);
    float3 hillLight = mix(float3(1.0), p.u_sky[8].rgb, 0.5);
    color = mix(color, mix(far.rgb*hillLight, haze, 0.62), far.a);
    float4 near = hillsAt(p, u_normalsTex, hillsSampler, heading, elevation, p.u_sky[5].y, 0.0, p.u_sky[5].z);
    float hillsHaze = mix(mix(p.u_sky[6].w, 0.7, p.u_sky[8].w), 0.9, 1.0 - smoothstep(-p.u_sky[5].w, p.u_sky[5].z*0.45, elevation));
    color = mix(color, mix(near.rgb*hillLight, haze, hillsHaze), near.a);

    float below = smoothstep(0.4, -0.6, elevation);
    if (below > 0.0)
    {
        float patches = noise1(heading*18.0)*0.6 + noise1(heading*61.0 + 3.0)*0.4;
        float3 land = mix(float3(0.3, 0.46, 0.27), float3(0.42, 0.55, 0.32), patches);
        float3 farHaze = mix(haze, haze*float3(0.8, 0.93, 0.82), 0.7);
        float3 plains = mix(farHaze, land, smoothstep(-0.5, -8.0, elevation)*0.3);
        color = mix(color, plains, below*(1.0 - near.a));
    }

    return float4(color, 1.0);
}
