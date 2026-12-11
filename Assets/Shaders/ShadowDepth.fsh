precision highp float;

varying vec3 v_worldPos;

uniform vec4  u_shadowAxis[1]; // xyz - direction the light goes, w - depth the map starts from
uniform float u_shadowScale;   // One over the depth the map covers

// Depth along the light in 0..1, packed in three bytes from the high one
void main()
{
    float depth = clamp((dot(v_worldPos, u_shadowAxis[0].xyz) - u_shadowAxis[0].w)*u_shadowScale, 0.0, 1.0);
    float bits = floor(depth*16777215.0);
    vec3 bytes = floor(bits/vec3(65536.0, 256.0, 1.0));
    gl_FragColor = vec4(bytes - vec3(0.0, bytes.xy*256.0), 255.0)/255.0;
}
