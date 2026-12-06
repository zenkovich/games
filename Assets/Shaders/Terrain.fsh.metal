// Metal twin of Terrain.fsh: grass, trodden dirt and rock of the ground with their painted details
struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct SurfaceOut
{
    float4 albedo [[color(0)]];
    float4 normal [[color(1)]];
    float4 position [[color(2)]];
};

struct GroundParams
{
    float4 u_ground[1]; // x - strength of the details, y - flowers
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

static float2 spots(float2 p, float chance, float size, float edge)
{
    float2 cell = floor(p);
    float2 center = cell + 0.25 + 0.5*float2(hash(cell + 3.1), hash(cell + 7.7));
    float id = hash(cell + 11.3);
    float radius = size*(0.6 + 0.4*hash(cell + 5.9));
    float cover = 1.0 - smoothstep(radius - edge, radius + edge, length(p - center));
    return float2(id < chance ? cover : 0.0, id);
}

fragment SurfaceOut fragmentShader(SurfaceVaryings input [[stage_in]],
                                   constant GroundParams& params [[buffer(2)]])
{
    float3 color = input.color.rgb;
    float2 p = input.world.xy;
    float strength = params.u_ground[0].x;

    SurfaceOut output;
    output.normal = float4(normalize(input.normal), 1.0);
    output.position = float4(input.world, 1.0);
    if (strength <= 0.0)
    {
        output.albedo = float4(color, 1.0);
        return output;
    }

    float footprint = length(fwidth(p));

    float top = max(color.r, max(color.g, color.b));
    float bottom = min(color.r, min(color.g, color.b));
    float green = clamp((color.g - max(color.r, color.b))*5.0, 0.0, 1.0);
    float rock = (1.0 - green)*(1.0 - clamp((top - bottom)*5.0, 0.0, 1.0));
    float dirt = clamp(1.0 - green - rock, 0.0, 1.0);

    float broad = noise(p/700.0);
    float middle = noise(p/170.0)*0.6 + noise(p/63.0)*0.4;
    float fine = noise(p/17.0);
    float fineFade = 1.0 - smoothstep(4.0, 14.0, footprint);

    float3 grass = color*mix(float3(0.9, 1.0, 0.94), float3(1.08, 1.04, 0.84), broad);
    grass *= 1.0 + ((middle - 0.5)*0.22 + (fine - 0.5)*0.14*fineFade)*strength;
    float2 flower = spots(p/46.0, 0.07*params.u_ground[0].y, 0.11, max(footprint/46.0, 0.02));
    float flowerFade = 1.0 - smoothstep(2.5, 6.0, footprint);
    float3 petals = mix(float3(1.0, 0.96, 0.7), float3(1.0, 0.78, 0.86), step(0.035, flower.y));
    grass = mix(grass, petals, flower.x*flowerFade*green);

    float3 soil = color*(1.0 + ((middle - 0.5)*0.26 + (fine - 0.5)*0.12*fineFade)*strength);
    float2 pebble = spots(p/34.0, 0.45, 0.16, max(footprint/34.0, 0.02));
    float2 inside = fract(p/34.0) - 0.5;
    float3 stone = mix(float3(0.62, 0.6, 0.57), float3(0.86, 0.83, 0.78), pebble.y*0.8 + 0.2)*(0.92 + 0.16*clamp(inside.y*4.0, -1.0, 1.0));
    soil = mix(soil, stone, pebble.x*fineFade*0.85);

    float layers = sin(input.world.z/26.0 + noise(p/90.0)*5.0);
    float3 stoneBands = color*(1.0 + (layers*0.07 + (middle - 0.5)*0.16)*strength);

    output.albedo = float4(grass*green + soil*dirt + stoneBands*rock, 1.0);
    return output;
}
