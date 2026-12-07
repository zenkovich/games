// Metal twin of Terrain.fsh: the ground painted with its tiles of the atlas - grass at two scales, dirt, rock along
// the slopes, the cobbled road, sand and wet soil at the water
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
    float4 u_ground[5]; // [0] x - detail, y - flowers, z - water level, w - atlas on; [1] atlas rect; [2], [3] road, tile size
};

constant float kTile = 512.0;
constant float2 kAtlas = float2(2048.0, 1024.0);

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

// A round spot in some of the cells: x - how much of the spot covers the point, y - the random of its cell
static float2 spots(float2 p, float chance, float size)
{
    float2 cell = floor(p);
    float2 center = cell + 0.25 + 0.5*float2(hash(cell + 3.1), hash(cell + 7.7));
    float id = hash(cell + 11.3);
    float radius = size*(0.6 + 0.4*hash(cell + 5.9));
    float edge = max(fwidth(p.x), 0.02);
    float cover = 1.0 - smoothstep(radius - edge, radius + edge, length(p - center));
    return float2(id < chance ? cover : 0.0, id);
}

// One level of a tile: the texels are kept half a texel inside, so no neighbour bleeds in
static float3 atlasLevel(constant GroundParams& params, texture2d<float> atlas, sampler atlasSampler, float tile, float2 uv, float lod)
{
    float size = kTile*exp2(-lod);
    float top = 2.0*kTile*(1.0 - exp2(-lod));
    float2 pixel = float2(tile*kTile, top) + fract(uv)*(size - 1.0) + 0.5;
    float2 share = pixel/kAtlas;
    float4 rect = params.u_ground[1];
    return atlas.sample(atlasSampler, float2(mix(rect.x, rect.z, share.x), mix(rect.y, rect.w, share.y))).rgb;
}

// The tile at the world scale: two neighbouring levels blended by the size of the pixel in texels
static float3 painted(constant GroundParams& params, texture2d<float> atlas, sampler atlasSampler, float tile, float2 uv, float2 footprint)
{
    float lod = clamp(log2(max(max(footprint.x, footprint.y)*kTile, 1e-4)) - 0.3, 0.0, 6.0);
    float low = floor(lod);
    if (params.u_ground[4].w < 0.5)
        return atlasLevel(params, atlas, atlasSampler, tile, uv, floor(lod + 0.5));

    float3 a = atlasLevel(params, atlas, atlasSampler, tile, uv, low);
    if (lod - low < 0.02)
        return a;

    return mix(a, atlasLevel(params, atlas, atlasSampler, tile, uv, low + 1.0), lod - low);
}

static float segmentDistance(float2 p, float2 a, float2 b)
{
    float2 ab = b - a;
    float t = clamp(dot(p - a, ab)/max(dot(ab, ab), 1.0), 0.0, 1.0);
    return length(p - a - ab*t);
}

