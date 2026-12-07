#version 300 es
precision highp float;

// The G-buffer of the ground: the colors of its vertices tell grass, trodden dirt and rock apart, and each is painted
// with its tile of the ground atlas in world space - two scales of the grass blended by a big noise so it never
// repeats, lush and dry patches, mottled dirt, rock along the slopes, sand and wet soil at the water, a cobbled road
// from the field to the gate and on to the heart of the castle. The web has no mip-maps: every tile keeps its smaller
// levels below it and the level is picked by the pixel's footprint
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_normal;
in vec3 v_worldPos;

uniform sampler2D u_groundTex;
uniform vec4 u_ground[5]; // [0] x - strength of the details, y - flowers, z - water level, w - the atlas is there;
                          // [1] the atlas in its texture: left, top, right, bottom;
                          // [2] xy - start of the road, zw - the gate; [3] xy - end of the road, z - its width,
                          //     w - world units of a grass tile; [4] rgb - tint of the grass

layout(location = 0) out vec4 o_albedo;
layout(location = 1) out vec4 o_normal;
layout(location = 2) out vec4 o_position;

const float kTile = 512.0;
const vec2 kAtlas = vec2(2048.0, 1024.0);

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7)))*43758.5453);
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

// A round spot in some of the cells: x - how much of the spot covers the point, y - the random of its cell
vec2 spots(vec2 p, float chance, float size)
{
    vec2 cell = floor(p);
    vec2 center = cell + 0.25 + 0.5*vec2(hash(cell + 3.1), hash(cell + 7.7));
    float id = hash(cell + 11.3);
    float radius = size*(0.6 + 0.4*hash(cell + 5.9));
    float edge = max(fwidth(p.x), 0.02);
    float cover = 1.0 - smoothstep(radius - edge, radius + edge, length(p - center));
    return vec2(id < chance ? cover : 0.0, id);
}

// One level of a tile: the texels are kept half a texel inside, so no neighbour bleeds in
vec3 level(float tile, vec2 uv, float lod)
{
    float size = kTile*exp2(-lod);
    float top = 2.0*kTile*(1.0 - exp2(-lod));
    vec2 pixel = vec2(tile*kTile, top) + fract(uv)*(size - 1.0) + 0.5;
    vec2 share = pixel/kAtlas;
    vec4 rect = u_ground[1];
    return texture(u_groundTex, vec2(mix(rect.x, rect.z, share.x), mix(rect.y, rect.w, share.y))).rgb;
}

// The tile at the world scale: two neighbouring levels blended by the size of the pixel in texels
vec3 painted(float tile, vec2 uv, vec2 footprint)
{
    float lod = clamp(log2(max(max(footprint.x, footprint.y)*kTile, 1e-4)) - 0.3, 0.0, 6.0);
    float low = floor(lod);
    if (u_ground[4].w < 0.5)
        return level(tile, uv, floor(lod + 0.5));

    vec3 a = level(tile, uv, low);
    if (lod - low < 0.02)
        return a;

    return mix(a, level(tile, uv, low + 1.0), lod - low);
}

float segmentDistance(vec2 p, vec2 a, vec2 b)
{
    vec2 ab = b - a;
    float t = clamp(dot(p - a, ab)/max(dot(ab, ab), 1.0), 0.0, 1.0);
    return length(p - a - ab*t);
}

