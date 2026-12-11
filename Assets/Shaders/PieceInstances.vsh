#version 300 es

// The castle pieces from their vertices in the space of their bodies: the length of a normal is one more than the
// number of its piece, whose four elements of the data are the rows of its turn and scale with its place in their w,
// then its shade and how burnt it is. Hidden pieces have all zero, folded into a point
uniform mat4 u_transformMatrix;
uniform highp sampler2D u_data;

in vec4 a_position;
in vec4 a_color;
in vec2 a_texCoords;
in vec3 a_normal;

out mediump vec4 v_color;
out vec2 v_texCoords;
out mediump vec3 v_normal;
out vec3 v_worldPos;

vec4 element(int i)
{
    return texelFetch(u_data, ivec2(i % 1024, i / 1024), 0);
}

void main()
{
    float encoded = length(a_normal);
    int piece = max(int(encoded + 0.5) - 1, 0);
    vec4 x = element(piece*4);
    vec4 y = element(piece*4 + 1);
    vec4 z = element(piece*4 + 2);
    vec4 look = element(piece*4 + 3);
    // Glass has its shade below zero: its own pass draws it over the frame behind it
    if (look.x < -0.5)
    {
        v_color = vec4(0.0);
        v_texCoords = vec2(0.0);
        v_normal = vec3(0.0, 0.0, 1.0);
        v_worldPos = vec3(0.0);
        gl_Position = vec4(0.0, 0.0, -2.0, 1.0);
        return;
    }


    vec3 local = a_position.xyz;
    vec3 world = vec3(dot(x.xyz, local) + x.w, dot(y.xyz, local) + y.w, dot(z.xyz, local) + z.w);
    vec3 normal = a_normal/encoded;

    vec3 shaded = mix(min(a_color.rgb*look.x, vec3(1.0)), vec3(1.0, 0.36, 0.22), look.z*0.7);
    v_color = vec4(mix(shaded, vec3(0.42, 1.0, 0.36), look.w*0.7), look.y);
    v_texCoords = a_texCoords;
    v_normal = vec3(dot(x.xyz, normal), dot(y.xyz, normal), dot(z.xyz, normal));
    v_worldPos = world;
    gl_Position = u_transformMatrix*vec4(world, 1.0);
}
