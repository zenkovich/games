#version 300 es
precision highp float;

// A tongue of the flamethrower's fire, added over the picture: narrow at its head, wide and torn by a running noise
// in its tail, white-yellow where it is hot and thick, orange, then dark red at its ragged edges and as it cools. The
// vertex alpha is its heat; u runs across it, v from the head to the tail; the normal holds its seed, whether it is
// stuck licking a surface and its brightness
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_noise;

uniform vec4 u_flame[1]; // x - time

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
    float across = v_texCoords.x;
    float along = v_texCoords.y;
    float seed = v_noise.x*37.0;

    float width = mix(0.45, 1.0, smoothstep(0.0, 0.55, along));
    vec2 shape = vec2(across/width, (along - 0.42)*2.0);
    vec3 q = vec3(across*1.7 + seed, along*2.6 - u_flame[0].x*4.5, seed*0.37 + u_flame[0].x*0.8);
    float n = noise(q)*0.55 + noise(q*2.3 + 4.1)*0.3 + noise(q*5.3 + 9.7)*0.15;

    float body = 1.0 - smoothstep(0.3, 1.0, length(shape) + (n - 0.5)*0.85);
    float heat = clamp(v_color.a, 0.0, 1.0)*body*(0.75 + 0.5*n);

    vec3 color = mix(vec3(0.32, 0.05, 0.02), vec3(1.0, 0.38, 0.06), smoothstep(0.05, 0.4, heat));
    color = mix(color, vec3(1.0, 0.72, 0.26), smoothstep(0.45, 0.8, heat));
    color = mix(color, vec3(1.0, 0.97, 0.82), smoothstep(0.86, 1.0, heat));

    float alpha = body*clamp(v_color.a*1.6, 0.0, 1.0)*v_noise.z;
    o_color = vec4(color, alpha);
}
