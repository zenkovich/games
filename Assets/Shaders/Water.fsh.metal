// Metal twin of Water.fsh: the water lit - ripples, the sky's reflection, sparkles of the sun, foam at the banks
#include "ForwardLight.fsh"

struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct WaterParams
{
    FORWARD_LIGHT_PARAMS
};

fragment float4 fragmentShader(SurfaceVaryings input [[stage_in]],
                               texture2d<float> u_shadowMap [[texture(1)]],
                               sampler shadowSampler [[sampler(1)]],
                               constant WaterParams& p [[buffer(2)]])
{
    float shallow = 1.0 - clamp(input.texCoords.x/max(input.texCoords.y, 1.0), 0.0, 1.0);
    float3 albedo = mix(input.color.rgb, float3(0.52, 0.5, 0.4), smoothstep(0.86, 1.0, shallow)*0.8);
    float3 position = input.world;
    float time = p.u_misc[0].x;
    float3 toCamera = normalize(p.u_view[0].xyz - position);
    float distance = length(p.u_view[0].xyz - position);

    float2 flow = normalize(input.normal).xy*3.0;
    float2 q = position.xy/p.u_extra[0].w;
    float2 drift = flow*time*0.3;
    float swell = noise(q*0.4 + drift*0.5 + float2(time*0.05, time*0.035));
    float a = noise(q + drift + float2(time*0.21, time*0.13));
    float b = noise(q*2.3 + drift*1.7 - float2(time*0.17, -time*0.19));
    float2 tilt = float2((swell - 0.5)*0.12 + (a - 0.5)*0.14 + (b - 0.5)*0.08, (a - 0.5)*0.1 + (b - 0.5)*0.12 - (swell - 0.5)*0.06);
    float far = smoothstep(2500.0, 9000.0, distance);
    float edge = smoothstep(0.86, 1.0, shallow);
    tilt *= (1.0 - 0.7*far)*(1.0 - 0.6*shallow);
    float3 normal = normalize(float3(tilt, 1.0));

    // The fresnel of the still surface, the ripples only stir it: they do not blink white at a glancing look
    float still = 0.04 + 0.96*pow(1.0 - clamp(toCamera.z, 0.0, 1.0), 5.0);
    float stirred = 0.04 + 0.96*pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 5.0);
    float fresnel = mix(still, stirred, 0.45);
    float3 reflected = reflect(-toCamera, normal);
    float3 horizon = mix(p.u_view[1].rgb, p.u_skyLight[0].rgb, 0.35)*0.94;
    float3 sky = mix(horizon, p.u_skyLight[0].rgb*0.9, smoothstep(0.0, 0.35, reflected.z));
    float3 base = mix(p.u_extra[2].rgb, albedo, shallow*shallow);
    base = mix(base, sky, clamp(0.08 + fresnel*1.1, 0.0, 0.7)*(1.0 - 0.75*edge));
    base *= 1.0 + ((a - 0.5)*0.16 + (b - 0.5)*0.08)*(1.0 - far)*(1.0 - edge);

    // The sun shows as a soft sheen broken into small sparkles near by
    float3 halfway = normalize(p.u_sun[0].xyz + toCamera);
    float sheen = pow(clamp(dot(normal, halfway), 0.0, 1.0), 80.0);
    float glitter = smoothstep(0.78, 0.96, noise(position.xy/11.0 + float2(time*0.9, -time*0.7)));
    float glint = sheen*(0.1 + 0.9*glitter*(1.0 - far))*(1.0 - 0.8*shallow);

    if (p.u_look[1].y > 0.0)
    {
        float waves = 0.5 + 0.5*sin(time*1.3 - shallow*7.0 + noise(position.xy/220.0)*6.0);
        float churn = noise(position.xy/48.0 + flow*time*0.4 + float2(time*0.15, -time*0.1));
        float line = shallow + (churn - 0.5)*0.3*(1.0 - far) + waves*0.07;
        float foam = smoothstep(0.66, 0.8, line)*(1.0 - smoothstep(0.9, 0.98, line))*p.u_look[1].y;
        base = mix(base, float3(0.94, 0.96, 0.97), foam*0.65);
    }

    return float4(litSurface(p, u_shadowMap, shadowSampler, base, normal, position, 0.0, glint, true, input.position.xy), 1.0);
}
