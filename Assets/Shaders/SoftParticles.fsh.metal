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
    float4 u_grade[6];
};

static float3 grade(constant ParticleParams& p, float3 color, float2 pixel)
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

fragment float4 fragmentShader(ParticleVaryings input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               constant ParticleParams& p [[buffer(2)]])
{
    float4 color = u_texture.sample(textureSampler, input.texCoords)*input.color;
    float own = length(input.world - p.u_soft[0].xyz);
    float fade = clamp((own - p.u_soft[1].x*0.5)/max(p.u_soft[1].x*0.5, 1.0), 0.0, 1.0);
    return float4(grade(p, color.rgb*p.u_soft[0].w, input.position.xy), color.a*fade);
}
