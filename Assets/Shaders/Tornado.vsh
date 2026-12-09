#version 300 es

// The shells of a tornado's funnel: the normal of a vertex carries the point of the noise its wisps are cut from
uniform mat4 u_transformMatrix;

in vec4 a_position;
in vec4 a_color;
in vec2 a_texCoords;
in vec3 a_normal;

out vec4 v_color;
out vec2 v_texCoords;
out vec3 v_noise;

void main()
{
    v_color = a_color;
    v_texCoords = a_texCoords;
    v_noise = a_normal;
    gl_Position = u_transformMatrix*a_position;
}
