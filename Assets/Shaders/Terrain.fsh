#version 300 es
precision highp float;

// The G-buffer of the ground: the colors of its vertices tell grass, trodden dirt and rock apart, and each gets
// its painted detail in world space - patches and clumps of the grass with a few flowers, mottled dirt with
// pebbles, bands of the rock. The details fade where they get smaller than a pixel
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_normal;
in vec3 v_worldPos;

uniform vec4 u_ground[1]; // x - strength of the details, y - flowers

layout(location = 0) out vec4 o_albedo;
layout(location = 1) out vec4 o_normal;
layout(location = 2) out vec4 o_position;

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

void main()
{
    vec3 color = v_color.rgb;
    vec2 p = v_worldPos.xy;
    float strength = u_ground[0].x;

    o_normal = vec4(normalize(v_normal), 1.0);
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

    float broad = noise(p/700.0);
    float middle = noise(p/170.0)*0.6 + noise(p/63.0)*0.4;
    float fine = noise(p/17.0);
    float fineFade = 1.0 - smoothstep(4.0, 14.0, footprint);

    // Grass: warmer and cooler patches, clumps a little darker, a fine grain near the camera, flowers
    vec3 grass = color*mix(vec3(0.9, 1.0, 0.94), vec3(1.08, 1.04, 0.84), broad);
    grass *= 1.0 + ((middle - 0.5)*0.22 + (fine - 0.5)*0.14*fineFade)*strength;
    vec2 flower = spots(p/46.0, 0.07*u_ground[0].y, 0.11);
    float flowerFade = 1.0 - smoothstep(2.5, 6.0, footprint);
    vec3 petals = mix(vec3(1.0, 0.96, 0.7), vec3(1.0, 0.78, 0.86), step(0.035, flower.y));
    grass = mix(grass, petals, flower.x*flowerFade*green);

    // Dirt: mottled, with pebbles lighter on their upper side
    vec3 soil = color*(1.0 + ((middle - 0.5)*0.26 + (fine - 0.5)*0.12*fineFade)*strength);
    vec2 pebble = spots(p/34.0, 0.45, 0.16);
    vec2 inside = fract(p/34.0) - 0.5;
    vec3 stone = mix(vec3(0.62, 0.6, 0.57), vec3(0.86, 0.83, 0.78), pebble.y*0.8 + 0.2)*(0.92 + 0.16*clamp(inside.y*4.0, -1.0, 1.0));
    soil = mix(soil, stone, pebble.x*fineFade*0.85);

    // Rock: bands of its layers
    float layers = sin(v_worldPos.z/26.0 + noise(p/90.0)*5.0);
    vec3 stoneBands = color*(1.0 + (layers*0.07 + (middle - 0.5)*0.16)*strength);

    vec3 albedo = grass*green + soil*dirt + stoneBands*rock;

    o_albedo = vec4(albedo, 1.0);
}
