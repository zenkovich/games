#version 300 es
precision highp float;

// The G-buffer of the castle pieces. The alpha of a vertex tells how burnt the piece is: the wood scorches,
// the char of the char tile creeps over it in patches, its cracks and some coals glow and pulse, ash settles
// at the end. The glow goes to the lighting as the length of the normal: 1 is none, 9 is the brightest
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_normal;
in vec3 v_worldPos;

uniform sampler2D u_texture;
uniform vec4 u_burn[2]; // [0] x - time, y - left of the strip, z - width of a tile, w - the char tile;
                        // [1] x - bottom of the strip, y - its height, z - glow strength

layout(location = 0) out vec4 o_albedo;
layout(location = 1) out vec4 o_normal;
layout(location = 2) out vec4 o_position;

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7)))*43758.5453);
}

// Cells of coal: the distance to the middle of the nearest one and its random
vec2 coal(vec2 p)
{
    vec2 cell = floor(p);
    vec2 inside = fract(p);
    float best = 8.0;
    float id = 0.0;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            vec2 offset = vec2(float(x), float(y));
            vec2 center = offset + 0.15 + 0.7*vec2(hash(cell + offset), hash(cell + offset + 17.3)) - inside;
            float distance = dot(center, center);
            if (distance < best)
            {
                best = distance;
                id = hash(cell + offset + 41.7);
            }
        }
    }

    return vec2(sqrt(best), id);
}

void main()
{
    vec3 albedo = v_color.rgb*texture(u_texture, v_texCoords).rgb;
    float burnt = clamp((1.0 - v_color.a)*1.275, 0.0, 1.0);
    float glow = 0.0;

    if (burnt > 0.003)
    {
        float strip = (v_texCoords.x - u_burn[0].y)/u_burn[0].z;
        float tile = floor(strip);
        vec2 local = vec2(strip - tile, (v_texCoords.y - u_burn[1].x)/u_burn[1].y);
        vec3 charred = texture(u_texture, vec2(v_texCoords.x + (u_burn[0].w - tile)*u_burn[0].z, v_texCoords.y)).rgb;
        float charLuma = dot(charred, vec3(0.299, 0.587, 0.114));
        vec2 cells = coal(local*5.0);

        float patches = cells.y*0.3 + hash(floor(local*vec2(3.0, 2.0)) + tile)*0.2;
        float charAmount = smoothstep(0.0, 0.2, burnt*1.7 - 0.22 - patches);
        vec3 scorched = albedo*mix(vec3(1.0), vec3(0.52, 0.34, 0.22), smoothstep(0.0, 0.35, burnt));
        vec3 color = mix(scorched, charred*0.9, charAmount);

        float ash = smoothstep(0.72, 1.0, burnt);
        color = mix(color, vec3(0.44, 0.42, 0.4)*(0.6 + charLuma*2.0), ash*0.7);

        // Glowing coal: the cracks of the char breathe slowly, waves of heat go over the piece, some coals flicker
        float time = u_burn[0].x;
        float wave = sin(v_worldPos.x*0.013 + sin(v_worldPos.y*0.011)*2.0) + sin(v_worldPos.z*0.017 + v_worldPos.y*0.006);
        float crack = smoothstep(0.12, 0.06, charLuma);
        float hot = smoothstep(0.6, 0.95, cells.y)*smoothstep(0.55, 0.12, cells.x);
        float breathe = 0.5 + 0.5*sin(time*2.1 + wave*2.5 + cells.y*2.0);
        float flicker = 0.65 + 0.35*sin(time*7.3 + cells.y*19.0 + local.x*9.0);
        float heat = smoothstep(0.22, 0.5, burnt)*(1.0 - 0.75*smoothstep(0.82, 1.0, burnt));
        glow = heat*charAmount*(crack*(0.25 + 0.6*breathe) + hot*flicker*(0.4 + 0.4*breathe))*u_burn[1].z;
        albedo = color;
    }

    o_albedo = vec4(albedo, 1.0);
    o_normal = vec4(normalize(v_normal)*(1.0 + clamp(glow, 0.0, 1.0)*8.0), 1.0);
    o_position = vec4(v_worldPos, 1.0);
}
