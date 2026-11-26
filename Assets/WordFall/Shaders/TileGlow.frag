#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Light of selected letter plates: a halo round the plate, a rim along its inner edge, a faint light over its face and
// a passing glint. The quad is the plate grown by the halo margin: u_plate is the plate's half size in the quad's units
// (0.5 - no margin), u_radius its corner. u_mode: 0 - colour 1, 1 - flows between colours 1 and 2, 2 - rainbow.
// The corner colours of the sprite give the point in the quad (red 0..1 left to right, green 0..1 bottom to top - the
// texture coordinates are not used: their vertical flips with the texture's format) and the selected neighbours of the
// plate (blue - bits: 1 left, 2 right, 4 down, 8 up, 16 left-down, 32 right-down, 64 left-up, 128 right-up): plates of a
// group are one shape with one outline - a plate reaches out to its neighbours, diagonal ones meet at the corner, and
// every point is drawn by the plate whose cell is the nearest (u_pitchX, u_pitchY - the cells' pitch in quad units).
// The flow, the rainbow and the glint run in world space, so a group shimmers as one. u_time is seconds wrapped by the
// script every minute: with u_speed 1 every motion makes whole cycles in a minute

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
uniform float u_pitchX;
uniform float u_pitchY;

const float TAU = 6.2831853;

float Bit(float mask, float bit)
{
    return mod(floor(mask/bit), 2.0);
}

float Box(vec2 q, vec2 lo, vec2 hi, float radius)
{
    vec2 d = abs(q - (lo + hi)*0.5) - (hi - lo)*0.5 + radius;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - radius;
}

// The quadrant beyond the plate's corner (q turned into it): where diagonal neighbours meet
float Corner(vec2 q, float from)
{
    vec2 d = vec2(from) - q;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

// 0 when the joined neighbour's cell (offset n in cells) is nearer to the point s than this one's
float Keep(vec2 s, vec2 n, float joined)
{
    return joined > 0.5 ? step(dot(s, s), dot(s - n, s - n)) : 1.0;
}

vec3 Hue(float h)
{
    return clamp(abs(fract(h + vec3(1.0, 2.0/3.0, 1.0/3.0))*6.0 - 3.0) - 1.0, 0.0, 1.0);
}

void main()
{
    vec2 q = v_color.rg - 0.5;
    float mask = floor(v_color.b*255.0 + 0.5);
    float h = u_plate;

    float left = Bit(mask, 1.0), right = Bit(mask, 2.0), down = Bit(mask, 4.0), up = Bit(mask, 8.0);
    float leftDown = Bit(mask, 16.0), rightDown = Bit(mask, 32.0), leftUp = Bit(mask, 64.0), rightUp = Bit(mask, 128.0);
    float d = Box(q, vec2(left > 0.5 ? -4.0 : -h, down > 0.5 ? -4.0 : -h), vec2(right > 0.5 ? 4.0 : h, up > 0.5 ? 4.0 : h), u_radius);
    float knot = h - 0.02;
    if (leftDown > 0.5)
        d = min(d, Corner(-q, knot));
    if (rightDown > 0.5)
        d = min(d, Corner(vec2(q.x, -q.y), knot));
    if (leftUp > 0.5)
        d = min(d, Corner(vec2(-q.x, q.y), knot));
    if (rightUp > 0.5)
        d = min(d, Corner(q, knot));

    float mine = 1.0;
    if (mask > 0.5)
    {
        vec2 s = q/max(vec2(u_pitchX, u_pitchY), 0.01);
        mine = Keep(s, vec2(-1.0, 0.0), left)*Keep(s, vec2(1.0, 0.0), right)*Keep(s, vec2(0.0, -1.0), down)*Keep(s, vec2(0.0, 1.0), up)*
               Keep(s, vec2(-1.0, -1.0), leftDown)*Keep(s, vec2(1.0, -1.0), rightDown)*Keep(s, vec2(-1.0, 1.0), leftUp)*Keep(s, vec2(1.0, 1.0), rightUp);
    }

    float margin = 0.5 - h;
    float wave = dot(v_world, vec2(0.0021, 0.0013));
    float t = u_time*u_speed;

    vec3 color = u_color1.rgb;
    if (u_mode > 1.5)
        color = mix(Hue(t*0.2 + dot(v_world, vec2(0.0016, -0.001))), vec3(1.0), 0.3);
    else if (u_mode > 0.5)
        color = mix(u_color1.rgb, u_color2.rgb, 0.5 + 0.5*sin((t*0.5 - wave*2.0)*TAU));

    float breath = 1.0 - u_pulse*(0.5 + 0.5*sin(t*0.5*TAU));

    float outside = step(0.0, d);
    float halo = outside*exp(-d/max(u_halo, 0.001))*(1.0 - smoothstep(margin*0.55, margin, d));
    float rim = (1.0 - outside)*smoothstep(-0.07, 0.0, d)*u_rim;
    float face = (1.0 - outside)*u_face;

    float band = fract(dot(v_world, vec2(0.0015, 0.0015)) - t*0.2);
    float glint = (1.0 - outside)*u_glint*smoothstep(0.04, 0.0, abs(band - 0.5));

    float alpha = ((halo + rim)*breath + face + glint)*u_intensity*mine;
    vec3 rgb = mix(color, vec3(1.0), clamp(glint*0.8, 0.0, 1.0));
    gl_FragColor = vec4(rgb, clamp(alpha, 0.0, 1.0)*v_color.a);
}
