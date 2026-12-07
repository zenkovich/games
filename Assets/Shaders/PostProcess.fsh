precision highp float;

varying vec4 v_color;
varying vec2 v_texCoords;

uniform sampler2D u_texture;    // The source of the step
uniform sampler2D u_normalsTex; // The glow, for the last step

uniform vec4 u_post[3]; // [0] xy - texel of the source, z - step: 0 hot parts, 1 blur along x, 2 along y, 3 grading,
                        //     w - glow strength, below zero shows the glow alone;
                        // [1] x - threshold, y - softness, z - saturation, w - contrast; [2] rgb - shadow tint, w - brightness
uniform vec4 u_tint[2]; // [0] rgb - highlight tint; [1] rgb - glow tint
uniform vec4 u_shock[2]; // Rings of explosions: xy - the middle in pixels of the frame, z - radius in pixels, w - strength
uniform vec4 u_grade[3]; // [0] x - exposure, y - the S of the tones, z - lift of the blacks; [1] rgb - tint of the
                         // middle tones, w - its strength; [2] rgb - color of the lifted blacks

const vec3 kLuma = vec3(0.299, 0.587, 0.114);

// Only the hottest and brightest glow: fire, explosions, sparks, the glint of the sun; the lit walls, the roofs, the
// grass and the clouds do not
float heat(vec3 c)
{
    float luma = dot(c, kLuma);
    float warm = max(c.r - c.b, 0.0)*smoothstep(0.8, 0.97, luma)*2.2;
    float white = smoothstep(0.965, 1.0, min(min(c.r, c.g), c.b));
    return warm + white*0.5;
}

// The grading of a film: a soft S of the tones with a gentle shoulder, the colors a little faded, cool shadows and
// warm lights, lifted blacks
vec3 grade(vec3 color)
{
    color *= u_grade[0].x;
    vec3 x = clamp(color, 0.0, 1.0);
    vec3 s = x*x*(3.0 - 2.0*x);
    vec3 shoulder = 1.0 - (1.0 - x)*(1.0 - x);
    x = mix(x, mix(s, shoulder, smoothstep(0.45, 1.0, x)), u_grade[0].y);
    float luma = dot(x, kLuma);
    x = mix(vec3(luma), x, u_post[1].z);
    x = (x - 0.5)*u_post[1].w + 0.5 + u_post[2].w;
    x *= mix(u_post[2].rgb, u_tint[0].rgb, smoothstep(0.05, 0.85, luma));
    x = mix(x, x*u_grade[1].rgb, u_grade[1].w);
    return x*(1.0 - u_grade[0].z) + u_grade[2].rgb*u_grade[0].z;
}

void main()
{
    int stage = int(u_post[0].z + 0.5);
    vec2 texel = u_post[0].xy;

    if (stage == 0)
    {
        vec3 sum = vec3(0.0);
        sum += texture2D(u_texture, v_texCoords + texel*vec2(-0.75, -0.75)).rgb;
        sum += texture2D(u_texture, v_texCoords + texel*vec2(0.75, -0.75)).rgb;
        sum += texture2D(u_texture, v_texCoords + texel*vec2(-0.75, 0.75)).rgb;
        sum += texture2D(u_texture, v_texCoords + texel*vec2(0.75, 0.75)).rgb;
        vec3 color = sum*0.25;
        float glow = smoothstep(u_post[1].x, u_post[1].x + u_post[1].y, heat(color));
        gl_FragColor = vec4(color*glow, 1.0);
        return;
    }

    if (stage == 1 || stage == 2)
    {
        vec2 direction = stage == 1 ? vec2(texel.x, 0.0) : vec2(0.0, texel.y);
        vec3 sum = texture2D(u_texture, v_texCoords).rgb*0.2270270;
        sum += texture2D(u_texture, v_texCoords + direction*1.3846154).rgb*0.3162162;
        sum += texture2D(u_texture, v_texCoords - direction*1.3846154).rgb*0.3162162;
        sum += texture2D(u_texture, v_texCoords + direction*3.2307692).rgb*0.0702703;
        sum += texture2D(u_texture, v_texCoords - direction*3.2307692).rgb*0.0702703;
        gl_FragColor = vec4(sum, 1.0);
        return;
    }

    // The rings push the picture out at their front and pull it in behind, with a faint bright edge
    vec2 pixel = v_texCoords/texel;
    vec2 shift = vec2(0.0);
    float edge = 0.0;
    for (int i = 0; i < 2; i++)
    {
        vec4 wave = u_shock[i];
        if (wave.w <= 0.0)
            continue;

        vec2 away = pixel - wave.xy;
        float distance = length(away);
        float band = wave.z*0.22 + 6.0;
        float x = (distance - wave.z)/band;
        float bell = exp(-x*x);
        shift -= away/max(distance, 1.0)*wave.w*x*bell*2.0;
        edge += bell*wave.w*0.004;
    }

    vec2 uv = v_texCoords + shift*texel;
    vec3 scene = texture2D(u_texture, uv).rgb*(1.0 + edge);
    vec3 glow = texture2D(u_normalsTex, uv).rgb*u_tint[1].rgb;
    if (u_post[0].w < 0.0)
    {
        gl_FragColor = vec4(glow*-u_post[0].w, 1.0);
        return;
    }

    gl_FragColor = vec4(clamp(grade(scene + glow*u_post[0].w), 0.0, 1.0), 1.0);
}
