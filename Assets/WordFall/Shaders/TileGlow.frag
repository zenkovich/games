#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Light of selected letter plates: a halo round the plate, a rim along its inner edge, a faint light over its face and
// a passing glint. The quad is the plate grown by the halo margin: u_plate is the plate's half size in the quad's units
// (0.5 - no margin), u_radius its corner. u_mode: 0 - colour 1, 1 - flows between colours 1 and 2, 2 - rainbow; the
// flow and the rainbow follow two octaves of Perlin noise in world space (u_noiseScale), so a group shimmers as one.
// The corner colours of the sprite give the point in the quad (red 0..1 left to right, green 0..1 bottom to top - the
// texture coordinates' vertical flips with the texture's format) and the selected neighbours of the plate (blue - bits:
// 1 left, 2 right, 4 down, 8 up, 16 left-down, 32 right-down, 64 left-up, 128 right-up). Every plate builds the group's
// shape from the same pieces - the plates, bridges over the gaps between side neighbours, the crossings of the gaps
// with concave corners rounded by u_fillet and necks of half width u_neck between diagonal plates - and draws the
// points nearest to its cell (u_pitchX, u_pitchY - the cells' pitch in quad units), so the group has one
// outline. A layer whose texture rectangle is shifted by a texture's width (u >= 1) is the bounce of a rising light:
// its outline swells by u_bounce times its opacity. u_time is seconds wrapped by the script every minute: with
// u_speed 1 every motion makes whole cycles in a minute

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
uniform float u_bounce;
uniform float u_noiseScale;
uniform float u_fillet;
uniform float u_neck;

const float TAU = 6.2831853;

float Bit(float mask, float bit)
{
    return mod(floor(mask/bit), 2.0);
}

float Rect(vec2 q, vec2 lo, vec2 hi)
{
    vec2 d = abs(q - (lo + hi)*0.5) - (hi - lo)*0.5;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

float Plate(vec2 q)
{
    vec2 d = abs(q) - vec2(u_plate - u_radius);
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - u_radius;
}

// A concave corner of the group at c whose notch opens towards n, rounded by u_fillet: near the corner the shape is
// everything but the notch, and the notch is the quadrant moved in by u_fillet and grown by it - so the distance is
// u_fillet minus the distance to that quadrant, the arc included; limited to a frame round the corner that lies inside
// the group's arms everywhere but on the notch's side
float Fillet(vec2 a, vec2 c, vec2 n)
{
    vec2 u = (a - c)*n;
    vec2 w = vec2(u_fillet) - u;
    float quadrant = length(max(w, 0.0)) + min(max(w.x, w.y), 0.0);
    return max(u_fillet - quadrant, Rect(u, vec2(-0.15), vec2(u_fillet)));
}

// Two plates joined only across the corner: a capsule between the centres of their corners' arcs (half width u_neck),
// blended into both
float Neck(vec2 a, vec2 pitch)
{
    vec2 from = vec2(u_plate - u_radius);
    vec2 along = pitch - 2.0*from;
    float t = clamp(dot(a - from, along)/dot(along, along), 0.0, 1.0);
    float capsule = length(a - from - along*t) - u_neck;
    float plates = min(Plate(a), Plate(a - pitch));
    float k = 0.06;
    float blend = max(k - abs(plates - capsule), 0.0)/k;
    return min(plates, capsule) - blend*blend*k*0.25;
}

// The crossing of the gaps at the plate's corner s (a - the point turned into that corner): filled when all four of its
// cells are selected (the piece reaches the cells' centres, so its seams lie deep inside the shape), rounded when three
// are - the concave corner sits where the two arms' edges meet -, a neck when only the diagonal pair is
float Crossing(vec2 q, vec2 s, float sideX, float sideY, float diag, vec2 pitch)
{
    vec2 a = q*s;
    float h = u_plate;
    if (sideX*sideY*diag > 0.5)
        return Rect(a, vec2(0.0), pitch);
    if (sideX*sideY > 0.5)
        return Fillet(a, vec2(h), vec2(1.0));
    if (sideX*diag > 0.5)
        return Fillet(a, vec2(pitch.x - h, h), vec2(-1.0, 1.0));
    if (sideY*diag > 0.5)
        return Fillet(a, vec2(h, pitch.y - h), vec2(1.0, -1.0));
    if (diag > 0.5)
        return Neck(a, pitch);
    return 10.0;
}

// 0 when the joined neighbour's cell (offset n in cells) is nearer to the point s than this one's
float Keep(vec2 s, vec2 n, float joined)
{
    return joined > 0.5 ? step(dot(s, s), dot(s - n, s - n)) : 1.0;
}

vec2 Hash2(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx)*vec3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.xx + p3.yz)*p3.zy)*2.0 - 1.0;
}

