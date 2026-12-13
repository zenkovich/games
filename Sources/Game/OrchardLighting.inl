// Same lighting equations for Metal and WebGL, different sampler and parameter bindings.
#if defined(PLATFORM_MAC) || defined(PLATFORM_IOS)
R"shader(
#define V2 float2
#define V3 float3
#define V4 float4
#define GET(t,p) t.sample(sceneSampler,p)
#define U(id) params.id
#define OUTPUT(x) return x
struct OrchardParams {
    float u_lightsCount, u_ambient, u_shadowsEnabled, u_shadowLightIndex, u_shadowMapSize;
    float4x4 u_lightVP;
    float4 u_lightColors[8], u_lightVectors[8];
    float2 u_observer, u_player;
};
fragment float4 fragmentShader(O2RasterizerData input [[stage_in]],
    texture2d<float> u_texture [[texture(0)]], sampler sceneSampler [[sampler(0)]],
    texture2d<float> u_normalsTex [[texture(1)]], texture2d<float> u_positionsTex [[texture(2)]],
    texture2d<float> u_shadowMap [[texture(3)]], constant OrchardParams& params [[buffer(2)]])
{
    float2 uv = input.texCoords;
)shader"
#else
R"shader(
precision highp float;
#define V2 vec2
#define V3 vec3
#define V4 vec4
#define GET(t,p) texture2D(t,p)
#define U(id) id
#define OUTPUT(x) gl_FragColor = x
varying vec2 v_texCoords;
uniform sampler2D u_texture, u_normalsTex, u_positionsTex, u_shadowMap;
uniform float u_lightsCount, u_ambient, u_shadowsEnabled, u_shadowLightIndex, u_shadowMapSize;
uniform mat4 u_lightVP;
uniform vec4 u_lightColors[8], u_lightVectors[8];
uniform vec2 u_observer, u_player;
void main() {
    vec2 uv = v_texCoords;
)shader"
#endif
R"shader(
    V4 packedNormal = GET(u_normalsTex,uv);
    if (packedNormal.a<0.5) {
    }
    V3 n = normalize(packedNormal.xyz);
    V3 p = GET(u_positionsTex,uv).xyz;
    V3 eye = V3(0.0,U(u_observer));
    V3 view = normalize(eye-p);
    V3 albedo = GET(u_texture,uv).rgb;
    float portrait = 1.0-smoothstep(270.0,1640.0,eye.z);
    V3 diffuse = V3(0.88,1.0,1.34)*U(u_ambient);
    V3 shine = V3(0.0);
    float gloss = smoothstep(0.11,0.44,albedo.r-albedo.b);
    float facing = max(0.0,dot(view,n));
    float edge = pow(max(0.0,1.0-facing),3.0);

    for (int i=0;i<8;++i) {
        if (float(i)>=U(u_lightsCount)) break;
        V4 c = U(u_lightColors)[i];
        V4 light = U(u_lightVectors)[i];
        V3 delta = light.xyz - p*c.w;
        float distanceToLight = max(0.001,length(delta));
        V3 l = delta/distanceToLight;
        float fade = 1.0;
        if (c.w>0.5) fade = max(0.0,1.0-distanceToLight/light.w);
        float ndl = max(0.0,dot(n,l));
        if (U(u_shadowsEnabled)>0.5 && i==int(U(u_shadowLightIndex)+0.5)) {
            V4 clip = U(u_lightVP)*V4(p,1.0);
            V3 q = clip.xyz/max(0.0001,clip.w);
            V2 st = V2(0.5)+V2(0.5,-0.5)*q.xy;
            if (abs(q.x)<1.0 && abs(q.y)<1.0 && q.z<1.0) {
                float bias = max(0.0015,0.0035*(1.0-ndl));
                for(int a=-1;a<=1;++a) for(int b=-1;b<=1;++b) {
                    V2 duv = V2(float(a),float(b))/U(u_shadowMapSize);
                    fade -= 0.104*step(GET(u_shadowMap,st+duv).r,q.z-bias);
                }
            }
        }
        diffuse += c.rgb*(fade*ndl);
        V3 h = normalize(l+view);
        float spec = pow(max(0.0,dot(n,h)),39.0);
        shine += c.rgb*fade*ndl*(spec*(0.08+0.23*gloss)+0.24*edge);
    }
    // Short-range contact shadows from the surrounding world-space position samples.
    float occlusion = 0.0;
    V2 dir = V2(1.0,0.0);
    for (int j=0;j<10;++j) {
        V2 off = dir*(0.002+0.0017*float(j))*V2(1.0,0.5625);
        V3 ray = GET(u_positionsTex,uv+off).xyz-p;
        float d = max(0.25,length(ray));
        occlusion += max(0.0,dot(n,ray)/d-0.08)*(1.0-smoothstep(5.0,62.0,d));
        dir = V2(-0.7374*dir.x-0.6755*dir.y,0.6755*dir.x-0.7374*dir.y);
    }
    float ao = 1.0-min(0.48,0.102*occlusion);
    if (p.z<8.0) {
        V2 feet = (p.xy-U(u_player))/V2(48.0,35.0);
        ao *= 1.0-0.58*exp(-dot(feet,feet));
    }
    V3 rgb = (albedo*diffuse+shine)*ao;
    // Perspective haze and warm light scattered around the two rows of lanterns.
    float fog = portrait*smoothstep(370.0,1750.0,p.y);
    rgb = mix(rgb,V3(0.125,0.14,0.24),0.43*fog);
    if (p.y>1900.0) rgb = albedo*0.62;
    if (portrait>0.001) {
        float glow = 0.0;
        for(int i=-5;i<=5;++i) {
            float k = float(i);
            V3 toLamp = V3(69.0*k,690.0,331.0+0.99*k*k)-eye;
            float proj = -dot(toLamp,view);
            V3 offset = toLamp+proj*view;
            float enabled = smoothstep(-24.0,-6.0,length(eye-p)-proj);
            glow += enabled*105.0/(81.0+dot(offset,offset));
        }
        V3 toLantern = V3(-110.0,729.0,201.0)-eye;
        float proj = -dot(toLantern,view);
        V3 offset = toLantern+proj*view;
        glow += smoothstep(-39.0,-19.0,length(eye-p)-proj)*870.0/(560.0+dot(offset,offset));
        rgb += portrait*V3(1.0,0.61,0.20)*glow;
    }
    // Soft shoulder retains detail in lit wood, brass and white eyes.
    V3 high = max(V3(0.0),rgb-V3(0.76));
    rgb = min(rgb,V3(0.76))+high/(1.0+high*3.05);
    float vignette = dot(uv-V2(0.5),uv-V2(0.5));
    rgb *= 1.055-(0.39+0.15*portrait)*vignette;
    OUTPUT(V4(rgb,1.0));
}
)shader"
