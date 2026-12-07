// Metal twin of SoftLighting.fsh: the sun with soft shadows, light of the sky and of the ground, the rim, haze,
// the lights of explosions and fires, glowing coal, the water and the aim mark. Textures and uniforms follow the
// engine's deferred lighting material it is swapped into
struct LightingParams
{
    float4 u_sun[2];
    float4 u_skyLight[2];
    float4 u_shadowVP[4];
    float4 u_shadow[3];
    float4 u_view[2];
    float4 u_aim[3];
    float4 u_misc[2];
    float4 u_glow[12];
    float4 u_extra[3];
    float4 u_look[2];
    float4 u_scorch[12];
};

struct GBuffer
{
    texture2d<float> albedo;
    texture2d<float> normals;
    texture2d<float> positions;
    texture2d<float> shadowMap;
    sampler albedoSampler;
    sampler normalsSampler;
    sampler positionsSampler;
    sampler shadowSampler;
};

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

static float2 shadowUV(constant LightingParams& p, float3 position)
{
    float4x4 vp = float4x4(p.u_shadowVP[0], p.u_shadowVP[1], p.u_shadowVP[2], p.u_shadowVP[3]);
    float4 clip = vp*float4(position, 1.0);
    float2 ndc = clip.xy/clip.w;
    return float2(ndc.x*0.5 + 0.5, p.u_shadow[2].z > 0.5 ? 0.5 + ndc.y*0.5 : 0.5 - ndc.y*0.5);
}

static float readDepth(thread const GBuffer& g, float2 uv)
{
    float4 texel = g.shadowMap.sample(g.shadowSampler, uv);
    return texel.r + texel.g/1024.0;
}

static float sunShare(constant LightingParams& p, thread const GBuffer& g, float3 position, float3 normal, float facing, float2 pixel)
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

    // From the outer ring in: where its four looks agree the point is clear of a shadow's edge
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
        lit += depth > readDepth(g, uv + dir*reach) ? 0.0 : 1.0;
        taken += 1.0;
        dir = float2(dir.x*-0.7373688 + dir.y*0.6754903, dir.x*-0.6754903 - dir.y*0.7373688);
    }

    return lit/taken;
}

static float openness(constant LightingParams& p, thread const GBuffer& g, float2 uv, float3 position, float3 normal,
                      float distance, float2 pixel)
{
    if (p.u_extra[0].z <= 0.0)
        return 1.0;

    float pixels = clamp(p.u_extra[1].w*p.u_extra[1].z/max(distance, 1.0), 3.0, 40.0);
    float2 cell = fmod(floor(pixel), 2.0);
    float turn = (cell.x*2.0 + cell.y)*0.3926991;
    float2 dir = float2(cos(turn), sin(turn));
    float closed = 0.0;
    for (int i = 0; i < 6; i++)
    {
        float reach = pixels*(0.4 + 0.12*float(i));
        float2 at = uv + dir*reach*p.u_extra[1].xy;
        dir = float2(dir.x*0.5 - dir.y*0.8660254, dir.x*0.8660254 + dir.y*0.5);

        // Where nothing was drawn the positions keep alpha 0
        float4 other = g.positions.sample(g.positionsSampler, at);
        if (other.a < 0.5)
            continue;

        float3 toOther = other.xyz - position;
        float length2 = dot(toOther, toOther);
        float along = dot(normal, toOther)/sqrt(length2 + 0.01);
        float near = 1.0 - smoothstep(p.u_extra[1].w*0.4, p.u_extra[1].w*1.6, sqrt(length2));
        closed += max(along - 0.12, 0.0)*near;
    }

    return clamp(1.0 - closed/6.0*p.u_extra[0].z*2.2, 0.0, 1.0);
}

static float3 glows(constant LightingParams& p, float3 position, float3 normal)
{
    float time = p.u_misc[0].x;
    float3 sum = float3(0.0);
    for (int i = 0; i < 4; i++)
    {
        float4 place = p.u_glow[i*3];
        float4 color = p.u_glow[i*3 + 1];
        float4 moment = p.u_glow[i*3 + 2];
        float3 toLight = place.xyz - position;
        float distance = length(toLight);
        float fade = 1.0 - clamp(distance/place.w, 0.0, 1.0);
        if (fade <= 0.0)
            continue;

        float strength = moment.x < 0.0 ? 0.75 + 0.25*noise(float2(time*9.0 + float(i)*7.3, float(i))) :
            pow(clamp(1.0 - (time - moment.x)/moment.y, 0.0, 1.0), 1.6);
        float facing = clamp(dot(normal, toLight/max(distance, 1.0))*0.8 + 0.2, 0.0, 1.0);
        sum += color.rgb*fade*fade*facing*strength;
    }

    return sum;
}

// How burnt the point is by the scorches of the explosions
static float scorched(constant LightingParams& p, float3 position, float3 normal)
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

