precision highp float;

// The particles of the fires, the smoke and the dust: the image by the color of the particle, faded near the camera so
// a puff does not cover the view, graded like the scene. They are tested against the depth of the scene
varying vec4 v_color;
varying vec2 v_texCoords;
varying vec3 v_world;

uniform sampler2D u_texture; // The particle image

uniform vec4 u_soft[2]; // [0] xyz - camera position, w - brightness; [1] x - near fade
uniform vec4 u_grade[6];

vec3 grade(vec3 color)
{
    color *= u_grade[0].x;

    // A film's response: the tones through a filmic curve in linear light - a deep toe, a soft shoulder - and back
    // pow(ACES(0.6*c^2.2), 1/2.2) fitted by one rational within 0.2 of 255: the powers cost a phone 2 ms a frame
    vec3 c = max(color, vec3(0.0));
    vec3 film = clamp(c*(0.104903 + c*(0.156166 + c*1.03357))/(0.292217 + c*(-0.00631585 + c*(0.263825 + c))), 0.0, 1.0);
    vec3 x = mix(clamp(color, 0.0, 1.0), film, u_grade[0].y);

    // Saturation, and vibrance: the dull colors gain more than the vivid ones
    float luma = dot(x, vec3(0.299, 0.587, 0.114));
    float chroma = max(x.r, max(x.g, x.b)) - min(x.r, min(x.g, x.b));
    x = mix(vec3(luma), x, u_grade[0].w*(1.0 + u_grade[4].w*(1.0 - clamp(chroma*2.5, 0.0, 1.0))));
    x = (x - 0.5)*u_grade[2].w + 0.5 + u_grade[1].w;
    x *= mix(u_grade[1].rgb, u_grade[2].rgb, smoothstep(0.05, 0.85, luma));
    x = mix(x, x*u_grade[3].rgb, u_grade[3].w);
    x = x*(1.0 - u_grade[0].z) + u_grade[4].rgb*u_grade[0].z;

    // The lens darkens the corners a little
    vec2 uv = gl_FragCoord.xy*u_grade[5].xy - 0.5;
    x *= 1.0 - u_grade[5].z*smoothstep(0.3, 1.0, dot(uv, uv)*2.0);
    return clamp(x, 0.0, 1.0);
}

void main()
{
    vec4 color = texture2D(u_texture, v_texCoords)*v_color;
    float own = length(v_world - u_soft[0].xyz);
    float fade = clamp((own - u_soft[1].x*0.5)/max(u_soft[1].x*0.5, 1.0), 0.0, 1.0);
    gl_FragColor = vec4(grade(color.rgb*u_soft[0].w), color.a*fade);
}
