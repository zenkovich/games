precision highp float;

varying vec4 v_color;
varying vec2 v_texCoords;
varying vec3 v_worldPos;

uniform vec4  u_shadowAxis[1]; // xyz - direction the light goes, w - depth the map starts from
uniform float u_shadowScale;   // One over the depth the map covers

// Depth along the light in 0..1, split in two channels: a half float alone is too coarse for it
void main()
{
    float depth = clamp((dot(v_worldPos, u_shadowAxis[0].xyz) - u_shadowAxis[0].w)*u_shadowScale, 0.0, 1.0);
    float high = floor(depth*1024.0)/1024.0;
    gl_FragColor = vec4(high, (depth - high)*1024.0, 0.0, 1.0);
}