float Perlin(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f*f*f*(f*(f*6.0 - 15.0) + 10.0);
    float a = dot(Hash2(i), f);
    float b = dot(Hash2(i + vec2(1.0, 0.0)), f - vec2(1.0, 0.0));
    float c = dot(Hash2(i + vec2(0.0, 1.0)), f - vec2(0.0, 1.0));
    float d = dot(Hash2(i + vec2(1.0, 1.0)), f - vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

vec3 Hue(float h)
{
    return clamp(abs(fract(h + vec3(1.0, 2.0/3.0, 1.0/3.0))*6.0 - 3.0) - 1.0, 0.0, 1.0);
}

void main()
{
    if (v_color.a < 0.004)
        discard;

    vec2 q = v_color.rg - 0.5;
    float mask = floor(v_color.b*255.0 + 0.5);
    vec2 pitch = vec2(u_pitchX, u_pitchY);
    float bounce = step(0.5, v_texCoords.x - v_color.r);
    float level = v_color.a;

    float left = Bit(mask, 1.0), right = Bit(mask, 2.0), down = Bit(mask, 4.0), up = Bit(mask, 8.0);
    float leftDown = Bit(mask, 16.0), rightDown = Bit(mask, 32.0), leftUp = Bit(mask, 64.0), rightUp = Bit(mask, 128.0);

    float d = Plate(q);
    if (left > 0.5)
        d = min(d, min(Plate(q + vec2(pitch.x, 0.0)), Rect(q, vec2(-pitch.x, -u_plate), vec2(0.0, u_plate))));
    if (right > 0.5)
        d = min(d, min(Plate(q - vec2(pitch.x, 0.0)), Rect(q, vec2(0.0, -u_plate), vec2(pitch.x, u_plate))));
    if (down > 0.5)
        d = min(d, min(Plate(q + vec2(0.0, pitch.y)), Rect(q, vec2(-u_plate, -pitch.y), vec2(u_plate, 0.0))));
    if (up > 0.5)
        d = min(d, min(Plate(q - vec2(0.0, pitch.y)), Rect(q, vec2(-u_plate, 0.0), vec2(u_plate, pitch.y))));
    if (leftDown > 0.5)
        d = min(d, Plate(q + pitch));
    if (rightDown > 0.5)
        d = min(d, Plate(q + vec2(-pitch.x, pitch.y)));
    if (leftUp > 0.5)
        d = min(d, Plate(q + vec2(pitch.x, -pitch.y)));
    if (rightUp > 0.5)
        d = min(d, Plate(q - pitch));
    if (left*leftUp > 0.5)
        d = min(d, Rect(q, vec2(-pitch.x - u_plate, 0.0), vec2(-pitch.x + u_plate, pitch.y)));
    if (left*leftDown > 0.5)
        d = min(d, Rect(q, vec2(-pitch.x - u_plate, -pitch.y), vec2(-pitch.x + u_plate, 0.0)));
    if (right*rightUp > 0.5)
        d = min(d, Rect(q, vec2(pitch.x - u_plate, 0.0), vec2(pitch.x + u_plate, pitch.y)));
    if (right*rightDown > 0.5)
        d = min(d, Rect(q, vec2(pitch.x - u_plate, -pitch.y), vec2(pitch.x + u_plate, 0.0)));
    if (up*leftUp > 0.5)
        d = min(d, Rect(q, vec2(-pitch.x, pitch.y - u_plate), vec2(0.0, pitch.y + u_plate)));
    if (up*rightUp > 0.5)
        d = min(d, Rect(q, vec2(0.0, pitch.y - u_plate), vec2(pitch.x, pitch.y + u_plate)));
    if (down*leftDown > 0.5)
        d = min(d, Rect(q, vec2(-pitch.x, -pitch.y - u_plate), vec2(0.0, -pitch.y + u_plate)));
    if (down*rightDown > 0.5)
        d = min(d, Rect(q, vec2(0.0, -pitch.y - u_plate), vec2(pitch.x, -pitch.y + u_plate)));
    d = min(d, Crossing(q, vec2(-1.0, -1.0), left, down, leftDown, pitch));
    d = min(d, Crossing(q, vec2(1.0, -1.0), right, down, rightDown, pitch));
    d = min(d, Crossing(q, vec2(-1.0, 1.0), left, up, leftUp, pitch));
    d = min(d, Crossing(q, vec2(1.0, 1.0), right, up, rightUp, pitch));

    float mine = 1.0;
    if (mask > 0.5)
    {
        vec2 s = q/max(pitch, 0.01);
        mine = Keep(s, vec2(-1.0, 0.0), left)*Keep(s, vec2(1.0, 0.0), right)*Keep(s, vec2(0.0, -1.0), down)*Keep(s, vec2(0.0, 1.0), up)*
               Keep(s, vec2(-1.0, -1.0), leftDown)*Keep(s, vec2(1.0, -1.0), rightDown)*Keep(s, vec2(-1.0, 1.0), leftUp)*Keep(s, vec2(1.0, 1.0), rightUp);
    }

    float t = u_time*u_speed;
    vec2 drift = vec2(cos(t*TAU/30.0), sin(t*TAU/30.0))*2.0;
    vec2 np = v_world*u_noiseScale;
    float noise = Perlin(np + drift) + 0.5*Perlin(np*2.0 - drift.yx*1.5);

    vec3 color = u_color1.rgb;
    if (u_mode > 1.5)
        color = mix(Hue(t/30.0 + noise*0.6), vec3(1.0), 0.3);
    else if (u_mode > 0.5)
        color = mix(u_color1.rgb, u_color2.rgb, clamp(0.5 + noise*0.9, 0.0, 1.0));

    float breath = 1.0 - u_pulse*(0.5 + 0.5*sin(t*0.5*TAU));

    float margin = 0.5 - u_plate;
    float fade = 1.0 - smoothstep(margin*0.55, margin, d);
    d -= bounce*u_bounce*level;
    float outside = step(0.0, d);
    float halo = outside*exp(-d/max(u_halo, 0.001))*fade*(1.0 + 0.15*noise);
    float rim = (1.0 - outside)*smoothstep(-0.18*u_plate, 0.0, d)*u_rim;
    float face = (1.0 - outside)*u_face*(1.0 - bounce);

    float band = fract(dot(v_world, vec2(0.0015, 0.0015)) - t*0.2);
    float glint = (1.0 - outside)*(1.0 - bounce)*u_glint*smoothstep(0.04, 0.0, abs(band - 0.5));

    float alpha = ((halo + rim)*breath + face + glint)*u_intensity*mine;
    vec3 rgb = mix(color, vec3(1.0), clamp(glint*0.8 + bounce*0.35*level, 0.0, 1.0));
    gl_FragColor = vec4(rgb, clamp(alpha, 0.0, 1.0)*mix(level, min(level*level*1.4, 1.0), bounce));
}
