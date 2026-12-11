#version 300 es
precision mediump float;

// The splinters on the broken ends of wood: cards of torn fibers lit as the pieces are, cut out by the alpha of their
// texture - no blending, the depth stays exact
in vec4 v_color;
in highp vec2 v_texCoords;
in vec3 v_normal;
in highp vec3 v_worldPos;

uniform sampler2D u_texture;
uniform highp vec4 u_burn[2];

out vec4 o_color;

#include "ForwardLight.fsh"

void main()
{
    vec4 texel = texture(u_texture, v_texCoords);
    if (texel.a < 0.5)
        discard;

    vec3 albedo = v_color.rgb*texel.rgb;
    o_color = vec4(litSurface(albedo, normalize(v_normal), v_worldPos, 0.0, 0.0, false), 1.0);
}
