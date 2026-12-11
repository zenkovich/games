#version 300 es
precision highp float;

// The map of the casters staying put copied texel by texel into the shadow map with its depth, so the moving casters
// drawn over it stay behind the nearer ones of it
uniform sampler2D u_texture;
uniform float u_depthShare; // Depth of the target's depth buffer per unit of the map's depth

out vec4 o_color;

void main()
{
    vec3 bytes = floor(texelFetch(u_texture, ivec2(gl_FragCoord.xy), 0).rgb*255.0 + 0.5);
    gl_FragDepth = dot(bytes, vec3(65536.0, 256.0, 1.0))/16777215.0*u_depthShare;
    o_color = vec4(bytes/255.0, 1.0);
}
