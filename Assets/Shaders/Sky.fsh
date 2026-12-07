precision highp float;

// The background around the camera by the direction of every pixel: the painted sky with its clouds wrapped around
// the horizon, the sun's glow, two rows of distant hills and mountains - the far one paler - sinking into the haze of
// the horizon, which is the color of the fog of the scene, so the field melts into them
varying vec4 v_color;
varying vec2 v_texCoords;

uniform sampler2D u_texture;    // The sky panorama: the horizon at its bottom
uniform sampler2D u_normalsTex; // The hills panorama, transparent above them

uniform vec4 u_sky[10]; // [0] xyz - forward of the camera, w - read upside down;
                       // [1] xyz - right by the half width of the view; [2] xyz - up by the half height;
                       // [3] xyz - direction to the sun, w - its glow;
                       // [4] rgb - haze of the horizon (the fog), w - degrees of the sky panorama's height;
                       // [5] x - wraps of the sky around, y - of the hills, z - degrees the hills rise to,
                       //     w - degrees they sink below the horizon;
                       // [6] rgb - zenith, w - haze over the hills; [7] the sky's rect: left, top, right, bottom;
                       // [8] rgb - tint of the hour, w - overcast; [9] rgb - the grey of the cloud deck

const float kPi = 3.14159265;

vec3 skyAt(float heading, float elevation)
{
    float u = fract(heading/(2.0*kPi)*u_sky[5].x);
    float v = clamp(elevation/u_sky[4].w, 0.0, 1.0);
    vec4 rect = u_sky[7];
    vec3 painted = texture2D(u_texture, vec2(mix(rect.x, rect.z, u), mix(rect.w, rect.y, v*0.995 + 0.002))).rgb*u_sky[8].rgb;
    painted = mix(painted, u_sky[9].rgb*(0.86 + 0.28*dot(painted, vec3(0.33))), u_sky[8].w);
    return mix(painted, u_sky[6].rgb*u_sky[8].rgb, smoothstep(0.85, 1.25, elevation/u_sky[4].w));
}

vec4 hillsAt(float heading, float elevation, float wraps, float shift, float rise)
{
    float sink = u_sky[5].w;
    float v = (elevation + sink)/(rise + sink);
    if (v > 1.0 || v < 0.0)
        return vec4(0.0);

    float u = fract(heading/(2.0*kPi)*wraps + shift);
    vec4 texel = texture2D(u_normalsTex, vec2(u, v*0.996 + 0.002));
    texel.a *= smoothstep(0.0, 0.18, v);
    return texel;
}

float hash(float x)
{
    return fract(sin(x*127.1)*43758.5453);
}

float noise(float x)
{
    float i = floor(x);
    float f = fract(x);
    return mix(hash(i), hash(i + 1.0), f*f*(3.0 - 2.0*f));
}

void main()
{
    vec2 ndc = v_texCoords*2.0 - 1.0;
    if (u_sky[0].w > 0.5)
        ndc.y = -ndc.y;

    vec3 direction = normalize(u_sky[0].xyz + u_sky[1].xyz*ndc.x + u_sky[2].xyz*ndc.y);
    float heading = atan(direction.x, direction.y);
    float elevation = degrees(asin(clamp(direction.z, -1.0, 1.0)));

    vec3 haze = u_sky[4].rgb;
    vec3 color = skyAt(heading, max(elevation, 0.0));

    // The haze thickens down to the horizon
    color = mix(color, haze, (1.0 - smoothstep(0.0, 9.0, elevation))*0.55);

    // The sun's glow: wide and soft, a brighter heart around it
    float toSun = max(dot(direction, normalize(u_sky[3].xyz)), 0.0);
    color += vec3(1.0, 0.86, 0.62)*(pow(toSun, 6.0)*0.22 + pow(toSun, 60.0)*0.35)*u_sky[3].w*(1.0 - u_sky[8].w*0.7);

    // Two rows of hills: the far one smaller, paler and turned, the near one over it
    vec4 far = hillsAt(heading + 1.3, elevation, u_sky[5].y*1.7, 0.37, u_sky[5].z*0.7);
    vec3 hillLight = mix(vec3(1.0), u_sky[8].rgb, 0.5);
    color = mix(color, mix(far.rgb*hillLight, haze, 0.62), far.a);
    vec4 near = hillsAt(heading, elevation, u_sky[5].y, 0.0, u_sky[5].z);
    // The feet of the hills sink into the haze the far land sinks into
    float hillsHaze = mix(mix(u_sky[6].w, 0.7, u_sky[8].w), 0.9, 1.0 - smoothstep(-u_sky[5].w, u_sky[5].z*0.45, elevation));
    color = mix(color, mix(near.rgb*hillLight, haze, hillsHaze), near.a);

    // Under the hills the far plains and woods, sinking into the haze towards the horizon
    float below = smoothstep(0.4, -0.6, elevation);
    if (below > 0.0)
    {
        float patches = noise(heading*18.0)*0.6 + noise(heading*61.0 + 3.0)*0.4;
        vec3 land = mix(vec3(0.3, 0.46, 0.27), vec3(0.42, 0.55, 0.32), patches);
        vec3 farHaze = mix(haze, haze*vec3(0.8, 0.93, 0.82), 0.7);
        vec3 plains = mix(farHaze, land, smoothstep(-0.5, -8.0, elevation)*0.3);
        color = mix(color, plains, below*(1.0 - near.a));
    }

    gl_FragColor = vec4(color, 1.0);
}
