// Metal twin of SoftParticles.fsh: the particles faded near the camera, graded like the scene
struct ParticleVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 world;
};

struct ParticleParams
{
    float4 u_soft[2]; // [0] xyz - camera position, w - brightness; [1] x - near fade
    float4 u_grade[5];
};

static float3 grade(constant ParticleParams& p, float3 color)
{
    color *= p.u_grade[0].x;
    float3 x = clamp(color, 0.0, 1.0);
    float3 s = x*x*(3.0 - 2.0*x);
    float3 shoulder = 1.0 - (1.0 - x)*(1.0 - x);
    x = mix(x, mix(s, shoulder, smoothstep(0.45, 1.0, x)), p.u_grade[0].y);
    float luma = dot(x, float3(0.299, 0.587, 0.114));
    x = mix(float3(luma), x, p.u_grade[0].w);
    x = (x - 0.5)*p.u_grade[2].w + 0.5 + p.u_grade[1].w;
    x *= mix(p.u_grade[1].rgb, p.u_grade[2].rgb, smoothstep(0.05, 0.85, luma));
    x = mix(x, x*p.u_grade[3].rgb, p.u_grade[3].w);
    return clamp(x*(1.0 - p.u_grade[0].z) + p.u_grade[4].rgb*p.u_grade[0].z, 0.0, 1.0);
}

fragment float4 fragmentShader(ParticleVaryings input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               constant ParticleParams& p [[buffer(2)]])
{
    float4 color = u_texture.sample(textureSampler, input.texCoords)*input.color;
    float own = length(input.world - p.u_soft[0].xyz);
    float fade = clamp((own - p.u_soft[1].x*0.5)/max(p.u_soft[1].x*0.5, 1.0), 0.0, 1.0);
    return float4(grade(p, color.rgb*p.u_soft[0].w), color.a*fade);
}
