#version 300 es
precision mediump float;

// The plain surfaces of the world lit: the color of a vertex by the texture - the scenery, the houses, the cliffs,
// the weapons, the flags, the debris
in vec4 v_color;
in highp vec2 v_texCoords;
in vec3 v_normal;
in highp vec3 v_worldPos;

uniform sampler2D u_texture;

out vec4 o_color;

#include "ForwardLight.fsh"

#if defined(GRADE_TABLE_MAKER)
// A texel of the grading table: see gradeByTable
void main()
{
    highp vec2 cell = floor(gl_FragCoord.xy);
    highp vec3 at = vec3(mod(cell.x, 32.0), cell.y, floor(cell.x/32.0))/31.0;
    o_color = vec4(clamp(gradeTone(3.0*at*at), 0.0, 1.0), 1.0);
}
#else
void main()
{
    vec4 texel = texture(u_texture, v_texCoords);
    vec3 albedo = v_color.rgb*texel.rgb;
    o_color = vec4(litSurface(albedo, normalize(v_normal), v_worldPos, 0.0, 0.0, false), 1.0);
}
#endif
