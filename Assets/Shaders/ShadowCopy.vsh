#version 300 es

// The square over the whole shadow map: its corners come in the clip space
in vec4 a_position;

void main()
{
    gl_Position = vec4(a_position.xy, 0.0, 1.0);
}
