// Metal twin of CastleGlass.fsh: the see-through glass bending the frame behind it, mirroring the sky and the sun
#include "ForwardLight.fsh"

struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct GlassParams
{
    FORWARD_LIGHT_PARAMS
    float4 u_glass[2]; // [0] x - how far the ripples bend the view, in parts of the frame, y - their size in the world,
                       // z - tint, w - mirror; [1] rgb - the zenith, w - the sun's glint
};

fragment float4 fragmentShader(SurfaceVaryings input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               texture2d<float> u_shadowMap [[texture(1)]],
                               sampler shadowSampler [[sampler(1)]],
                               texture2d<float> u_sceneTex [[texture(2)]],
                               sampler sceneSampler [[sampler(2)]],
                               constant GlassParams& params [[buffer(2)]])
{
    float4 texel = u_texture.sample(textureSampler, input.texCoords);
    float pane = smoothstep(0.03, 0.12, texel.b - texel.r);
    float2 pixel = input.position.xy;
    float3 toCamera = normalize(params.u_view[0].xyz - input.world);
    float3 normal = normalize(input.normal);
    if (dot(normal, toCamera) < 0.0)
        normal = -normal;

    float3 solid = litSurface(params, u_shadowMap, shadowSampler, input.color.rgb*texel.rgb, normal, input.world, 0.0,
                              0.0, false, pixel);
    if (pane < 0.01)
        return float4(solid, 1.0);

    float3 across = abs(normal.z) > 0.9 ? float3(1.0, 0.0, 0.0) : normalize(cross(float3(0.0, 0.0, 1.0), normal));
    float3 up = cross(normal, across);
    float2 q = float2(dot(input.world, across), dot(input.world, up))/params.u_glass[0].y;
    float2 ripple = float2(sin(q.x*1.7 + sin(q.y*0.9)*1.6) + 0.3*sin(q.y*2.3 + q.x*0.7),
                           sin(q.y*1.3 + sin(q.x*1.1)*1.4) + 0.3*sin(q.x*2.1 - q.y*0.6));
    float2 uv = clamp(pixel*params.u_grade[5].xy + ripple*params.u_glass[0].x, float2(0.001), float2(0.999));
    float3 behind = u_sceneTex.sample(sceneSampler, uv).rgb;

    float facing = abs(dot(normal, toCamera));
    float fresnel = 0.16 + 0.84*pow(1.0 - facing, 5.0);
    float streak = smoothstep(0.86, 0.98, min(texel.r, texel.g));
    float3 mirrored = reflect(-toCamera, normalize(normal + float3(ripple*0.04, 0.0)));
    float3 sky = mix(params.u_view[1].rgb, params.u_glass[1].rgb, smoothstep(0.0, 0.7, mirrored.z));
    sky = mix(params.u_skyLight[1].rgb*0.55, sky, smoothstep(-0.12, 0.04, mirrored.z));
    float lit = sunShare(params, u_shadowMap, shadowSampler, input.world, normal,
                         clamp(dot(normal, params.u_sun[0].xyz), 0.0, 1.0), pixel);
    float3 glint = params.u_sun[1].rgb*pow(clamp(dot(mirrored, params.u_sun[0].xyz), 0.0, 1.0), 300.0)*params.u_glass[1].w*lit;

    float mirror = clamp(fresnel*params.u_glass[0].w + streak*0.45, 0.0, 1.0);
    float3 tint = mix(float3(1.0), clamp(input.color.rgb*1.15, 0.0, 1.0), params.u_glass[0].z);
    float3 glass = mix(behind*tint*0.92, grade(params, sky + glint, pixel), mirror) + glint*0.6;
    return float4(mix(solid, glass, pane), 1.0);
}
