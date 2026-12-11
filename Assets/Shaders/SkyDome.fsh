#version 300 es
precision highp float;

// The sky on the dome by the direction of its point: the painted sky with its clouds wrapped around the horizon, the
// sun's glow, two rows of distant hills - the far one paler - sinking into the haze of the horizon, which is the color
// of the fog of the scene, so the field melts into them; the far plains under them; graded like the scene
in vec2 v_texCoords;
in vec3 v_direction;

uniform sampler2D u_texture; // The sky panorama: the horizon at its bottom
uniform sampler2D u_hillsTex; // The hills panorama, transparent above them
uniform vec4 u_sky[8]; // [0] xyz - camera, w - radius of the dome; [1] xyz - direction to the sun, w - its glow;
                       // [2] rgb - haze of the horizon, w - degrees of the sky panorama's height;
                       // [3] x - wraps of the sky around, y - of the hills, z - degrees the hills rise to,
                       //     w - degrees they sink below the horizon; [4] rgb - zenith, w - haze over the hills;
                       // [5] the sky's rect: left, top, right, bottom; [6] rgb - tint of the hour, w - overcast;
                       // [7] rgb - the grey of the cloud deck
uniform vec4 u_grade[6];

out vec4 o_color;

const float kPi = 3.14159265;

vec3 skyAt(float heading, float elevation)
{
    float u = fract(heading/(2.0*kPi)*u_sky[3].x);
    float v = clamp(elevation/u_sky[2].w, 0.0, 1.0);
    vec4 rect = u_sky[5];
    vec3 painted = texture(u_texture, vec2(mix(rect.x, rect.z, u), mix(rect.w, rect.y, v*0.995 + 0.002))).rgb*u_sky[6].rgb;
    painted = mix(painted, u_sky[7].rgb*(0.86 + 0.28*dot(painted, vec3(0.33))), u_sky[6].w);
    return mix(painted, u_sky[4].rgb*u_sky[6].rgb, smoothstep(0.85, 1.25, elevation/u_sky[2].w));
}

vec4 hillsAt(float heading, float elevation, float wraps, float shift, float rise)
{
    float sink = u_sky[3].w;
    float v = (elevation + sink)/(rise + sink);
    if (v > 1.0 || v < 0.0)
        return vec4(0.0);

    float u = fract(heading/(2.0*kPi)*wraps + shift);
    vec4 texel = texture(u_hillsTex, vec2(u, v*0.996 + 0.002));
    texel.a *= smoothstep(0.0, 0.18, v);
    return texel;
}

float hash1(float x)
{
    return fract(sin(x*127.1)*43758.5453);
}

float noise1(float x)
{
    float i = floor(x);
    float f = fract(x);
    return mix(hash1(i), hash1(i + 1.0), f*f*(3.0 - 2.0*f));
}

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
    vec3 direction = normalize(v_direction);
    float heading = v_texCoords.x*2.0*kPi;
    float elevation = v_texCoords.y;

    vec3 haze = u_sky[2].rgb;
    // The haze over the land, greener and darker than the sky's: the far field, the plains and the feet of the hills
    vec3 landHaze = haze*vec3(0.83, 0.94, 0.85);
    vec3 color = skyAt(heading, max(elevation, 0.0));
    color = mix(color, haze, (1.0 - smoothstep(0.0, 9.0, elevation))*0.55 + (1.0 - smoothstep(0.0, 2.5, elevation))*0.35);

    float toSun = max(dot(direction, normalize(u_sky[1].xyz)), 0.0);
    color += vec3(1.0, 0.86, 0.62)*(pow(toSun, 6.0)*0.22 + pow(toSun, 60.0)*0.35)*u_sky[1].w*(1.0 - u_sky[6].w*0.7);

    vec4 far = hillsAt(heading + 1.3, elevation, u_sky[3].y*1.7, 0.37, u_sky[3].z*0.7);
    vec3 hillLight = mix(vec3(1.0), u_sky[6].rgb, 0.5);
    color = mix(color, mix(far.rgb*hillLight, haze, 0.62), far.a);
    vec4 near = hillsAt(heading, elevation, u_sky[3].y, 0.0, u_sky[3].z);
    float feet = 1.0 - smoothstep(-u_sky[3].w, u_sky[3].z*0.45, elevation);
    float hillsHaze = mix(mix(u_sky[4].w, 0.7, u_sky[6].w), 0.62, feet);
    color = mix(color, mix(near.rgb*hillLight, mix(haze, landHaze, feet), hillsHaze), near.a);

    float below = smoothstep(0.4, -0.6, elevation);
    if (below > 0.0)
    {
        float patches = noise1(heading*18.0)*0.6 + noise1(heading*61.0 + 3.0)*0.4;
        vec3 land = mix(vec3(0.3, 0.46, 0.27), vec3(0.42, 0.55, 0.32), patches);
        vec3 farHaze = mix(haze, haze*vec3(0.8, 0.93, 0.82), 0.7);
        vec3 plains = mix(mix(landHaze, farHaze, smoothstep(-0.5, -6.0, elevation)), land, smoothstep(-0.5, -8.0, elevation)*0.3);
        color = mix(color, plains, below*(1.0 - near.a));
    }

    o_color = vec4(grade(color), 1.0);
}
