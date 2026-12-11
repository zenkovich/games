// Metal twin of Terrain.fsh: the ground painted with its tiles of the atlas by the fields the level baked - lush, meadow
// and dry grass, trodden soil, rock along the slopes, the road of cobbles or paving, sand and wet sand at the water -
// the materials meeting by their heights, lit
#include "ForwardLight.fsh"

struct SurfaceVaryings
{
    float4 position [[position]];
    float4 color;
    float2 texCoords;
    float3 normal;
    float3 world;
};

struct GroundParams
{
    FORWARD_LIGHT_PARAMS
    float4 u_ground[8]; // [0] x - detail, y - flowers, z - water level, w - atlas on; [1] atlas rect; [2], [3] road, tile
                        // size; [4] grass tint, levels blended; [5] fields corner, one over size; [6] paving, sand width;
                        // [7] the painted ground: corner, one over size
};

constant float kTile = 512.0;
constant float2 kAtlas = float2(2048.0, 2048.0);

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

// One level of a tile, four tiles a row and two rows: the texels are kept half a texel inside, so no neighbour bleeds in
static float4 atlasLevel(constant GroundParams& params, texture2d<float> atlas, sampler atlasSampler, float tile, float2 uv, float lod)
{
    float size = kTile*exp2(-lod);
    float column = fmod(tile, 4.0);
    float row = floor(tile/4.0);
    float top = row*2.0*kTile + 2.0*kTile*(1.0 - exp2(-lod));
    float2 pixel = float2(column*kTile, top) + fract(uv)*(size - 1.0) + 0.5;
    float2 share = pixel/kAtlas;
    float4 rect = params.u_ground[1];
    return atlas.sample(atlasSampler, float2(mix(rect.x, rect.z, share.x), mix(rect.y, rect.w, share.y)));
}

// The tile at the world scale: two neighbouring levels blended by the size of the pixel in texels
static float4 painted(constant GroundParams& params, texture2d<float> atlas, sampler atlasSampler, float tile, float2 uv, float2 footprint)
{
    float lod = clamp(log2(max(max(footprint.x, footprint.y)*kTile, 1e-4)) - 0.3, 0.0, 6.0);
    float low = floor(lod);
    if (params.u_ground[4].w < 0.5)
        return atlasLevel(params, atlas, atlasSampler, tile, uv, floor(lod + 0.5));

    float4 a = atlasLevel(params, atlas, atlasSampler, tile, uv, low);
    if (lod - low < 0.02)
        return a;

    return mix(a, atlasLevel(params, atlas, atlasSampler, tile, uv, low + 1.0), lod - low);
}

// Two materials meeting by their heights: b takes over where it stands higher than a by the share t; the smaller the
// depth, the crisper the meeting - single blades of grass over the soil
static float4 byHeight(float4 a, float4 b, float t, float depth)
{
    if (t <= 0.001)
        return a;

    if (t >= 0.999)
        return b;

    float ha = a.a + (1.0 - t)*1.4;
    float hb = b.a + t*1.4;
    float top = max(ha, hb) - depth;
    float wa = max(ha - top, 0.0);
    float wb = max(hb - top, 0.0);
    return (a*wa + b*wb)/max(wa + wb, 1e-4);
}

static float segmentDistance(float2 p, float2 a, float2 b)
{
    float2 ab = b - a;
    float t = clamp(dot(p - a, ab)/max(dot(ab, ab), 1.0), 0.0, 1.0);
    return length(p - a - ab*t);
}

