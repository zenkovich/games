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

const vec3 kLuma = vec3(0.299, 0.587, 0.114);

// Hot colors - fire, explosions, sparks - and the near white glow; the sky and the white walls do not
float heat(vec3 c)
{
    float luma = dot(c, kLuma);
    float warm = max(c.r - c.b*0.85, 0.0)*luma*2.2;
    float white = max(luma - 0.94, 0.0)*5.0;
    return warm + white;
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

    vec3 color = scene + glow*u_post[0].w;
    float luma = dot(color, kLuma);
    color = mix(vec3(luma), color, u_post[1].z);
    color = (color - 0.5)*u_post[1].w + 0.5 + u_post[2].w;
    color *= mix(u_post[2].rgb, u_tint[0].rgb, smoothstep(0.1, 0.9, luma));
    gl_FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
