#version 300 es
precision mediump float;

// The ground lit. The colors of its vertices tell grass, trodden soil and rock apart; the fields the level baked for its
// ground (Castle::BakeGroundFields) tell which grass grows where, how bright the land is in broad patches, where bare
// soil shows and how far the point is from the water's edge. Each material is a tile of the ground atlas in world space,
// its height in the alpha: the materials meet by their heights - the stones of the road over the soil, the blades of the
// grass over the sand - not in flat fades. Lush, meadow and dry grass, each turned its own way so the tiles never line
// up; cobbles or paving on the road with gravelled edges; dry sand along the water, wet and dark at its very edge. The
// web has no mip-maps: every tile keeps its smaller levels below it and the level is picked by the pixel's footprint.
// On Android the colors are baked from above around the view (GroundCache): GROUND_BAKE paints them, GROUND_CACHE reads
// them back and only lights them
in vec4 v_color;
in highp vec2 v_texCoords;
in vec3 v_normal;
in highp vec3 v_worldPos;

uniform sampler2D u_groundTex;
uniform sampler2D u_fieldsTex;
uniform sampler2D u_paintTex;
uniform highp vec4 u_ground[8]; // [0] x - strength of the details, y - flowers, z - water level, w - the atlas is there;
                          // [1] the atlas in its texture: left, top, right, bottom;
                          // [2] xy - start of the road, zw - the gate; [3] xy - end of the road, z - its width,
                          //     w - world units of a grass tile; [4] rgb - tint of the grass, w - levels blended;
                          // [5] the fields: xy - their corner in the world, zw - one over their size, 0 - none;
                          // [6] x - paving instead of cobbles, y - width of the sand along the water;
                          // [7] the painted ground of the site: xy - its corner in the world, zw - one over its size

out vec4 o_color;

const highp float kTile = 512.0;
const highp vec2 kAtlas = vec2(2048.0, 2048.0);

#include "ForwardLight.fsh"

// A round spot in some of the cells: x - how much of the spot covers the point, y - the random of its cell
vec2 spots(highp vec2 p, float chance, float size)
{
    highp vec2 cell = floor(p);
    highp vec2 center = cell + 0.25 + 0.5*vec2(hash(cell + 3.1), hash(cell + 7.7));
    float id = hash(cell + 11.3);
    float radius = size*(0.6 + 0.4*hash(cell + 5.9));
    float edge = max(fwidth(p.x), 0.02);
    float cover = 1.0 - smoothstep(radius - edge, radius + edge, length(p - center));
    return vec2(id < chance ? cover : 0.0, id);
}

// One level of a tile, four tiles a row and two rows: the texels are kept half a texel inside, so no neighbour bleeds in
vec4 level(float tile, highp vec2 uv, float lod)
{
    highp float size = kTile*exp2(-lod);
    float column = mod(tile, 4.0);
    float row = floor(tile/4.0);
    highp float top = row*2.0*kTile + 2.0*kTile*(1.0 - exp2(-lod));
    highp vec2 pixel = vec2(column*kTile, top) + fract(uv)*(size - 1.0) + 0.5;
    highp vec2 share = pixel/kAtlas;
    highp vec4 rect = u_ground[1];
    return texture(u_groundTex, vec2(mix(rect.x, rect.z, share.x), mix(rect.y, rect.w, share.y)));
}

// The tile at the world scale: two neighbouring levels blended by the size of the pixel in texels
vec4 painted(float tile, highp vec2 uv, vec2 footprint)
{
    float lod = clamp(log2(max(max(footprint.x, footprint.y)*kTile, 1e-4)) - 0.3, 0.0, 6.0);
    float low = floor(lod);
    if (u_ground[4].w < 0.5)
        return level(tile, uv, floor(lod + 0.5));

    vec4 a = level(tile, uv, low);
    if (lod - low < 0.02)
        return a;

    return mix(a, level(tile, uv, low + 1.0), lod - low);
}