static float cloudShade(constant LightingParams& p, float3 position)
{
    if (p.u_look[0].x <= 0.0)
        return 1.0;

    float2 q = (position.xy - p.u_look[0].zw*p.u_misc[0].x)*p.u_look[0].y;
    float cover = noise(q)*0.65 + noise(q*2.3 + 7.1)*0.35;
    return 1.0 - smoothstep(0.48, 0.72, cover)*p.u_look[0].x;
}

static float aimMark(constant LightingParams& p, float3 position)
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

    float3 side = normalize(abs(direction.z) < 0.95 ? cross(direction, float3(0.0, 0.0, 1.0)) : cross(direction, float3(1.0, 0.0, 0.0)));
    float3 up = cross(side, direction);
    float time = p.u_misc[0].x;
    float angle = atan2(dot(across, up), dot(across, side)) + time*p.u_misc[1].y;

    float ring = smoothstep(0.83, 0.88, r)*(1.0 - smoothstep(0.96, 1.01, r));
    float ticks = smoothstep(0.5, 0.55, r)*(1.0 - smoothstep(0.72, 0.77, r))*smoothstep(0.86, 0.94, cos(angle*4.0));
    float wave = fract(time*p.u_misc[1].z);
    float pulse = (1.0 - smoothstep(0.0, 0.05, abs(r - wave*0.85)))*(1.0 - wave);
    float center = 1.0 - smoothstep(0.09, 0.14, r);
    float fill = (1.0 - smoothstep(0.9, 0.98, r))*0.16;

    return clamp(max(max(ring, ticks), max(max(pulse, center), fill)), 0.0, 1.0)*soak*p.u_aim[2].w;
}