fragment SurfaceOut fragmentShader(SurfaceVaryings input [[stage_in]],
                                   texture2d<float> u_groundTex [[texture(1)]],
                                   sampler groundSampler [[sampler(1)]],
                                   constant GroundParams& params [[buffer(2)]])
{
    SurfaceOut output;
    float3 color = input.color.rgb;
    float2 p = input.world.xy;
    float strength = params.u_ground[0].x;
    float3 normal = normalize(input.normal);

    output.normal = float4(normal, 1.0);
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
    rock = max(rock, smoothstep(0.82, 0.62, normal.z));

    // Ragged, painterly edges between the grass and the trodden ground instead of the cells of the mesh
    float ragged = noise(p/260.0)*0.65 + noise(p/90.0)*0.35;
    float edge = smoothstep(0.0, 0.3, dirt)*(1.0 - smoothstep(0.7, 1.0, dirt));
    float trodden = clamp(dirt + (ragged - 0.5)*0.7*edge, 0.0, 1.0);
    dirt = trodden*(1.0 - rock);
    green = clamp(1.0 - dirt - rock, 0.0, 1.0);

    float broad = noise(p/2600.0)*0.6 + noise(p/1100.0 + 17.0)*0.4;
    float middle = noise(p/420.0)*0.6 + noise(p/160.0)*0.4;
    float dry = smoothstep(0.58, 0.78, noise(p/1900.0 + 41.0)*0.7 + noise(p/600.0 + 9.0)*0.3);
    float fineFade = 1.0 - smoothstep(4.0, 14.0, footprint);

    // The road: cobbles from the far field to the gate and on to the heart, with ragged edges
    float roadWidth = params.u_ground[3].z;
    float road = 0.0;
    if (roadWidth > 0.0)
    {
        float wobble = (noise(p/240.0) - 0.5)*roadWidth*0.45 + (noise(p/57.0) - 0.5)*roadWidth*0.18;
        float distance = min(segmentDistance(p, params.u_ground[2].xy, params.u_ground[2].zw), segmentDistance(p, params.u_ground[2].zw, params.u_ground[3].xy));
        road = 1.0 - smoothstep(roadWidth*0.38, roadWidth*0.5 + footprint, distance + wobble);
        road *= 1.0 - rock;
    }

    float3 albedo;
    if (params.u_ground[0].w > 0.5)
    {
        float scale = params.u_ground[3].w;
        float2 uv = p/scale;
        float2 fp = float2(length(dfdx(uv)), length(dfdy(uv)));

        // Grass at two scales, the second turned: the big noise blends them, so the tiles never line up
        float3 grass = float3(0.0);
        if (green > 0.01)
        {
            float2 turned = float2x2(float2(0.8, -0.6), float2(0.6, 0.8))*p/(scale*2.37) + float2(0.37, 0.71);
            float3 near = painted(params, u_groundTex, groundSampler, 0.0, uv, fp);
            float3 far = params.u_ground[4].w > 0.5 ? painted(params, u_groundTex, groundSampler, 0.0, turned, fp/2.37) : near;
            grass = mix(near, far, smoothstep(0.3, 0.7, noise(p/1500.0 + 3.0)))*float3(0.76, 0.93, 1.75);
            grass = mix(float3(dot(grass, float3(0.3, 0.59, 0.11))), grass, 0.82)*params.u_ground[4].rgb;

            // Lush and pale patches, dry yellowish areas
            grass *= mix(float3(0.84, 0.92, 0.9), float3(1.1, 1.08, 0.96), broad);
            grass *= 0.92 + middle*0.16;
            grass = mix(grass, grass*float3(1.2, 1.06, 0.7) + float3(0.03, 0.02, 0.0), dry*0.6);

            float2 flower = spots(p/46.0, 0.05*params.u_ground[0].y, 0.11);
            float flowerFade = 1.0 - smoothstep(2.5, 6.0, footprint);
            float3 petals = mix(float3(1.0, 0.95, 0.66), float3(1.0, 0.8, 0.88), step(0.025, flower.y));
            grass = mix(grass, petals, flower.x*flowerFade);
        }

        float3 soil = float3(0.0);
        if (dirt > 0.01 || road > 0.01)
        {
            soil = painted(params, u_groundTex, groundSampler, 1.0, uv*1.4 + float2(0.13, 0.57), fp*1.4);
            soil = mix(float3(dot(soil, float3(0.3, 0.59, 0.11))), soil, 0.6)*float3(0.9, 0.93, 0.95)*(0.92 + middle*0.16);
        }

        float3 stone = float3(0.0);
        if (rock > 0.01)
        {
            // The rock runs along the slope: across it horizontally, along the height upwards
            float2 along = abs(normal.x) + abs(normal.y) > 0.001 ? normalize(float2(-normal.y, normal.x)) : float2(1.0, 0.0);
            float2 rockUV = float2(dot(p, along), input.world.z)/(scale*1.1);
            stone = painted(params, u_groundTex, groundSampler, 2.0, rockUV, fp*1.1)*(0.9 + broad*0.2);
        }

        float3 cobbles = float3(0.0);
        if (road > 0.01)
            cobbles = painted(params, u_groundTex, groundSampler, 3.0, uv*2.2 + float2(0.51, 0.23), fp*2.2);

        albedo = (grass*green + soil*dirt + stone*rock)/max(green + dirt + rock, 0.001);

        // The road: cobbles in its middle, trodden soil at its edges
        albedo = mix(albedo, mix(soil, cobbles, smoothstep(0.35, 0.8, road)), road);
    }
    else
    {
        // No atlas: the painted details of before
        float fine = noise(p/17.0);
        float3 grass = color*mix(float3(0.9, 1.0, 0.94), float3(1.08, 1.04, 0.84), broad);
        grass *= 1.0 + ((middle - 0.5)*0.22 + (fine - 0.5)*0.14*fineFade)*strength;
        float3 soil = color*(1.0 + ((middle - 0.5)*0.26 + (fine - 0.5)*0.12*fineFade)*strength);
        float layers = sin(input.world.z/26.0 + noise(p/90.0)*5.0);
        float3 stoneBands = color*(1.0 + (layers*0.07 + (middle - 0.5)*0.16)*strength);
        albedo = grass*green + soil*dirt + stoneBands*rock;
    }

    // Sand and wet soil along the water
    float water = params.u_ground[0].z;
    if (water > -1e5)
    {
        float height = input.world.z - water;
        float shore = 1.0 - smoothstep(4.0, 26.0, height + (noise(p/90.0) - 0.5)*10.0);
        float3 sand = float3(0.86, 0.78, 0.6)*(0.9 + middle*0.2);
        albedo = mix(albedo, sand, shore*(1.0 - rock*0.6));
        albedo *= 1.0 - (1.0 - smoothstep(-4.0, 16.0, height))*0.35;
    }

    output.albedo = float4(albedo, 1.0);
    return output;
}