void main()
{
    vec3 color = v_color.rgb;
    vec2 p = v_worldPos.xy;
    float strength = u_ground[0].x;
    vec3 normal = normalize(v_normal);

    o_normal = vec4(normal, 1.0);
    o_position = vec4(v_worldPos, 1.0);
    if (strength <= 0.0)
    {
        o_albedo = vec4(color, 1.0);
        return;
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
    float roadWidth = u_ground[3].z;
    float road = 0.0;
    if (roadWidth > 0.0)
    {
        float wobble = (noise(p/240.0) - 0.5)*roadWidth*0.45 + (noise(p/57.0) - 0.5)*roadWidth*0.18;
        float distance = min(segmentDistance(p, u_ground[2].xy, u_ground[2].zw), segmentDistance(p, u_ground[2].zw, u_ground[3].xy));
        road = 1.0 - smoothstep(roadWidth*0.38, roadWidth*0.5 + footprint, distance + wobble);
        road *= 1.0 - rock;
    }

    vec3 albedo;
    if (u_ground[0].w > 0.5)
    {
        float scale = u_ground[3].w;
        vec2 uv = p/scale;
        vec2 fp = vec2(length(dFdx(uv)), length(dFdy(uv)));

        // Grass at two scales, the second turned: the big noise blends them, so the tiles never line up
        vec3 grass = vec3(0.0);
        if (green > 0.01)
        {
            vec2 turned = mat2(0.8, -0.6, 0.6, 0.8)*p/(scale*2.37) + vec2(0.37, 0.71);
            vec3 near = painted(0.0, uv, fp);
            vec3 far = u_ground[4].w > 0.5 ? painted(0.0, turned, fp/2.37) : near;
            grass = mix(near, far, smoothstep(0.3, 0.7, noise(p/1500.0 + 3.0)))*vec3(0.76, 0.93, 1.75);
            grass = mix(vec3(dot(grass, vec3(0.3, 0.59, 0.11))), grass, 0.82)*u_ground[4].rgb;

            // Lush and pale patches, dry yellowish areas
            grass *= mix(vec3(0.84, 0.92, 0.9), vec3(1.1, 1.08, 0.96), broad);
            grass *= 0.92 + middle*0.16;
            grass = mix(grass, grass*vec3(1.2, 1.06, 0.7) + vec3(0.03, 0.02, 0.0), dry*0.6);

            vec2 flower = spots(p/46.0, 0.05*u_ground[0].y, 0.11);
            float flowerFade = 1.0 - smoothstep(2.5, 6.0, footprint);
            vec3 petals = mix(vec3(1.0, 0.95, 0.66), vec3(1.0, 0.8, 0.88), step(0.025, flower.y));
            grass = mix(grass, petals, flower.x*flowerFade);
        }

        vec3 soil = vec3(0.0);
        if (dirt > 0.01 || road > 0.01)
        {
            soil = painted(1.0, uv*1.4 + vec2(0.13, 0.57), fp*1.4);
            soil = mix(vec3(dot(soil, vec3(0.3, 0.59, 0.11))), soil, 0.6)*vec3(0.9, 0.93, 0.95)*(0.92 + middle*0.16);
        }

        vec3 stone = vec3(0.0);
        if (rock > 0.01)
        {
            // The rock runs along the slope: across it horizontally, along the height upwards
            vec2 along = abs(normal.x) + abs(normal.y) > 0.001 ? normalize(vec2(-normal.y, normal.x)) : vec2(1.0, 0.0);
            vec2 rockUV = vec2(dot(p, along), v_worldPos.z)/(scale*1.1);
            stone = painted(2.0, rockUV, fp*1.1)*(0.9 + broad*0.2);
        }

        vec3 cobbles = vec3(0.0);
        if (road > 0.01)
            cobbles = painted(3.0, uv*2.2 + vec2(0.51, 0.23), fp*2.2);

        albedo = (grass*green + soil*dirt + stone*rock)/max(green + dirt + rock, 0.001);

        // The road: cobbles in its middle, trodden soil at its edges
        albedo = mix(albedo, mix(soil, cobbles, smoothstep(0.35, 0.8, road)), road);
    }
    else
    {
        // No atlas: the painted details of before
        float fine = noise(p/17.0);
        vec3 grass = color*mix(vec3(0.9, 1.0, 0.94), vec3(1.08, 1.04, 0.84), broad);
        grass *= 1.0 + ((middle - 0.5)*0.22 + (fine - 0.5)*0.14*fineFade)*strength;
        vec3 soil = color*(1.0 + ((middle - 0.5)*0.26 + (fine - 0.5)*0.12*fineFade)*strength);
        float layers = sin(v_worldPos.z/26.0 + noise(p/90.0)*5.0);
        vec3 stoneBands = color*(1.0 + (layers*0.07 + (middle - 0.5)*0.16)*strength);
        albedo = grass*green + soil*dirt + stoneBands*rock;
    }

    // Sand and wet soil along the water
    float water = u_ground[0].z;
    if (water > -1e5)
    {
        float height = v_worldPos.z - water;
        float shore = 1.0 - smoothstep(4.0, 26.0, height + (noise(p/90.0) - 0.5)*10.0);
        vec3 sand = vec3(0.86, 0.78, 0.6)*(0.9 + middle*0.2);
        albedo = mix(albedo, sand, shore*(1.0 - rock*0.6));
        albedo *= 1.0 - (1.0 - smoothstep(-4.0, 16.0, height))*0.35;
    }

    o_albedo = vec4(albedo, 1.0);
}
