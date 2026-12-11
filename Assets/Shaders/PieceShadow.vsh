#version 300 es

// The castle pieces into the shadow map, placed by their elements of the data like in PieceInstances.vsh; glass casts
// no shadow
uniform mat4 u_transformMatrix;
uniform highp sampler2D u_data;

in vec4 a_position;
in vec3 a_normal;

out vec3 v_worldPos;

vec4 element(int i)
{
    return texelFetch(u_data, ivec2(i % 1024, i / 1024), 0);
}

void main()
{
    int piece = max(int(length(a_normal) + 0.5) - 1, 0);
    vec4 x = element(piece*4);
    vec4 y = element(piece*4 + 1);
    vec4 z = element(piece*4 + 2);
    if (element(piece*4 + 3).x < -0.5)
    {
        v_worldPos = vec3(0.0);
        gl_Position = vec4(0.0, 0.0, -2.0, 1.0);
        return;
    }

    vec3 local = a_position.xyz;
    vec3 world = vec3(dot(x.xyz, local) + x.w, dot(y.xyz, local) + y.w, dot(z.xyz, local) + z.w);
    v_worldPos = world;
    gl_Position = u_transformMatrix*vec4(world, 1.0);
}
