#version 300 es
precision highp float;

// The wisps of a tornado's funnel: a running noise cut by a threshold into wind bands with crisp edges, light where
// the band is thick and dark in its gaps. The vertex colour is the shell's tint, its alpha how much of the noise is
// kept (the threshold is 0.98 down to 0 by it): where a shell fades the bands are eaten away. u - how light the bands go, v - opacity of the shell
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_noise;

uniform vec4 u_tornado[1]; // x - how much of the noise is kept, times the vertex alpha, y - softness of their edges, z - lightning flash

out vec4 o_color;

float hash(vec3 p)
{
    p = fract(p*0.3183099 + 0.1);
    p *= 17.0;
    return fract(p.x*p.y*p.z*(p.x + p.y + p.z));
}

float noise(vec3 x)
{
    vec3 i = floor(x);
    vec3 f = fract(x);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(mix(hash(i), hash(i + vec3(1.0, 0.0, 0.0)), f.x),
                   mix(hash(i + vec3(0.0, 1.0, 0.0)), hash(i + vec3(1.0, 1.0, 0.0)), f.x), f.y),
               mix(mix(hash(i + vec3(0.0, 0.0, 1.0)), hash(i + vec3(1.0, 0.0, 1.0)), f.x),
                   mix(hash(i + vec3(0.0, 1.0, 1.0)), hash(i + vec3(1.0, 1.0, 1.0)), f.x), f.y), f.z);
}

void main()
{
    vec3 p = v_noise;
    float n = noise(p)*0.55 + noise(p*2.07 + vec3(7.1, 3.3, 1.7))*0.3 + noise(p*4.3 + vec3(2.9, 8.1, 5.3))*0.15;

    float threshold = mix(0.98, 0.0, clamp(v_color.a*u_tornado[0].x, 0.0, 1.0));
    float soft = u_tornado[0].y;
    float shape = smoothstep(threshold - soft, threshold + soft, n);
    float thick = smoothstep(threshold, threshold + 0.3, n);

    vec3 tint = v_color.rgb;
    vec3 light = tint + (vec3(1.0) - tint)*v_texCoords.x;
    vec3 color = mix(tint*0.62, light, thick);

    // A thin bright lip along the edge of a band, as the stylized wind has
    float lip = shape*(1.0 - smoothstep(threshold + soft, threshold + soft*5.0, n));
    color = mix(color, light, lip*0.7);

    // Thin strands along the contours of the noise, the ribbons of the wind: lit over the bands, wisps in their gaps
    float strand = abs(fract(p.z*0.9 + n*3.1) - 0.5)*2.0;
    float lines = smoothstep(0.8, 0.96, strand)*clamp(v_color.a*1.4, 0.0, 1.0);
    color = mix(color, light*1.08, lines*0.55);
    color = mix(color, vec3(0.8, 0.86, 1.0), u_tornado[0].z*0.55);
    o_color = vec4(color, max(shape, lines*0.55)*v_texCoords.y);
}
