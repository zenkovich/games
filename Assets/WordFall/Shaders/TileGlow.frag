#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Light of a selected letter plate: a halo around the rounded plate, a rim along its inner edge, a faint light over
// its face and a passing glint. The quad is the plate grown by the halo margin: u_plate is the plate's half size in the
// quad's units (0.5 - no margin), u_radius its corner. u_mode: 0 - colour 1, 1 - flows between colours 1 and 2,
// 2 - rainbow. The flow and the glint run in world space, so neighbouring plates shimmer as one.
// u_time is seconds wrapped by the script every minute: with u_speed 1 every motion makes whole cycles in a minute

varying vec4 v_color;
varying vec2 v_texCoords;
varying vec2 v_world;

uniform float u_time;
uniform vec4 u_color1;
uniform vec4 u_color2;
uniform float u_mode;
uniform float u_intensity;
uniform float u_halo;
uniform float u_rim;
uniform float u_face;
uniform float u_glint;
uniform float u_pulse;
uniform float u_speed;
uniform float u_plate;
uniform float u_radius;

const float TAU = 6.2831853;

float RoundBox(vec2 p, float halfSize, float radius)
{
    vec2 q = abs(p) - vec2(halfSize - radius);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
}

vec3 Hue(float h)
{
    return clamp(abs(fract(h + vec3(1.0, 2.0/3.0, 1.0/3.0))*6.0 - 3.0) - 1.0, 0.0, 1.0);
}

void main()
{
    vec2 p = v_texCoords - 0.5;
    float d = RoundBox(p, u_plate, u_radius);
    float margin = 0.5 - u_plate;
    float wave = dot(v_world, vec2(0.0021, 0.0013));
    float t = u_time*u_speed;

    vec3 color = u_color1.rgb;
    if (u_mode > 1.5)
        color = mix(Hue(t*0.2 - wave + (p.x - p.y)*0.6), vec3(1.0), 0.3);
    else if (u_mode > 0.5)
        color = mix(u_color1.rgb, u_color2.rgb, 0.5 + 0.5*sin((t*0.5 - wave*2.0)*TAU));

    float breath = 1.0 - u_pulse*(0.5 + 0.5*sin(t*0.5*TAU));

    float outside = step(0.0, d);
    float halo = outside*exp(-d/max(u_halo, 0.001))*(1.0 - smoothstep(margin*0.55, margin, d));
    float rim = (1.0 - outside)*smoothstep(-0.07, 0.0, d)*u_rim;
    float face = (1.0 - outside)*u_face;

    float glintAt = fract(t*0.2 + wave)*3.0 - 1.5;
    float glint = (1.0 - outside)*u_glint*smoothstep(0.09, 0.0, abs(p.x + p.y - glintAt));

    float alpha = ((halo + rim)*breath + face + glint)*u_intensity;
    vec3 rgb = mix(color, vec3(1.0), clamp(glint*0.8, 0.0, 1.0));
    gl_FragColor = vec4(rgb, clamp(alpha, 0.0, 1.0))*v_color;
}
