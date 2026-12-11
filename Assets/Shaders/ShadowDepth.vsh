uniform mat4 u_transformMatrix;

attribute vec4 a_position;

varying vec3 v_worldPos;

void main()
{
    v_worldPos = a_position.xyz; // Vertices are pre-transformed to world space
    gl_Position = u_transformMatrix * a_position;
}
