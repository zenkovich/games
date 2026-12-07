#version 300 es
precision highp float;

// The G-buffer of the water. The lighting tells it by the length of its normal, which is under 1: a quarter in the
// deep water, three quarters at the bank. The first texture coordinate is how deep the water is over the ground
// there, the second is the depth that already looks deep; the normal leans the way the water flows. At the very
// bank the color goes to the wet sand under the thin water, so the line where it meets the ground is soft
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_normal;
in vec3 v_worldPos;

layout(location = 0) out vec4 o_albedo;
layout(location = 1) out vec4 o_normal;
layout(location = 2) out vec4 o_position;

void main()
{
    float shallow = 1.0 - clamp(v_texCoords.x/max(v_texCoords.y, 1.0), 0.0, 1.0);
    vec3 albedo = mix(v_color.rgb, vec3(0.52, 0.5, 0.4), smoothstep(0.86, 1.0, shallow)*0.8);

    o_albedo = vec4(albedo, 1.0);
    o_normal = vec4(normalize(v_normal)*(0.25 + 0.5*shallow), 1.0);
    o_position = vec4(v_worldPos, 1.0);
}
