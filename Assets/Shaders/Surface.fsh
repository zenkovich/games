#version 300 es
precision highp float;

// The plain surfaces of the world lit: the color of a vertex by the texture - the scenery, the houses, the cliffs,
// the weapons, the flags, the debris
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_normal;
in vec3 v_worldPos;

uniform sampler2D u_texture;

out vec4 o_color;

#include "ForwardLight.fsh"

void main()
{
    vec4 texel = texture(u_texture, v_texCoords);
    vec3 albedo = v_color.rgb*texel.rgb;
    o_color = vec4(litSurface(albedo, normalize(v_normal), v_worldPos, 0.0, 0.0, false), 1.0);
}
