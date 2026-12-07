precision highp float;

// The particles of the fires, the smoke and the dust: the image by the color of the particle, faded near the camera so
// a puff does not cover the view, graded like the scene. They are tested against the depth of the scene
varying vec4 v_color;
varying vec2 v_texCoords;
varying vec3 v_world;

uniform sampler2D u_texture; // The particle image

uniform vec4 u_soft[2]; // [0] xyz - camera position, w - brightness; [1] x - near fade
uniform vec4 u_grade[5];

vec3 grade(vec3 color)
{
    color *= u_grade[0].x;
    vec3 x = clamp(color, 0.0, 1.0);
    vec3 s = x*x*(3.0 - 2.0*x);
    vec3 shoulder = 1.0 - (1.0 - x)*(1.0 - x);
    x = mix(x, mix(s, shoulder, smoothstep(0.45, 1.0, x)), u_grade[0].y);
    float luma = dot(x, vec3(0.299, 0.587, 0.114));
    x = mix(vec3(luma), x, u_grade[0].w);
    x = (x - 0.5)*u_grade[2].w + 0.5 + u_grade[1].w;
    x *= mix(u_grade[1].rgb, u_grade[2].rgb, smoothstep(0.05, 0.85, luma));
    x = mix(x, x*u_grade[3].rgb, u_grade[3].w);
    return clamp(x*(1.0 - u_grade[0].z) + u_grade[4].rgb*u_grade[0].z, 0.0, 1.0);
}

void main()
{
    vec4 color = texture2D(u_texture, v_texCoords)*v_color;
    float own = length(v_world - u_soft[0].xyz);
    float fade = clamp((own - u_soft[1].x*0.5)/max(u_soft[1].x*0.5, 1.0), 0.0, 1.0);
    gl_FragColor = vec4(grade(color.rgb*u_soft[0].w), color.a*fade);
}
