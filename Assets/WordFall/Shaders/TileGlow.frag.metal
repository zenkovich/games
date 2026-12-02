// The Metal twin of TileGlow.frag (see it for the light, the corner colours and the bounce layer): the world position
// comes in texCoords2 (TileGlow.vert.metal)

struct O2TileGlowParams
{
    float  u_time;
    float4 u_color1;
    float4 u_color2;
    float  u_mode;
    float  u_intensity;
    float  u_halo;
    float  u_rim;
    float  u_face;
    float  u_glint;
    float  u_pulse;
    float  u_speed;
    float  u_plate;
    float  u_radius;
    float  u_pitchX;
    float  u_pitchY;
    float  u_bounce;
    float  u_noiseScale;
    float  u_fillet;
    float  u_neck;
};

constant float TAU = 6.2831853;

static float TileGlowBit(float mask, float bit)
{
    return fmod(floor(mask/bit), 2.0);
}

static float TileGlowRect(float2 q, float2 lo, float2 hi)
{
    float2 d = abs(q - (lo + hi)*0.5) - (hi - lo)*0.5;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

static float TileGlowPlate(float2 q, float plate, float radius)
{
    float2 d = abs(q) - float2(plate - radius);
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - radius;
}

static float TileGlowFillet(float2 a, float2 c, float2 n, float fillet)
{
    float2 u = (a - c)*n;
    float2 w = float2(fillet) - u;
    float quadrant = length(max(w, 0.0)) + min(max(w.x, w.y), 0.0);
    return max(fillet - quadrant, TileGlowRect(u, float2(-0.15), float2(fillet)));
}

static float TileGlowNeck(float2 a, float2 pitch, float plate, float radius, float neck)
{
    float2 from = float2(plate - radius);
    float2 along = pitch - 2.0*from;
    float t = clamp(dot(a - from, along)/dot(along, along), 0.0, 1.0);
    float capsule = length(a - from - along*t) - neck;
    float plates = min(TileGlowPlate(a, plate, radius), TileGlowPlate(a - pitch, plate, radius));
    float k = 0.06;
    float blend = max(k - abs(plates - capsule), 0.0)/k;
    return min(plates, capsule) - blend*blend*k*0.25;
}

static float TileGlowCrossing(float2 q, float2 s, float sideX, float sideY, float diag, float2 pitch, constant O2TileGlowParams& params)
{
    float2 a = q*s;
    float h = params.u_plate;
    if (sideX*sideY*diag > 0.5)
        return TileGlowRect(a, float2(0.0), pitch);
    if (sideX*sideY > 0.5)
        return TileGlowFillet(a, float2(h), float2(1.0), params.u_fillet);
    if (sideX*diag > 0.5)
        return TileGlowFillet(a, float2(pitch.x - h, h), float2(-1.0, 1.0), params.u_fillet);
    if (sideY*diag > 0.5)
        return TileGlowFillet(a, float2(h, pitch.y - h), float2(1.0, -1.0), params.u_fillet);
    if (diag > 0.5)
        return TileGlowNeck(a, pitch, h, params.u_radius, params.u_neck);
    return 10.0;
}

static float TileGlowKeep(float2 s, float2 n, float joined)
{
    return joined > 0.5 ? step(dot(s, s), dot(s - n, s - n)) : 1.0;
}

static float2 TileGlowHash2(float2 p)
{
    float3 p3 = fract(float3(p.xyx)*float3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.xx + p3.yz)*p3.zy)*2.0 - 1.0;
}

