#version 300 es
precision highp float;

// ShadowDepth.fsh for the castle pieces' shader of GLSL 3: the depth along the light in 0..1, split in two channels
in vec3 v_worldPos;

uniform vec4  u_shadowAxis[1]; // xyz - direction the light goes, w - depth the map starts from
uniform float u_shadowScale;   // One over the depth the map covers

out vec4 o_color;

void main()
{
    float depth = clamp((dot(v_worldPos, u_shadowAxis[0].xyz) - u_shadowAxis[0].w)*u_shadowScale, 0.0, 1.0);
    float high = floor(depth*1024.0)/1024.0;
    o_color = vec4(high, (depth - high)*1024.0, 0.0, 1.0);
}
