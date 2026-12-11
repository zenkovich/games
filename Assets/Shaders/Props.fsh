#version 300 es
precision mediump float;

// The props of the world lit - the scenery round the site, the landscape kit and the imported models: the color of a
// vertex over its tile of the props atlas (Terrain/props_atlas.png) - the grey grain of the made props (0..15) or the
// colours of the models (16..31), the leaves cut out by their alpha. u of a vertex is 16 times the tile plus one plus
// the place across the tile, v the place along it: a tile repeats over a big surface. The web has no mip-maps: every
// tile keeps its smaller levels below it and the level is picked by the footprint of the pixel. PROPS_SOLID: the props of
// the tiles without holes, nothing cut out
in vec4 v_color;
in highp vec2 v_texCoords;
in vec3 v_normal;
in highp vec3 v_worldPos;

uniform sampler2D u_propsTex;
uniform highp vec4 u_props[1]; // The atlas in its texture: left, top, right, bottom

out vec4 o_color;

const highp float kTile = 256.0;
const highp vec2 kAtlas = vec2(2048.0, 2048.0);
const float kGain = 1.163; // The grey tiles are about 0.86: the made props keep the brightness of their colors

#include "ForwardLight.fsh"

// One level of a tile: the texels are kept half a texel inside, so no neighbour bleeds in
vec4 level(float tile, highp vec2 uv, float lod)
{
    highp float size = kTile*exp2(-lod);
    highp vec2 corner = vec2(mod(tile, 8.0)*kTile, floor(tile/8.0)*2.0*kTile + 2.0*kTile*(1.0 - exp2(-lod)));
    highp vec2 share = (corner + fract(uv)*(size - 1.0) + 0.5)/kAtlas;
    highp vec4 rect = u_props[0];
    return texture(u_propsTex, vec2(mix(rect.x, rect.z, share.x), mix(rect.y, rect.w, share.y)));
}

void main()
{
    float tile = floor(v_texCoords.x/16.0);
    highp vec2 uv = vec2(v_texCoords.x - tile*16.0 - 1.0, v_texCoords.y);
    vec2 footprint = vec2(length(dFdx(uv)), length(dFdy(uv)));
    float lod = clamp(log2(max(max(footprint.x, footprint.y)*kTile, 1e-4)) - 0.3, 0.0, 7.0);
    float low = floor(lod);
    vec4 texel = mix(level(tile, uv, low), level(tile, uv, low + 1.0), lod - low);
#ifndef PROPS_SOLID
    if (texel.a < 0.5)
        discard;
#endif

    vec3 albedo = v_color.rgb*texel.rgb*(tile < 16.0 ? kGain : 1.0);
    o_color = vec4(litSurface(albedo, normalize(v_normal), v_worldPos, 0.0, 0.0, false), 1.0);
}