// Two materials meeting by their heights: b takes over where it stands higher than a by the share t; the smaller the
// depth, the crisper the meeting - single blades of grass over the soil
vec4 byHeight(vec4 a, vec4 b, float t, float depth)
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

highp float segmentDistance(highp vec2 p, highp vec2 a, highp vec2 b)
{
    highp vec2 ab = b - a;
    highp float t = clamp(dot(p - a, ab)/max(dot(ab, ab), 1.0), 0.0, 1.0);
    return length(p - a - ab*t);
}

// The colors of the ground at the point, unlit: its materials, the patches, the roads, the paths, the sand, the flowers
vec3 paintedAlbedo(vec3 color, highp vec2 p, vec3 normal)
{
    float strength = u_ground[0].x;
    float footprint = length(fwidth(p));
    bool detailed = u_ground[4].w > 0.5;

    // r - the kind of grass, lush to dry; g - broad brightness; b - the distance to the water's edge; a - bare soil
    vec4 fields = vec4(0.3, 0.5, 1.0, 0.0);
    if (u_ground[5].z > 0.0)
        fields = texture(u_fieldsTex, clamp((p - u_ground[5].xy)*u_ground[5].zw, 0.0, 1.0));

    // The ground painted over the site: r - the road, g - the trodden paths, b - the worn ground, a - the lush grass
    vec4 paint = vec4(0.0);
    highp vec2 paintUV = (p - u_ground[7].xy)*u_ground[7].zw;
    bool onPaint = u_ground[7].z > 0.0 && paintUV.x > 0.0 && paintUV.y > 0.0 && paintUV.x < 1.0 && paintUV.y < 1.0;
    if (onPaint)
        paint = texture(u_paintTex, paintUV);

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
    else if (u_ground[3].z > 0.0)
    {
        highp float roadWidth = u_ground[3].z;
        highp float wobble = (noise(p/240.0) - 0.5)*roadWidth*0.45 + (noise(p/57.0) - 0.5)*roadWidth*0.18;
        highp float distance = min(segmentDistance(p, u_ground[2].xy, u_ground[2].zw), segmentDistance(p, u_ground[2].zw, u_ground[3].xy));
        verge = (1.0 - smoothstep(roadWidth*0.3, roadWidth*0.62 + footprint, distance + wobble))*(1.0 - rock);
        road = smoothstep(0.3, 0.75, verge);
    }

    // The paths and the worn ground: soil with blades of grass left at their edges, wide transitions
    float path = onPaint ? smoothstep(0.12, 0.85, paint.g + (grain - 0.5)*0.55) : 0.0;
    float worn = onPaint ? smoothstep(0.12, 0.9, paint.b + (grain - 0.5)*0.6 + (middle - 0.5)*0.3)*0.75 : 0.0;

    // The water's edge: dry sand a strip wide along it, wet and dark sand at the very edge
    highp float water = u_ground[0].z;
    float shore = 0.0;
    float wet = 0.0;
    if (water > -1e5)
    {
        float away = (fields.b - 0.5)*1200.0 + (noise(p/70.0) - 0.5)*40.0;
        highp float above = v_worldPos.z - water;
        highp float width = max(u_ground[6].y, 1.0);
        shore = (1.0 - smoothstep(width*0.55, width, away))*(1.0 - smoothstep(60.0, 120.0, above));
        wet = 1.0 - smoothstep(4.0, 34.0, min(away, above*3.0));
    }

    vec3 albedo;
    if (u_ground[0].w > 0.5)
    {
        highp float scale = u_ground[3].w;
        highp vec2 uv = p/scale;
        vec2 fp = vec2(length(dFdx(uv)), length(dFdy(uv)));

        // Lush, meadow and dry grass by the kind the level grows there, each turned its own way, meeting by height;
        // the lush grass where it is painted so
        vec4 grass = vec4(0.0);
        float bare = fields.a*green;
        float kind = mix(fields.r, 0.05, paint.a*0.55);
        if (green > 0.01 || bare > 0.01 || shore > 0.01 || path > 0.01 || worn > 0.01 || verge > 0.01)
        {
            highp vec2 meadowUV = mat2(0.8, -0.6, 0.6, 0.8)*uv*0.78 + vec2(0.37, 0.71);
            highp vec2 dryUV = mat2(0.92, 0.39, -0.39, 0.92)*uv*0.87 + vec2(0.11, 0.53);
            if (kind < 0.5)
            {
                float t = smoothstep(0.1, 0.4, kind);
                vec4 lush = t < 0.999 ? painted(0.0, uv, fp) : vec4(0.0);
                vec4 meadow = t > 0.001 ? painted(1.0, meadowUV, fp*0.78) : vec4(0.0);
                grass = byHeight(lush, meadow, t, 0.25);
            }
            else
            {
                float t = smoothstep(0.6, 0.9, kind);
                vec4 meadow = t < 0.999 ? painted(1.0, meadowUV, fp*0.78) : vec4(0.0);
                vec4 dry = t > 0.001 ? painted(2.0, dryUV, fp*0.87) : vec4(0.0);
                grass = byHeight(meadow, dry, t, 0.25);
            }

            // The cicadas' way: another grass at a scale prime to the first, in patches of a third period - the
            // three never line up, so no repeat shows
            if (detailed)
            {
                highp vec2 cicadaUV = mat2(0.6, 0.8, -0.8, 0.6)*uv*0.613 + vec2(0.29, 0.83);
                float cicada = smoothstep(0.52, 0.78, noise(p/1310.0 + 7.1)*0.7 + noise(p/470.0 + 3.3)*0.3);
                if (cicada > 0.01)
                    grass = byHeight(grass, painted(kind < 0.5 ? 2.0 : 0.0, cicadaUV, fp*0.613), cicada*0.6, 0.25);
            }

            grass.rgb *= vec3(0.76, 0.93, 1.75);
            grass.rgb = mix(vec3(dot(grass.rgb, vec3(0.3, 0.59, 0.11))), grass.rgb, 0.82)*u_ground[4].rgb;
            grass.rgb *= mix(vec3(0.86, 0.93, 0.92), vec3(1.1, 1.07, 0.96), broad)*(0.93 + middle*0.14);
            grass.rgb *= 1.0 - paint.a*0.12;

            vec2 flower = spots(p/46.0, 0.05*u_ground[0].y*(1.0 - smoothstep(0.55, 0.9, kind))*(1.0 + paint.a), 0.11);
            float flowerFade = 1.0 - smoothstep(2.5, 6.0, footprint);
            vec3 petals = mix(vec3(1.0, 0.95, 0.66), vec3(1.0, 0.8, 0.88), step(0.025, flower.y));
            grass.rgb = mix(grass.rgb, petals, flower.x*flowerFade*(1.0 - max(path, worn)));
        }

        // The soil at two scales prime to each other: its spots never repeat
        vec4 soil = vec4(0.0);
        if (dirt > 0.01 || road > 0.01 || bare > 0.01 || path > 0.01 || worn > 0.01 || verge > 0.01)
        {
            soil = painted(3.0, uv*1.4 + vec2(0.13, 0.57), fp*1.4);
            if (detailed)
                soil = mix(soil, painted(3.0, mat2(0.28, 0.96, -0.96, 0.28)*uv*0.83 + vec2(0.61, 0.17), fp*0.83),
                           smoothstep(0.35, 0.65, noise(p/610.0 + 1.9)));
            soil.rgb = mix(vec3(dot(soil.rgb, vec3(0.3, 0.59, 0.11))), soil.rgb, 0.6)*vec3(0.9, 0.93, 0.95)*(0.9 + middle*0.12 + broad*0.08);
        }

        // The rock seen from the sides it faces: two projections fixed to the world blended by the normal, so it never
        // swims over the slope; a second scale prime to the first, in patches, breaks its repeats
        highp float rockScale = scale*1.25;
        highp vec2 sideX = vec2(p.y, v_worldPos.z)/rockScale;
        highp vec2 sideY = vec2(p.x, v_worldPos.z)/rockScale + vec2(0.37, 0.61);
        vec2 fpX = vec2(length(dFdx(sideX)), length(dFdy(sideX)));
        vec2 fpY = vec2(length(dFdx(sideY)), length(dFdy(sideY)));
        vec4 stone = vec4(0.0);
        if (rock > 0.01)
        {
            highp vec2 facing = pow(abs(normal.xy) + 0.001, vec2(4.0));
            facing /= facing.x + facing.y;
            vec4 fromX = facing.x > 0.02 ? painted(4.0, sideX, fpX) : vec4(0.0);
            vec4 fromY = facing.y > 0.02 ? painted(4.0, sideY, fpY) : vec4(0.0);
            stone = fromX*facing.x + fromY*facing.y;
            if (detailed)
            {
                highp vec2 wide = (facing.x > facing.y ? sideX : sideY)*0.381 + vec2(0.13, 0.79);
                float spread = smoothstep(0.4, 0.7, noise(p/760.0 + 2.3));
                if (spread > 0.01)
                    stone = byHeight(stone, painted(4.0, wide, (facing.x > facing.y ? fpX : fpY)*0.381), spread*0.7, 0.3);
            }

            stone.rgb *= (0.86 + broad*0.2)*(0.92 + middle*0.16);
        }

        // Grass over the trodden soil by their heights, bare patches of soil in the grass
        vec4 ground = byHeight(grass, soil, clamp(dirt/max(dirt + green, 0.001) + bare*0.8, 0.0, 1.0), 0.25);

        // The paths and the worn ground: the soil comes through between the blades, crisp single blades at the edges
        float trodden2 = max(path, worn);
        if (trodden2 > 0.01)
            ground = byHeight(ground, soil, trodden2, 0.09);

        ground = byHeight(ground, stone, rock, 0.25);

        // The sand along the water: the blades and the soil sink into it by their heights
        if (shore > 0.01)
        {
            vec4 sand = painted(7.0, uv*1.3 + vec2(0.71, 0.29), fp*1.3);
            sand.rgb *= 0.95 + middle*0.1;
            ground = byHeight(ground, sand, shore*(1.0 - rock*0.7), 0.25);
        }

        // The road: cobbles or paving in its middle, gravel and soil at its wide edges, soil in some of its joints
        if (verge > 0.01)
        {
            float paved = u_ground[6].x;
            vec4 stones = paved > 0.5 ? painted(6.0, uv*1.6 + vec2(0.51, 0.23), fp*1.6) : painted(5.0, uv*2.2 + vec2(0.51, 0.23), fp*2.2);
            stones.rgb *= 0.9 + middle*0.14 + (grain - 0.5)*0.08;
            vec4 gravel = byHeight(soil, painted(7.0, uv*1.8 + vec2(0.2, 0.6), fp*1.8), 0.45, 0.25);
            vec4 way = byHeight(gravel, stones, road, 0.18);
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
        vec3 grass = color*mix(vec3(0.9, 1.0, 0.94), vec3(1.08, 1.04, 0.84), broad);
        grass *= 1.0 + ((middle - 0.5)*0.22 + (fine - 0.5)*0.14*fineFade)*strength;
        vec3 soil = color*(1.0 + ((middle - 0.5)*0.26 + (fine - 0.5)*0.12*fineFade)*strength);
        float layers = sin(v_worldPos.z/26.0 + noise(p/90.0)*5.0);
        vec3 stoneBands = color*(1.0 + (layers*0.07 + (middle - 0.5)*0.16)*strength);
        albedo = grass*green + soil*dirt + stoneBands*rock;
        albedo = mix(albedo, vec3(0.62, 0.55, 0.44)*(0.9 + middle*0.2), max(max(path, worn)*0.8, verge));
        albedo = mix(albedo, vec3(0.86, 0.78, 0.6)*(0.9 + middle*0.2), shore*(1.0 - rock*0.6));
    }

    // Wet sand at the very edge goes darker and cooler, as the shallow water's own color under it
    albedo = mix(albedo, albedo*vec3(0.6, 0.62, 0.64), wet);
    return albedo;
}

#if defined(GROUND_CACHE)
uniform sampler2D u_cache0;
uniform sampler2D u_cache1;
uniform sampler2D u_cache2;
uniform sampler2D u_cache3;
uniform sampler2D u_cache4;
uniform sampler2D u_cache5;
uniform highp vec4 u_cache[7]; // [0-5] the squares the colors are baked in (GroundCache), the finest first: xy - the
                               // corner in the world, z - one over the side, w - baked; [6] x - one over the finest
                               // texel, y - the shift of the square picked by the size of the pixel, z - the share of
                               // the pixel's short side in that size

vec3 readSquare(int index, highp vec2 p)
{
    highp vec2 uv = p*u_cache[index].z;
    if (index == 0)
        return textureLod(u_cache0, uv, 0.0).rgb;
    if (index == 1)
        return textureLod(u_cache1, uv, 0.0).rgb;
    if (index == 2)
        return textureLod(u_cache2, uv, 0.0).rgb;
    if (index == 3)
        return textureLod(u_cache3, uv, 0.0).rgb;
    if (index == 4)
        return textureLod(u_cache4, uv, 0.0).rgb;
    return textureLod(u_cache5, uv, 0.0).rgb;
}

// How deep inside the baked square the point is, in shares of its side; below zero - out of it or not baked
highp float insideSquare(int index, highp vec2 p)
{
    highp vec4 square = u_cache[index];
    highp vec2 at = (p - square.xy)*square.z;
    highp vec2 edge = min(at, 1.0 - at);
    return square.w > 0.5 ? min(edge.x, edge.y) - 2.0/1024.0 : -1.0;
}

// The baked colors: the square whose texel matches the pixel, blended into the next coarser one by the size of the
// pixel and at the edge of the square; a coarser one where the square is not baked over the point yet
vec3 cachedAlbedo(highp vec2 p)
{
    // A pixel on the ground far ahead is long along the look and short across it: its size leans to the short side by
    // the share, so the edges of the roads and paths across the look stay crisp
    highp vec2 sides = vec2(length(dFdx(p)), length(dFdy(p)))*u_cache[6].x;
    highp vec2 logs = log2(max(sides, vec2(1e-4)));
    float level = clamp(mix(max(logs.x, logs.y), min(logs.x, logs.y), u_cache[6].z) + u_cache[6].y, 0.0, 5.0);
    int index = int(level);
    float blend = level - float(index);
    highp float edge = insideSquare(index, p);
    for (int i = 0; i < 5 && edge <= 0.0; i++)
    {
        index++;
        blend = 0.0;
        edge = insideSquare(index, p);
    }

    vec3 albedo = readSquare(index, p);
    float coarser = max(blend, 1.0 - smoothstep(0.0, 0.04, edge));
    if (index < 5 && coarser > 0.01 && insideSquare(index + 1, p) > 0.0)
        albedo = mix(albedo, readSquare(index + 1, p), coarser);

    return albedo;
}
#endif

void main()
{
    vec3 color = v_color.rgb;
    highp vec2 p = v_worldPos.xy;
    vec3 normal = normalize(v_normal);

#if defined(GROUND_BAKE)
    o_color = vec4(paintedAlbedo(color, p, normal), 1.0);
#else
#if !defined(GROUND_CACHE)
    if (u_ground[0].x <= 0.0)
    {
        o_color = vec4(litSurface(color, normal, v_worldPos, 0.0, 0.0, false), 1.0);
        return;
    }
#endif

    // The details of the ground do not show through the full haze of the distance
    float fog = fogShare(v_worldPos);
    if (fog >= 0.999)
    {
        o_color = vec4(finishFogged(color, v_worldPos, normal, fog), 1.0);
        return;
    }

#if defined(GROUND_CACHE)
    vec3 albedo = cachedAlbedo(p);
#else
    vec3 albedo = paintedAlbedo(color, p, normal);
#endif
    o_color = vec4(litSurface(albedo, normal, v_worldPos, 0.0, 0.0, false), 1.0);
#endif
}
