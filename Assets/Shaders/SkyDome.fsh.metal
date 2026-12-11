// Metal twin of SkyDome.fsh: the sky on the dome, graded like the scene
struct SkyVaryings
{
    float4 position [[position]];
    float2 texCoords;
    float3 direction;
};

struct SkyParams
{
    float4 u_sky[8];
    float4 u_grade[6];
};

constant float kPi = 3.14159265;

static float3 skyAt(constant SkyParams& p, texture2d<float> skyTex, sampler skySampler, float heading, float elevation)
{
    float u = fract(heading/(2.0*kPi)*p.u_sky[3].x);
    float v = clamp(elevation/p.u_sky[2].w, 0.0, 1.0);
    float4 rect = p.u_sky[5];
    float3 painted = skyTex.sample(skySampler, float2(mix(rect.x, rect.z, u), mix(rect.w, rect.y, v*0.995 + 0.002))).rgb*p.u_sky[6].rgb;
    painted = mix(painted, p.u_sky[7].rgb*(0.86 + 0.28*dot(painted, float3(0.33))), p.u_sky[6].w);
    return mix(painted, p.u_sky[4].rgb*p.u_sky[6].rgb, smoothstep(0.85, 1.25, elevation/p.u_sky[2].w));
}

static float4 hillsAt(constant SkyParams& p, texture2d<float> hillsTex, sampler hillsSampler, float heading, float elevation, float wraps, float shift, float rise)
{
    float sink = p.u_sky[3].w;
    float v = (elevation + sink)/(rise + sink);
    if (v > 1.0 || v < 0.0)
        return float4(0.0);

    float u = fract(heading/(2.0*kPi)*wraps + shift);
    float4 texel = hillsTex.sample(hillsSampler, float2(u, v*0.996 + 0.002));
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

static float3 grade(constant SkyParams& p, float3 color, float2 pixel)
{
    color *= p.u_grade[0].x;

    // A film's response: the tones through a filmic curve in linear light - a deep toe, a soft shoulder - and back
    // pow(ACES(0.6*c^2.2), 1/2.2) fitted by one rational within 0.2 of 255: the powers cost a phone 2 ms a frame
    float3 c = max(color, float3(0.0));
    float3 film = clamp(c*(0.104903 + c*(0.156166 + c*1.03357))/(0.292217 + c*(-0.00631585 + c*(0.263825 + c))), 0.0, 1.0);
    float3 x = mix(clamp(color, 0.0, 1.0), film, p.u_grade[0].y);

    // Saturation, and vibrance: the dull colors gain more than the vivid ones
    float luma = dot(x, float3(0.299, 0.587, 0.114));
    float chroma = max(x.r, max(x.g, x.b)) - min(x.r, min(x.g, x.b));
    x = mix(float3(luma), x, p.u_grade[0].w*(1.0 + p.u_grade[4].w*(1.0 - clamp(chroma*2.5, 0.0, 1.0))));
    x = (x - 0.5)*p.u_grade[2].w + 0.5 + p.u_grade[1].w;
    x *= mix(p.u_grade[1].rgb, p.u_grade[2].rgb, smoothstep(0.05, 0.85, luma));
    x = mix(x, x*p.u_grade[3].rgb, p.u_grade[3].w);
    x = x*(1.0 - p.u_grade[0].z) + p.u_grade[4].rgb*p.u_grade[0].z;

    // The lens darkens the corners a little
    float2 uv = pixel*p.u_grade[5].xy - 0.5;
    x *= 1.0 - p.u_grade[5].z*smoothstep(0.3, 1.0, dot(uv, uv)*2.0);
    return clamp(x, 0.0, 1.0);
}

fragment float4 fragmentShader(SkyVaryings input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler skySampler [[sampler(0)]],
                               texture2d<float> u_hillsTex [[texture(1)]],
                               sampler hillsSampler [[sampler(1)]],
                               constant SkyParams& p [[buffer(2)]])
{
    float3 direction = normalize(input.direction);
    float heading = input.texCoords.x*2.0*kPi;
    float elevation = input.texCoords.y;

    float3 haze = p.u_sky[2].rgb;
    // The haze over the land, greener and darker than the sky's: the far field, the plains and the feet of the hills
    float3 landHaze = haze*float3(0.83, 0.94, 0.85);
    float3 color = skyAt(p, u_texture, skySampler, heading, max(elevation, 0.0));
    color = mix(color, haze, (1.0 - smoothstep(0.0, 9.0, elevation))*0.55 + (1.0 - smoothstep(0.0, 2.5, elevation))*0.35);

    float toSun = max(dot(direction, normalize(p.u_sky[1].xyz)), 0.0);
    color += float3(1.0, 0.86, 0.62)*(pow(toSun, 6.0)*0.22 + pow(toSun, 60.0)*0.35)*p.u_sky[1].w*(1.0 - p.u_sky[6].w*0.7);

    float4 far = hillsAt(p, u_hillsTex, hillsSampler, heading + 1.3, elevation, p.u_sky[3].y*1.7, 0.37, p.u_sky[3].z*0.7);
    float3 hillLight = mix(float3(1.0), p.u_sky[6].rgb, 0.5);
    color = mix(color, mix(far.rgb*hillLight, haze, 0.62), far.a);
    float4 near = hillsAt(p, u_hillsTex, hillsSampler, heading, elevation, p.u_sky[3].y, 0.0, p.u_sky[3].z);
    float feet = 1.0 - smoothstep(-p.u_sky[3].w, p.u_sky[3].z*0.45, elevation);
    float hillsHaze = mix(mix(p.u_sky[4].w, 0.7, p.u_sky[6].w), 0.62, feet);
    color = mix(color, mix(near.rgb*hillLight, mix(haze, landHaze, feet), hillsHaze), near.a);

    float below = smoothstep(0.4, -0.6, elevation);
    if (below > 0.0)
    {
        float patches = noise1(heading*18.0)*0.6 + noise1(heading*61.0 + 3.0)*0.4;
        float3 land = mix(float3(0.3, 0.46, 0.27), float3(0.42, 0.55, 0.32), patches);
        float3 farHaze = mix(haze, haze*float3(0.8, 0.93, 0.82), 0.7);
        float3 plains = mix(mix(landHaze, farHaze, smoothstep(-0.5, -6.0, elevation)), land, smoothstep(-0.5, -8.0, elevation)*0.3);
        color = mix(color, plains, below*(1.0 - near.a));
    }

    return float4(grade(p, color, input.position.xy), 1.0);
}