static float TileGlowPerlin(float2 p)
{
    float2 i = floor(p);
    float2 f = fract(p);
    float2 u = f*f*f*(f*(f*6.0 - 15.0) + 10.0);
    float a = dot(TileGlowHash2(i), f);
    float b = dot(TileGlowHash2(i + float2(1.0, 0.0)), f - float2(1.0, 0.0));
    float c = dot(TileGlowHash2(i + float2(0.0, 1.0)), f - float2(0.0, 1.0));
    float d = dot(TileGlowHash2(i + float2(1.0, 1.0)), f - float2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

static float3 TileGlowHue(float h)
{
    return clamp(abs(fract(h + float3(1.0, 2.0/3.0, 1.0/3.0))*6.0 - 3.0) - 1.0, 0.0, 1.0);
}

fragment float4 fragmentShader(O2RasterizerData input [[stage_in]],
                               texture2d<float> u_texture [[texture(0)]],
                               sampler textureSampler [[sampler(0)]],
                               constant O2TileGlowParams& params [[buffer(2)]])
{
    if (input.color.a < 0.004)
        discard_fragment();

    float h = params.u_plate, r = params.u_radius;
    float2 q = input.color.rg - 0.5;
    float mask = floor(input.color.b*255.0 + 0.5);
    float2 pitch = float2(params.u_pitchX, params.u_pitchY);
    float bounce = step(0.5, input.texCoords.x - input.color.r);
    float level = input.color.a;

    float left = TileGlowBit(mask, 1.0), right = TileGlowBit(mask, 2.0), down = TileGlowBit(mask, 4.0), up = TileGlowBit(mask, 8.0);
    float leftDown = TileGlowBit(mask, 16.0), rightDown = TileGlowBit(mask, 32.0);
    float leftUp = TileGlowBit(mask, 64.0), rightUp = TileGlowBit(mask, 128.0);

    float d = TileGlowPlate(q, h, r);
    if (left > 0.5)
        d = min(d, min(TileGlowPlate(q + float2(pitch.x, 0.0), h, r), TileGlowRect(q, float2(-pitch.x, -h), float2(0.0, h))));
    if (right > 0.5)
        d = min(d, min(TileGlowPlate(q - float2(pitch.x, 0.0), h, r), TileGlowRect(q, float2(0.0, -h), float2(pitch.x, h))));
    if (down > 0.5)
        d = min(d, min(TileGlowPlate(q + float2(0.0, pitch.y), h, r), TileGlowRect(q, float2(-h, -pitch.y), float2(h, 0.0))));
    if (up > 0.5)
        d = min(d, min(TileGlowPlate(q - float2(0.0, pitch.y), h, r), TileGlowRect(q, float2(-h, 0.0), float2(h, pitch.y))));
    if (leftDown > 0.5)
        d = min(d, TileGlowPlate(q + pitch, h, r));
    if (rightDown > 0.5)
        d = min(d, TileGlowPlate(q + float2(-pitch.x, pitch.y), h, r));
    if (leftUp > 0.5)
        d = min(d, TileGlowPlate(q + float2(pitch.x, -pitch.y), h, r));
    if (rightUp > 0.5)
        d = min(d, TileGlowPlate(q - pitch, h, r));
    if (left*leftUp > 0.5)
        d = min(d, TileGlowRect(q, float2(-pitch.x - h, 0.0), float2(-pitch.x + h, pitch.y)));
    if (left*leftDown > 0.5)
        d = min(d, TileGlowRect(q, float2(-pitch.x - h, -pitch.y), float2(-pitch.x + h, 0.0)));
    if (right*rightUp > 0.5)
        d = min(d, TileGlowRect(q, float2(pitch.x - h, 0.0), float2(pitch.x + h, pitch.y)));
    if (right*rightDown > 0.5)
        d = min(d, TileGlowRect(q, float2(pitch.x - h, -pitch.y), float2(pitch.x + h, 0.0)));
    if (up*leftUp > 0.5)
        d = min(d, TileGlowRect(q, float2(-pitch.x, pitch.y - h), float2(0.0, pitch.y + h)));
    if (up*rightUp > 0.5)
        d = min(d, TileGlowRect(q, float2(0.0, pitch.y - h), float2(pitch.x, pitch.y + h)));
    if (down*leftDown > 0.5)
        d = min(d, TileGlowRect(q, float2(-pitch.x, -pitch.y - h), float2(0.0, -pitch.y + h)));
    if (down*rightDown > 0.5)
        d = min(d, TileGlowRect(q, float2(0.0, -pitch.y - h), float2(pitch.x, -pitch.y + h)));
    d = min(d, TileGlowCrossing(q, float2(-1.0, -1.0), left, down, leftDown, pitch, params));
    d = min(d, TileGlowCrossing(q, float2(1.0, -1.0), right, down, rightDown, pitch, params));
    d = min(d, TileGlowCrossing(q, float2(-1.0, 1.0), left, up, leftUp, pitch, params));
    d = min(d, TileGlowCrossing(q, float2(1.0, 1.0), right, up, rightUp, pitch, params));

    float mine = 1.0;
    if (mask > 0.5)
    {
        float2 s = q/max(pitch, 0.01);
        mine = TileGlowKeep(s, float2(-1.0, 0.0), left)*TileGlowKeep(s, float2(1.0, 0.0), right)*
               TileGlowKeep(s, float2(0.0, -1.0), down)*TileGlowKeep(s, float2(0.0, 1.0), up)*
               TileGlowKeep(s, float2(-1.0, -1.0), leftDown)*TileGlowKeep(s, float2(1.0, -1.0), rightDown)*
               TileGlowKeep(s, float2(-1.0, 1.0), leftUp)*TileGlowKeep(s, float2(1.0, 1.0), rightUp);
    }

    float t = params.u_time*params.u_speed;
    float2 drift = float2(cos(t*TAU/30.0), sin(t*TAU/30.0))*2.0;
    float2 np = input.texCoords2*params.u_noiseScale;
    float noise = TileGlowPerlin(np + drift) + 0.5*TileGlowPerlin(np*2.0 - drift.yx*1.5);

    float3 color = params.u_color1.rgb;
    if (params.u_mode > 1.5)
        color = mix(TileGlowHue(t/30.0 + noise*0.6), float3(1.0), 0.3);
    else if (params.u_mode > 0.5)
        color = mix(params.u_color1.rgb, params.u_color2.rgb, clamp(0.5 + noise*0.9, 0.0, 1.0));

    float breath = 1.0 - params.u_pulse*(0.5 + 0.5*sin(t*0.5*TAU));

    float margin = 0.5 - h;
    float fade = 1.0 - smoothstep(margin*0.55, margin, d);
    d -= bounce*params.u_bounce*level;
    float outside = step(0.0, d);
    float halo = outside*exp(-d/max(params.u_halo, 0.001))*fade*(1.0 + 0.15*noise);
    float rim = (1.0 - outside)*smoothstep(-0.18*h, 0.0, d)*params.u_rim;
    float face = (1.0 - outside)*params.u_face*(1.0 - bounce);

    float band = fract(dot(input.texCoords2, float2(0.0015, 0.0015)) - t*0.2);
    float glint = (1.0 - outside)*(1.0 - bounce)*params.u_glint*smoothstep(0.04, 0.0, abs(band - 0.5));

    float alpha = ((halo + rim)*breath + face + glint)*params.u_intensity*mine;
    float3 rgb = mix(color, float3(1.0), clamp(glint*0.8 + bounce*0.35*level, 0.0, 1.0));
    return float4(rgb, clamp(alpha, 0.0, 1.0)*mix(level, min(level*level*1.4, 1.0), bounce));
}