fragment float4 fragmentShader(O2RasterizerData input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler albedoSampler [[sampler(0)]],
                               texture2d<float> u_normalsTex [[texture(1)]],
                               sampler normalsSampler [[sampler(1)]],
                               texture2d<float> u_positionsTex [[texture(2)]],
                               sampler positionsSampler [[sampler(2)]],
                               texture2d<float> u_shadowMap [[texture(3)]],
                               sampler shadowMapSampler [[sampler(3)]],
                               constant LightingParams& p [[buffer(2)]])
{
    GBuffer g = { u_texture, u_normalsTex, u_positionsTex, u_shadowMap, albedoSampler, normalsSampler, positionsSampler,
                  shadowMapSampler };
    float2 uv = input.texCoords;
    float2 pixel = input.position.xy;

    float4 albedo = u_texture.sample(albedoSampler, uv);
    float4 normalSample = u_normalsTex.sample(normalsSampler, uv);
    if (normalSample.a < 0.5)
        return float4(0.0);

    float normalLength = length(normalSample.xyz);
    float3 normal = normalSample.xyz/max(normalLength, 0.0001);
    float ember = clamp((normalLength - 1.0)*0.125, 0.0, 1.0);
    float3 position = u_positionsTex.sample(positionsSampler, uv).xyz;
    float3 base = albedo.rgb;
    float time = p.u_misc[0].x;
    float3 toCamera = normalize(p.u_view[0].xyz - position);

    bool grassy = albedo.g > albedo.r*1.05 && albedo.g > albedo.b*1.1;
    if (p.u_misc[0].z > 0.0 && normal.z > 0.75 && grassy)
    {
        float patches = noise(position.xy/p.u_misc[0].w)*0.65 + noise(position.xy/(p.u_misc[0].w*0.3))*0.35;
        base *= 1.0 + (patches - 0.5)*2.0*p.u_misc[0].z;
    }

    // The G-buffer is read smoothly: on the edge between two faces the normals of both blend into a shorter one, so the
    // water is the short normal that looks up and lies at the level of the water
    bool water = p.u_extra[0].y > 0.5 && normalLength < 0.88 && normal.z > 0.9 && abs(position.z - p.u_extra[0].x) < 8.0;
    float glint = 0.0;
    float distance = length(p.u_view[0].xyz - position);
    if (water)
    {
        float shallow = clamp((normalLength - 0.25)/0.5, 0.0, 1.0);
        float2 flow = normal.xy*3.0;
        float2 q = position.xy/p.u_extra[0].w;
        float2 drift = flow*time*0.3;
        float swell = noise(q*0.4 + drift*0.5 + float2(time*0.05, time*0.035));
        float a = noise(q + drift + float2(time*0.21, time*0.13));
        float b = noise(q*2.3 + drift*1.7 - float2(time*0.17, -time*0.19));
        float2 tilt = float2((swell - 0.5)*0.12 + (a - 0.5)*0.14 + (b - 0.5)*0.08, (a - 0.5)*0.1 + (b - 0.5)*0.12 - (swell - 0.5)*0.06);
        float far = smoothstep(2500.0, 9000.0, distance);
        float edge = smoothstep(0.86, 1.0, shallow);
        tilt *= (1.0 - 0.7*far)*(1.0 - 0.6*shallow);
        normal = normalize(float3(tilt, 1.0));

        // The fresnel of the still surface, the ripples only stir it: they do not blink white at a glancing look
        float still = 0.04 + 0.96*pow(1.0 - clamp(toCamera.z, 0.0, 1.0), 5.0);
        float stirred = 0.04 + 0.96*pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 5.0);
        float fresnel = mix(still, stirred, 0.45);
        float3 reflected = reflect(-toCamera, normal);
        float3 horizon = mix(p.u_view[1].rgb, p.u_skyLight[0].rgb, 0.35)*0.94;
        float3 sky = mix(horizon, p.u_skyLight[0].rgb*0.9, smoothstep(0.0, 0.35, reflected.z));
        base = mix(p.u_extra[2].rgb, albedo.rgb, shallow*shallow);
        base = mix(base, sky, clamp(0.08 + fresnel*1.1, 0.0, 0.7)*(1.0 - 0.75*edge));
        base *= 1.0 + ((a - 0.5)*0.16 + (b - 0.5)*0.08)*(1.0 - far)*(1.0 - edge);
        // The sun shows as a soft sheen broken into small sparkles near by
        float3 halfway = normalize(p.u_sun[0].xyz + toCamera);
        float sheen = pow(clamp(dot(normal, halfway), 0.0, 1.0), 80.0);
        float glitter = smoothstep(0.78, 0.96, noise(position.xy/11.0 + float2(time*0.9, -time*0.7)));
        glint = sheen*(0.1 + 0.9*glitter*(1.0 - far))*(1.0 - 0.8*shallow);

        if (p.u_look[1].y > 0.0)
        {
            float waves = 0.5 + 0.5*sin(time*1.3 - shallow*7.0 + noise(position.xy/220.0)*6.0);
            float churn = noise(position.xy/48.0 + flow*time*0.4 + float2(time*0.15, -time*0.1));
            float line = shallow + (churn - 0.5)*0.3*(1.0 - far) + waves*0.07;
            float foam = smoothstep(0.66, 0.8, line)*(1.0 - smoothstep(0.9, 0.98, line))*p.u_look[1].y;
            base = mix(base, float3(0.94, 0.96, 0.97), foam*0.65);
        }
    }

    if (!water)
    {
        float burnt = scorched(p, position, normal);
        base = mix(base, base*float3(0.2, 0.18, 0.16) + float3(0.025, 0.02, 0.015), burnt);
    }

    float facing = dot(normal, p.u_sun[0].xyz);
    float diffuse = clamp((facing + p.u_sun[0].w)/(1.0 + p.u_sun[0].w), 0.0, 1.0);
    float sun = sunShare(p, g, position, normal, clamp(facing, 0.0, 1.0), pixel);
    float shadow = mix(1.0, sun, p.u_shadow[2].y)*cloudShade(p, position);

    float open = water ? 1.0 : openness(p, g, uv, position, normal, distance, pixel);

    float3 sky = mix(p.u_skyLight[1].rgb, p.u_skyLight[0].rgb, normal.z*0.5 + 0.5);
    float rim = pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 3.0)*p.u_skyLight[1].w;

    float3 light = sky*(0.8 + 0.2*sun)*open + p.u_sun[1].rgb*diffuse*shadow*(0.75 + 0.25*open) + p.u_skyLight[0].rgb*rim +
        glows(p, position, normal);
    float3 color = base*light + p.u_sun[1].rgb*glint*shadow;

    if (!grassy && !water)
    {
        float3 halfway = normalize(p.u_sun[0].xyz + toCamera);
        color += p.u_sun[1].rgb*pow(clamp(dot(normal, halfway), 0.0, 1.0), 24.0)*p.u_look[1].x*shadow*(0.4 + 0.6*open);
    }

    color += mix(float3(0.75, 0.08, 0.0), float3(1.0, 0.62, 0.16), smoothstep(0.25, 0.9, ember))*ember*2.6;

    float fog = clamp((distance - p.u_view[0].w)/max(p.u_view[1].w - p.u_view[0].w, 1.0), 0.0, 1.0)*p.u_misc[1].x;
    fog = max(fog, smoothstep(p.u_look[1].z, p.u_look[1].w, distance));
    float3 haze = mix(p.u_view[1].rgb, p.u_view[1].rgb*float3(0.8, 0.93, 0.82), smoothstep(0.5, 0.95, normal.z)*0.7);
    color = mix(color, haze, fog);
    color = mix(color, p.u_aim[2].rgb, aimMark(p, position));

    int view = int(p.u_misc[0].y + 0.5);
    if (view == 1)
        color = albedo.rgb;
    else if (view == 2)
        color = normal*0.5 + 0.5;
    else if (view == 3)
        color = float3(sun);
    else if (view == 4)
        color = fract(position/500.0);
    else if (view == 5)
        color = float3(readDepth(g, uv));
    else if (view == 6)
        color = float3(open);

    return float4(color, 1.0);
}
