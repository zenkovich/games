#version 300 es
precision highp float;

// The flamethrower's jet, added over the picture: tube shells around the way of the fuel - a hot core, a body and an
// outer skin of ragged tongues - cut by a noise that rides with the fuel and runs ahead of it. The vertex colour: r -
// the shell (0 core, 0.5 body, 1 skin), g - how the surface faces the eye across the jet (its silhouette fades), a -
// the heat. u - around, v - from the nozzle to the front (or from the foot of a tongue to its tip); the normal holds
// the point of the noise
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
    float time = u_flame[0].x;
    float shell = v_color.r;
    float facing = v_color.g;
    float heat = clamp(v_color.a, 0.0, 1.0);
    float along = v_texCoords.y;

    vec3 q = v_noise + vec3(time*0.35, -time*0.25, time*2.4);
    float n = noise(q)*0.55 + noise(q*2.13 + vec3(4.1, 1.7, 7.3))*0.3 + noise(q*4.7 + vec3(9.7, 3.1, 2.3))*0.15;

    // The core is nearly whole, the body torn into tongues, the skin only its ragged licks
    float threshold = mix(mix(0.22, 0.5, shell), mix(0.6, 0.8, shell), 1.0 - heat);
    float density = smoothstep(threshold - 0.1, threshold + 0.12, n);

    float edge = smoothstep(0.0, 0.55, facing);
    float ends = smoothstep(0.0, 0.08, along)*(1.0 - smoothstep(0.72, 1.0, along + (n - 0.5)*0.35));
    float temperature = clamp(heat*(1.02 - shell*0.45)*(0.6 + 0.6*density) + (n - 0.5)*0.2, 0.0, 1.0);

    vec3 color = mix(vec3(0.42, 0.06, 0.02), vec3(1.0, 0.36, 0.05), smoothstep(0.1, 0.42, temperature));
    color = mix(color, vec3(1.0, 0.7, 0.22), smoothstep(0.45, 0.75, temperature));
    color = mix(color, vec3(1.0, 0.95, 0.78), smoothstep(0.82, 1.0, temperature));

    float strength = mix(0.55, 0.42, shell);
    o_color = vec4(color, density*edge*ends*strength*clamp(heat*1.5, 0.0, 1.0));
}
