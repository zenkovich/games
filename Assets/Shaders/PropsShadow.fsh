#version 300 es
precision highp float;

// The props into the shadow map: the depth along the light in 0..1, split in two channels, where the tile of the props
// atlas is not cut out - the leaves cast their own shadows, not the cards they are drawn on (Props.fsh)
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_normal;
in vec3 v_worldPos;

uniform sampler2D u_propsTex;
uniform vec4  u_props[1];      // The atlas in its texture: left, top, right, bottom
uniform vec4  u_shadowAxis[1]; // xyz - direction the light goes, w - depth the map starts from
uniform float u_shadowScale;   // One over the depth the map covers

out vec4 o_color;

const float kTile = 256.0;
const vec2 kAtlas = vec2(2048.0, 2048.0);

void main()
{
    float tile = floor(v_texCoords.x/16.0);
    if (tile >= 16.0)
    {
        // A small level is enough to cut the leaves out of the map
        vec2 uv = vec2(v_texCoords.x - tile*16.0 - 1.0, v_texCoords.y);
        float lod = 2.0;
        float size = kTile*exp2(-lod);
        vec2 corner = vec2(mod(tile, 8.0)*kTile, floor(tile/8.0)*2.0*kTile + 2.0*kTile*(1.0 - exp2(-lod)));
        vec2 share = (corner + fract(uv)*(size - 1.0) + 0.5)/kAtlas;
        vec4 rect = u_props[0];
        if (texture(u_propsTex, vec2(mix(rect.x, rect.z, share.x), mix(rect.y, rect.w, share.y))).a < 0.5)
            discard;
    }

    float depth = clamp((dot(v_worldPos, u_shadowAxis[0].xyz) - u_shadowAxis[0].w)*u_shadowScale, 0.0, 1.0);
    float high = floor(depth*1024.0)/1024.0;
    o_color = vec4(high, (depth - high)*1024.0, 0.0, 1.0);
}