fragment float4 fragmentShader(SurfaceVaryings input [[stage_in]],
                               texture2d<float> u_groundTex [[texture(1)]],
                               sampler groundSampler [[sampler(1)]],
                               texture2d<float> u_shadowMap [[texture(2)]],
                               sampler shadowSampler [[sampler(2)]],
                               texture2d<float> u_fieldsTex [[texture(3)]],
                               sampler fieldsSampler [[sampler(3)]],
                               texture2d<float> u_paintTex [[texture(4)]],
                               sampler paintSampler [[sampler(4)]],
                               constant GroundParams& params [[buffer(2)]])
{
    float3 color = input.color.rgb;
    float2 p = input.world.xy;
    float strength = params.u_ground[0].x;
    float3 normal = normalize(input.normal);

    if (strength <= 0.0)
    {
        return float4(litSurface(params, u_shadowMap, shadowSampler, color, normal, input.world, 0.0, 0.0, false,
                                 input.position.xy), 1.0);
    }

    // The details of the ground do not show through the full haze of the distance
    float fog = fogShare(params, input.world);
    if (fog >= 0.999)
        return float4(finishFogged(params, color, input.world, normal, input.position.xy, fog), 1.0);

    float footprint = length(fwidth(p));
    bool detailed = params.u_ground[4].w > 0.5;

    // r - the kind of grass, lush to dry; g - broad brightness; b - the distance to the water's edge; a - bare soil
    float4 fields = float4(0.3, 0.5, 1.0, 0.0);
    if (params.u_ground[5].z > 0.0)
        fields = u_fieldsTex.sample(fieldsSampler, clamp((p - params.u_ground[5].xy)*params.u_ground[5].zw, 0.0, 1.0));

    // The ground painted over the site: r - the road, g - the trodden paths, b - the worn ground, a - the lush grass
    float4 paint = float4(0.0);
    float2 paintUV = (p - params.u_ground[7].xy)*params.u_ground[7].zw;
    bool onPaint = params.u_ground[7].z > 0.0 && paintUV.x > 0.0 && paintUV.y > 0.0 && paintUV.x < 1.0 && paintUV.y < 1.0;
    if (onPaint)
        paint = u_paintTex.sample(paintSampler, paintUV);

    float top = max(color.r, max(color.g, color.b));
    float bottom = min(color.r, min(color.g, color.b));
    float green = clamp((color.g - max(color.r, color.b))*5.0, 0.0, 1.0);
    float rock = (1.0 - green)*(1.0 - clamp((top - bottom)*5.0, 0.0, 1.0));
    float dirt = clamp(1.0 - green - rock, 0.0, 1.0);
    rock = max(rock, smoothstep(0.82, 0.62, normal.z));

    // The trodden yards of the vertices are only a hint where the ground is painted: the paths and the wear tell more
    if (onPaint)
        dirt *= 0.3;

    // Ragged, painterly edges between the grass and the trodden ground instead of the cells of the mesh
    float ragged = noise(p/260.0)*0.65 + noise(p/90.0)*0.35;
    float edge = smoothstep(0.0, 0.3, dirt)*(1.0 - smoothstep(0.7, 1.0, dirt));
    float trodden = clamp(dirt + (ragged - 0.5)*0.7*edge, 0.0, 1.0);
    dirt = trodden*(1.0 - rock);
    green = clamp(1.0 - dirt - rock, 0.0, 1.0);

    float broad = fields.g;
    float middle = noise(p/420.0)*0.6 + noise(p/160.0)*0.4;
    float grain = noise(p/37.0)*0.6 + noise(p/13.0)*0.4;

    // The road: painted over the site, beyond it from the far field to the gate; ragged edges either way
    float road = 0.0;
    float verge = 0.0;
    if (onPaint)
    {
        road = smoothstep(0.42, 0.78, paint.r + (grain - 0.5)*0.4 + (middle - 0.5)*0.15)*(1.0 - rock);
        verge = smoothstep(0.08, 0.5, paint.r + (grain - 0.5)*0.35)*(1.0 - rock);
    }
    else if (params.u_ground[3].z > 0.0)
    {
        float roadWidth = params.u_ground[3].z;
        float wobble = (noise(p/240.0) - 0.5)*roadWidth*0.45 + (noise(p/57.0) - 0.5)*roadWidth*0.18;
        float distance = min(segmentDistance(p, params.u_ground[2].xy, params.u_ground[2].zw), segmentDistance(p, params.u_ground[2].zw, params.u_ground[3].xy));
        verge = (1.0 - smoothstep(roadWidth*0.3, roadWidth*0.62 + footprint, distance + wobble))*(1.0 - rock);
        road = smoothstep(0.3, 0.75, verge);
    }

    // The paths and the worn ground: soil with blades of grass left at their edges, wide transitions
    float path = onPaint ? smoothstep(0.12, 0.85, paint.g + (grain - 0.5)*0.55) : 0.0;
    float worn = onPaint ? smoothstep(0.12, 0.9, paint.b + (grain - 0.5)*0.6 + (middle - 0.5)*0.3)*0.75 : 0.0;

    // The water's edge: dry sand a strip wide along it, wet and dark sand at the very edge
    float water = params.u_ground[0].z;
    float shore = 0.0;
    float wet = 0.0;
    if (water > -1e5)
    {
        float away = (fields.b - 0.5)*1200.0 + (noise(p/70.0) - 0.5)*40.0;
        float above = input.world.z - water;
        float width = max(params.u_ground[6].y, 1.0);
        shore = (1.0 - smoothstep(width*0.55, width, away))*(1.0 - smoothstep(60.0, 120.0, above));
        wet = 1.0 - smoothstep(4.0, 34.0, min(away, above*3.0));
    }

    float3 albedo;
    if (params.u_ground[0].w > 0.5)
    {
        float scale = params.u_ground[3].w;
        float2 uv = p/scale;
        float2 fp = float2(length(dfdx(uv)), length(dfdy(uv)));

        // Lush, meadow and dry grass by the kind the level grows there, each turned its own way, meeting by height;
        // the lush grass where it is painted so
        float4 grass = float4(0.0);
        float bare = fields.a*green;
        float kind = mix(fields.r, 0.05, paint.a*0.55);
        if (green > 0.01 || bare > 0.01 || shore > 0.01 || path > 0.01 || worn > 0.01 || verge > 0.01)
        {
            float2 meadowUV = float2x2(float2(0.8, -0.6), float2(0.6, 0.8))*uv*0.78 + float2(0.37, 0.71);
            float2 dryUV = float2x2(float2(0.92, 0.39), float2(-0.39, 0.92))*uv*0.87 + float2(0.11, 0.53);
            if (kind < 0.5)
            {
                float t = smoothstep(0.1, 0.4, kind);
                float4 lush = t < 0.999 ? painted(params, u_groundTex, groundSampler, 0.0, uv, fp) : float4(0.0);
                float4 meadow = t > 0.001 ? painted(params, u_groundTex, groundSampler, 1.0, meadowUV, fp*0.78) : float4(0.0);
                grass = byHeight(lush, meadow, t, 0.25);
            }
            else
            {
                float t = smoothstep(0.6, 0.9, kind);
                float4 meadow = t < 0.999 ? painted(params, u_groundTex, groundSampler, 1.0, meadowUV, fp*0.78) : float4(0.0);
                float4 dry = t > 0.001 ? painted(params, u_groundTex, groundSampler, 2.0, dryUV, fp*0.87) : float4(0.0);
                grass = byHeight(meadow, dry, t, 0.25);
            }

            // The cicadas' way: another grass at a scale prime to the first, in patches of a third period - the
            // three never line up, so no repeat shows
            if (detailed)
            {
                float2 cicadaUV = float2x2(float2(0.6, 0.8), float2(-0.8, 0.6))*uv*0.613 + float2(0.29, 0.83);
                float cicada = smoothstep(0.52, 0.78, noise(p/1310.0 + 7.1)*0.7 + noise(p/470.0 + 3.3)*0.3);
                if (cicada > 0.01)
                    grass = byHeight(grass, painted(params, u_groundTex, groundSampler, kind < 0.5 ? 2.0 : 0.0, cicadaUV, fp*0.613), cicada*0.6, 0.25);
            }

            grass.rgb *= float3(0.76, 0.93, 1.75);
            grass.rgb = mix(float3(dot(grass.rgb, float3(0.3, 0.59, 0.11))), grass.rgb, 0.82)*params.u_ground[4].rgb;
            grass.rgb *= mix(float3(0.86, 0.93, 0.92), float3(1.1, 1.07, 0.96), broad)*(0.93 + middle*0.14);
            grass.rgb *= 1.0 - paint.a*0.12;

            float2 flower = spots(p/46.0, 0.05*params.u_ground[0].y*(1.0 - smoothstep(0.55, 0.9, kind))*(1.0 + paint.a), 0.11);
            float flowerFade = 1.0 - smoothstep(2.5, 6.0, footprint);
            float3 petals = mix(float3(1.0, 0.95, 0.66), float3(1.0, 0.8, 0.88), step(0.025, flower.y));
            grass.rgb = mix(grass.rgb, petals, flower.x*flowerFade*(1.0 - max(path, worn)));
        }

        // The soil at two scales prime to each other: its spots never repeat
        float4 soil = float4(0.0);
        if (dirt > 0.01 || road > 0.01 || bare > 0.01 || path > 0.01 || worn > 0.01 || verge > 0.01)
        {
            soil = painted(params, u_groundTex, groundSampler, 3.0, uv*1.4 + float2(0.13, 0.57), fp*1.4);
            if (detailed)
                soil = mix(soil, painted(params, u_groundTex, groundSampler, 3.0, float2x2(float2(0.28, 0.96), float2(-0.96, 0.28))*uv*0.83 + float2(0.61, 0.17), fp*0.83),
                           smoothstep(0.35, 0.65, noise(p/610.0 + 1.9)));
            soil.rgb = mix(float3(dot(soil.rgb, float3(0.3, 0.59, 0.11))), soil.rgb, 0.6)*float3(0.9, 0.93, 0.95)*(0.9 + middle*0.12 + broad*0.08);
        }

        // The rock seen from the sides it faces: two projections fixed to the world blended by the normal, so it never
        // swims over the slope; a second scale prime to the first, in patches, breaks its repeats
        float rockScale = scale*1.25;
        float2 sideX = float2(p.y, input.world.z)/rockScale;
        float2 sideY = float2(p.x, input.world.z)/rockScale + float2(0.37, 0.61);
        float2 fpX = float2(length(dfdx(sideX)), length(dfdy(sideX)));
        float2 fpY = float2(length(dfdx(sideY)), length(dfdy(sideY)));
        float4 stone = float4(0.0);
        if (rock > 0.01)
        {
            float2 facing = pow(abs(normal.xy) + 0.001, float2(4.0));
            facing /= facing.x + facing.y;
            float4 fromX = facing.x > 0.02 ? painted(params, u_groundTex, groundSampler, 4.0, sideX, fpX) : float4(0.0);
            float4 fromY = facing.y > 0.02 ? painted(params, u_groundTex, groundSampler, 4.0, sideY, fpY) : float4(0.0);
            stone = fromX*facing.x + fromY*facing.y;
            if (detailed)
            {
                float2 wide = (facing.x > facing.y ? sideX : sideY)*0.381 + float2(0.13, 0.79);
                float spread = smoothstep(0.4, 0.7, noise(p/760.0 + 2.3));
                if (spread > 0.01)
                    stone = byHeight(stone, painted(params, u_groundTex, groundSampler, 4.0, wide, (facing.x > facing.y ? fpX : fpY)*0.381), spread*0.7, 0.3);
            }

            stone.rgb *= (0.86 + broad*0.2)*(0.92 + middle*0.16);
        }

        // Grass over the trodden soil by their heights, bare patches of soil in the grass
        float4 ground = byHeight(grass, soil, clamp(dirt/max(dirt + green, 0.001) + bare*0.8, 0.0, 1.0), 0.25);

        // The paths and the worn ground: the soil comes through between the blades, crisp single blades at the edges
        float trodden2 = max(path, worn);
        if (trodden2 > 0.01)
            ground = byHeight(ground, soil, trodden2, 0.09);

        ground = byHeight(ground, stone, rock, 0.25);

        // The sand along the water: the blades and the soil sink into it by their heights
        if (shore > 0.01)
        {
            float4 sand = painted(params, u_groundTex, groundSampler, 7.0, uv*1.3 + float2(0.71, 0.29), fp*1.3);
            sand.rgb *= 0.95 + middle*0.1;
            ground = byHeight(ground, sand, shore*(1.0 - rock*0.7), 0.25);
        }

        // The road: cobbles or paving in its middle, gravel and soil at its wide edges, soil in some of its joints
        if (verge > 0.01)
        {
            float paved = params.u_ground[6].x;
            float4 stones = paved > 0.5 ? painted(params, u_groundTex, groundSampler, 6.0, uv*1.6 + float2(0.51, 0.23), fp*1.6) : painted(params, u_groundTex, groundSampler, 5.0, uv*2.2 + float2(0.51, 0.23), fp*2.2);
            stones.rgb *= 0.9 + middle*0.14 + (grain - 0.5)*0.08;
            float4 gravel = byHeight(soil, painted(params, u_groundTex, groundSampler, 7.0, uv*1.8 + float2(0.2, 0.6), fp*1.8), 0.45, 0.25);
            float4 way = byHeight(gravel, stones, road, 0.18);
            if (detailed)
                way = byHeight(way, soil, smoothstep(0.6, 0.85, noise(p/180.0 + 5.7))*0.45, 0.12);

            ground = byHeight(ground, way, verge, 0.12);
        }

        albedo = ground.rgb;
    }
    else
    {
        // No atlas: the painted details of before
        float fine = noise(p/17.0);
        float fineFade = 1.0 - smoothstep(4.0, 14.0, footprint);
        float3 grass = color*mix(float3(0.9, 1.0, 0.94), float3(1.08, 1.04, 0.84), broad);
        grass *= 1.0 + ((middle - 0.5)*0.22 + (fine - 0.5)*0.14*fineFade)*strength;
        float3 soil = color*(1.0 + ((middle - 0.5)*0.26 + (fine - 0.5)*0.12*fineFade)*strength);
        float layers = sin(input.world.z/26.0 + noise(p/90.0)*5.0);
        float3 stoneBands = color*(1.0 + (layers*0.07 + (middle - 0.5)*0.16)*strength);
        albedo = grass*green + soil*dirt + stoneBands*rock;
        albedo = mix(albedo, float3(0.62, 0.55, 0.44)*(0.9 + middle*0.2), max(max(path, worn)*0.8, verge));
        albedo = mix(albedo, float3(0.86, 0.78, 0.6)*(0.9 + middle*0.2), shore*(1.0 - rock*0.6));
    }

    // Wet sand at the very edge goes darker and cooler, as the shallow water's own color under it
    albedo = mix(albedo, albedo*float3(0.6, 0.62, 0.64), wet);

    return float4(litSurface(params, u_shadowMap, shadowSampler, albedo, normal, input.world, 0.0, 0.0, false,
                             input.position.xy), 1.0);
}
