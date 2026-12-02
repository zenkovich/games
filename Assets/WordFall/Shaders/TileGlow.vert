uniform mat4 u_transformMatrix;

attribute vec4 a_position;
attribute vec4 a_color;
attribute vec2 a_texCoords;

varying vec4 v_color;
varying vec2 v_texCoords;
varying vec2 v_world;

void main()
{
    v_color = a_color;
    v_texCoords = a_texCoords;
    v_world = a_position.xy;
    gl_Position = u_transformMatrix * a_position;
}
