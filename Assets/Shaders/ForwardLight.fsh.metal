// Metal twin of ForwardLight.fsh, the forward lighting of the world included by its surface shaders. The parameters of
// a shader go in one struct: it starts with FORWARD_LIGHT_PARAMS, and the functions take it as a template argument

#define FORWARD_LIGHT_PARAMS \
    float4 u_sun[2]; \
    float4 u_skyLight[2]; \
    float4 u_shadowVP[4]; \
    float4 u_shadow[3]; \
    float4 u_view[2]; \
    float4 u_aim[3]; \
    float4 u_misc[2]; \
    float4 u_glow[12]; \
    float4 u_extra[3]; \
    float4 u_look[2]; \
    float4 u_scorch[12]; \
    float4 u_grade[6];

static float hash(float2 p)
{
    return fract(sin(dot(p, float2(127.1, 311.7)))*43758.5453);
}

static float noise(float2 p)
{
    float2 i = floor(p);
    float2 f = fract(p);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(hash(i), hash(i + float2(1.0, 0.0)), f.x), mix(hash(i + float2(0.0, 1.0)), hash(i + float2(1.0, 1.0)), f.x), f.y);
}

template<typename P>
static float2 shadowUV(constant P& p, float3 position)
{
    float4x4 vp = float4x4(p.u_shadowVP[0], p.u_shadowVP[1], p.u_shadowVP[2], p.u_shadowVP[3]);
    float4 clip = vp*float4(position, 1.0);
    float2 ndc = clip.xy/clip.w;
    return float2(ndc.x*0.5 + 0.5, p.u_shadow[2].z > 0.5 ? 0.5 + ndc.y*0.5 : 0.5 - ndc.y*0.5);
}

static float readDepth(texture2d<float> shadowMap, sampler shadowSampler, float2 uv)
{
    float3 bytes = floor(shadowMap.sample(shadowSampler, uv).rgb*255.0 + 0.5);
    return dot(bytes, float3(65536.0, 256.0, 1.0))/16777215.0;
}

template<typename P>
static float sunShare(constant P& p, texture2d<float> shadowMap, sampler shadowSampler, float3 position, float3 normal,
                      float facing, float2 pixel)
{
    if (p.u_shadow[2].x < 0.5)
        return 1.0;

    float3 shifted = position + normal*p.u_shadow[1].z*(1.5 - facing);
    float2 uv = shadowUV(p, shifted);
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0)
        return 1.0;

    float depth = (dot(shifted, p.u_shadow[0].xyz) - p.u_shadow[0].w)*p.u_shadow[1].x - p.u_shadow[1].y;
    if (depth > 0.995)
        return 1.0;

    float looks = clamp(p.u_shadow[2].w, 1.0, 12.0);
    float turn = (looks < 6.0 ? 0.4 : hash(pixel)*6.2831853) + (looks - 1.0)*2.3999632;
    float2 dir = float2(cos(turn), sin(turn));
    float lit = 0.0;
    float taken = 0.0;
    for (int i = 0; i < 12; i++)
    {
        if (taken >= looks || (taken == 4.0 && looks > 4.0 && (lit == 0.0 || lit == 4.0)))
            break;

        float reach = sqrt((looks - taken - 0.5)/looks)*p.u_shadow[1].w;
        lit += depth > readDepth(shadowMap, shadowSampler, uv + dir*reach) ? 0.0 : 1.0;
        taken += 1.0;
        dir = float2(dir.x*-0.7373688 + dir.y*0.6754903, dir.x*-0.6754903 - dir.y*0.7373688);
    }

    return lit/taken;
}

template<typename P>
static float3 glows(constant P& p, float3 position, float3 normal)
{
    float time = p.u_misc[0].x;
    float3 sum = float3(0.0);
    for (int i = 0; i < 4; i++)
    {
        float4 place = p.u_glow[i*3];
        if (place.w <= 0.0)
            continue;

        // Out of its reach the square root is not taken
        float3 toLight = place.xyz - position;
        float square = dot(toLight, toLight);
        if (square >= place.w*place.w)
            continue;

        float4 color = p.u_glow[i*3 + 1];
        float4 moment = p.u_glow[i*3 + 2];
        float distance = sqrt(square);
        float fade = 1.0 - distance/place.w;

        float strength = moment.x < 0.0 ? 0.75 + 0.25*noise(float2(time*9.0 + float(i)*7.3, float(i))) :
            pow(clamp(1.0 - (time - moment.x)/moment.y, 0.0, 1.0), 1.6);
        float facing = clamp(dot(normal, toLight/max(distance, 1.0))*0.8 + 0.2, 0.0, 1.0);
        sum += color.rgb*fade*fade*facing*strength;
    }

    return sum;
}

template<typename P>
static float scorched(constant P& p, float3 position, float3 normal)
{
    float burnt = 0.0;
    float up = smoothstep(0.35, 0.75, normal.z);
    if (up <= 0.0)
        return 0.0;

    for (int i = 0; i < 6; i++)
    {
        float4 place = p.u_scorch[i*2];
        float4 look = p.u_scorch[i*2 + 1];
        if (place.w <= 0.0 || look.x <= 0.0)
            continue;

        float3 delta = position - place.xyz;
        float r = length(delta.xy)/place.w;
        if (r > 1.4 || abs(delta.z) > place.w*0.7)
            continue;

        float2 q = delta.xy/place.w;
        float edge = noise(q*3.0 + look.y)*0.5 + noise(q*7.0 - look.y)*0.25;
        float blot = 1.0 - smoothstep(0.35, 0.95, r + (edge - 0.37)*0.7);
        float streaks = 0.6 + 0.4*noise(float2(atan2(q.y, q.x)*4.0 + look.y, r*2.0));
        burnt = max(burnt, blot*mix(1.0, streaks, smoothstep(0.2, 0.7, r))*look.x);
    }

    return burnt*up;
}

