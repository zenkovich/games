#version 300 es

// The dome of the sky around the camera: a vertex is a direction away from it with its heading over the whole turn in
// the first texture coordinate and its elevation in degrees in the second
uniform mat4 u_transformMatrix;
uniform vec4 u_sky[8];

in vec4 a_position;
in vec2 a_texCoords;
in vec3 a_normal;

out vec2 v_texCoords;
out vec3 v_direction;

void main()
{
    v_texCoords = a_texCoords;
    v_direction = a_normal;
    gl_Position = u_transformMatrix*vec4(u_sky[0].xyz + a_position.xyz*u_sky[0].w, 1.0);
}