template<typename P>
static float cloudShade(constant P& p, float3 position)
{
    if (p.u_look[0].x <= 0.0)
        return 1.0;

    float2 q = (position.xy - p.u_look[0].zw*p.u_misc[0].x)*p.u_look[0].y;
    float cover = noise(q)*0.65 + noise(q*2.3 + 7.1)*0.35;
    return 1.0 - smoothstep(0.48, 0.72, cover)*p.u_look[0].x;
}

template<typename P>
static float aimMark(constant P& p, float3 position)
{
    if (p.u_aim[2].w <= 0.0)
        return 0.0;

    float3 direction = p.u_aim[1].xyz;
    float3 delta = position - p.u_aim[0].xyz;
    float along = dot(delta, direction);
    float soak = 1.0 - smoothstep(0.5, 1.0, abs(along)/p.u_aim[1].w);
    if (soak <= 0.0)
        return 0.0;

    float3 across = delta - direction*along;
    float r = length(across)/p.u_aim[0].w;
    if (r > 1.1)
        return 0.0;

    float ring = smoothstep(0.83, 0.88, r)*(1.0 - smoothstep(0.96, 1.01, r));
    float fill = (1.0 - smoothstep(0.84, 0.9, r))*p.u_misc[1].y;
    return max(ring, fill)*soak*p.u_aim[2].w;
}

template<typename P>
static float3 grade(constant P& p, float3 color, float2 pixel)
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

// How much of a point the fog of the distance and the horizon hide
template<typename P>
static float fogShare(constant P& p, float3 position)
{
    float distance = length(p.u_view[0].xyz - position);
    float fog = clamp((distance - p.u_view[0].w)/max(p.u_view[1].w - p.u_view[0].w, 1.0), 0.0, 1.0)*p.u_misc[1].x;
    return max(fog, smoothstep(p.u_look[1].z, p.u_look[1].w, distance));
}

template<typename P>
static float3 finishFogged(constant P& p, float3 color, float3 position, float3 normal, float2 pixel, float fog)
{
    // The haze greens the ground to the horizon, where the land haze of the sky's plains and hills takes it
    float3 haze = mix(p.u_view[1].rgb, p.u_view[1].rgb*float3(0.8, 0.93, 0.82), smoothstep(0.5, 0.95, normal.z)*0.85);
    color = mix(color, haze, fog);
    return mix(grade(p, color, pixel), p.u_aim[2].rgb, aimMark(p, position));
}

template<typename P>
static float3 finish(constant P& p, float3 color, float3 position, float3 normal, float2 pixel)
{
    return finishFogged(p, color, position, normal, pixel, fogShare(p, position));
}

template<typename P>
static float3 litSurface(constant P& p, texture2d<float> shadowMap, sampler shadowSampler, float3 base, float3 normal,
                         float3 position, float ember, float glint, bool water, float2 pixel)
{
    // The light does not show through the full haze of the distance
    float fog = fogShare(p, position);
    if (fog >= 0.999)
        return finishFogged(p, base, position, normal, pixel, fog);

    float3 toCamera = normalize(p.u_view[0].xyz - position);
    bool grassy = base.g > base.r*1.05 && base.g > base.b*1.1;
    if (p.u_misc[0].z > 0.0 && normal.z > 0.75 && grassy && !water)
    {
        float patches = noise(position.xy/p.u_misc[0].w)*0.65 + noise(position.xy/(p.u_misc[0].w*0.3))*0.35;
        base *= 1.0 + (patches - 0.5)*2.0*p.u_misc[0].z;
    }

    if (!water)
    {
        float burnt = scorched(p, position, normal);
        base = mix(base, base*float3(0.2, 0.18, 0.16) + float3(0.025, 0.02, 0.015), burnt);
    }

    float facing = dot(normal, p.u_sun[0].xyz);
    float diffuse = clamp((facing + p.u_sun[0].w)/(1.0 + p.u_sun[0].w), 0.0, 1.0);
    float sun = sunShare(p, shadowMap, shadowSampler, position, normal, clamp(facing, 0.0, 1.0), pixel);
    float shadow = mix(1.0, sun, p.u_shadow[2].y)*cloudShade(p, position);

    float3 sky = mix(p.u_skyLight[1].rgb, p.u_skyLight[0].rgb, normal.z*0.5 + 0.5);
    float rim = pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 3.0)*p.u_skyLight[1].w;

    float3 light = sky*(0.8 + 0.2*sun) + p.u_sun[1].rgb*diffuse*shadow + p.u_skyLight[0].rgb*rim + glows(p, position, normal);
    float3 color = base*light + p.u_sun[1].rgb*glint*shadow;

    if (!grassy && !water)
    {
        float3 halfway = normalize(p.u_sun[0].xyz + toCamera);
        color += p.u_sun[1].rgb*pow(clamp(dot(normal, halfway), 0.0, 1.0), 24.0)*p.u_look[1].x*shadow;
    }

    color += mix(float3(0.75, 0.08, 0.0), float3(1.0, 0.62, 0.16), smoothstep(0.25, 0.9, ember))*ember*2.6;
    return finishFogged(p, color, position, normal, pixel, fog);
}
