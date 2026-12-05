precision highp float;

varying vec4 v_color;
varying vec2 v_texCoords;

uniform sampler2D u_texture;      // G-buffer albedo
uniform sampler2D u_normalsTex;   // G-buffer world normals, alpha 0 where nothing was drawn
uniform sampler2D u_positionsTex; // G-buffer world positions
uniform sampler2D u_shadowMap;    // Depth along the light: r + g/1024

uniform vec4 u_sun[2];      // [0] xyz - direction to the sun, w - wrap; [1] rgb - color by intensity
uniform vec4 u_ambient[2];  // [0] rgb - light of the sky; [1] rgb - light of the ground, w - rim
uniform vec4 u_shadowVP[4]; // View-projection of the light by columns
uniform vec4 u_shadow[3];   // [0] xyz - direction the light goes, w - depth the map starts from;
                            // [1] x - one over the depth range, y - bias, z - normal offset, w - blur radius;
                            // [2] x - shadows on, y - strength, z - read upside down
uniform vec4 u_view[2];     // [0] xyz - camera position, w - fog start; [1] rgb - fog color, w - fog end
uniform vec4 u_aim[3];      // [0] xyz - aimed point, w - radius; [1] xyz - direction of the shot, w - depth;
                            // [2] rgb - color, w - opacity
uniform vec4 u_misc[2];     // [0] x - time, y - debug view, z - ground patches, w - their size;
                            // [1] x - fog max, y - spin of the mark, z - pulses of the mark

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7)))*43758.5453);
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f*f*(3.0 - 2.0*f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

vec2 shadowUV(vec3 position)
{
    mat4 vp = mat4(u_shadowVP[0], u_shadowVP[1], u_shadowVP[2], u_shadowVP[3]);
    vec4 clip = vp*vec4(position, 1.0);
    vec2 ndc = clip.xy/clip.w;
    return vec2(ndc.x*0.5 + 0.5, u_shadow[2].z > 0.5 ? 0.5 + ndc.y*0.5 : 0.5 - ndc.y*0.5);
}

float readDepth(vec2 uv)
{
    vec4 texel = texture2D(u_shadowMap, uv);
    return texel.r + texel.g/1024.0;
}

// Share of the sun that gets to the point: twelve looks around it in a disk turned differently in every
// pixel, which blurs the edge of the shadow into a soft one
float sunShare(vec3 position, vec3 normal, float facing)
{
    if (u_shadow[2].x < 0.5)
        return 1.0;

    vec3 shifted = position + normal*u_shadow[1].z*(1.5 - facing);
    vec2 uv = shadowUV(shifted);
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0)
        return 1.0;

    float depth = (dot(shifted, u_shadow[0].xyz) - u_shadow[0].w)*u_shadow[1].x - u_shadow[1].y;
    float turn = hash(gl_FragCoord.xy)*6.2831853;

    float lit = 0.0;
    for (int i = 0; i < 12; i++)
    {
        float angle = float(i)*2.3999632 + turn;
        float reach = sqrt((float(i) + 0.5)/12.0)*u_shadow[1].w;
        lit += depth > readDepth(uv + vec2(cos(angle), sin(angle))*reach) ? 0.0 : 1.0;
    }

    return lit/12.0;
}

// The aim mark projected along the shot on whatever is around the aimed point: a ring, four ticks
// turning inside it, waves running out of the middle and a dot in it
float aimMark(vec3 position)
{
    if (u_aim[2].w <= 0.0)
        return 0.0;

    vec3 direction = u_aim[1].xyz;
    vec3 delta = position - u_aim[0].xyz;
    float along = dot(delta, direction);
    float soak = 1.0 - smoothstep(0.5, 1.0, abs(along)/u_aim[1].w);
    if (soak <= 0.0)
        return 0.0;

    vec3 across = delta - direction*along;
    float r = length(across)/u_aim[0].w;
    if (r > 1.1)
        return 0.0;

    vec3 side = normalize(abs(direction.z) < 0.95 ? cross(direction, vec3(0.0, 0.0, 1.0)) : cross(direction, vec3(1.0, 0.0, 0.0)));
    vec3 up = cross(side, direction);
    float time = u_misc[0].x;
    float angle = atan(dot(across, up), dot(across, side)) + time*u_misc[1].y;

    float ring = smoothstep(0.83, 0.88, r)*(1.0 - smoothstep(0.96, 1.01, r));
    float ticks = smoothstep(0.5, 0.55, r)*(1.0 - smoothstep(0.72, 0.77, r))*smoothstep(0.86, 0.94, cos(angle*4.0));
    float wave = fract(time*u_misc[1].z);
    float pulse = (1.0 - smoothstep(0.0, 0.05, abs(r - wave*0.85)))*(1.0 - wave);
    float center = 1.0 - smoothstep(0.09, 0.14, r);
    float fill = (1.0 - smoothstep(0.9, 0.98, r))*0.16;

    return clamp(max(max(ring, ticks), max(max(pulse, center), fill)), 0.0, 1.0)*soak*u_aim[2].w;
}

void main()
{
    vec4 albedo = texture2D(u_texture, v_texCoords);
    vec4 normalSample = texture2D(u_normalsTex, v_texCoords);

    // Nothing was drawn here: the backdrop shows through
    if (normalSample.a < 0.5)
    {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 0.0);
        return;
    }

    vec3 normal = normalize(normalSample.xyz);
    vec3 position = texture2D(u_positionsTex, v_texCoords).xyz;
    vec3 base = albedo.rgb;

    if (u_misc[0].z > 0.0 && normal.z > 0.9 && position.z < 8.0)
    {
        float patches = noise(position.xy/u_misc[0].w)*0.65 + noise(position.xy/(u_misc[0].w*0.3))*0.35;
        base *= 1.0 + (patches - 0.5)*2.0*u_misc[0].z;
    }

    float facing = dot(normal, u_sun[0].xyz);
    float diffuse = clamp((facing + u_sun[0].w)/(1.0 + u_sun[0].w), 0.0, 1.0);
    float sun = sunShare(position, normal, clamp(facing, 0.0, 1.0));
    float shadow = mix(1.0, sun, u_shadow[2].y);

    vec3 sky = mix(u_ambient[1].rgb, u_ambient[0].rgb, normal.z*0.5 + 0.5);
    vec3 toCamera = normalize(u_view[0].xyz - position);
    float rim = pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 3.0)*u_ambient[1].w;

    vec3 light = sky*(0.8 + 0.2*sun) + u_sun[1].rgb*diffuse*shadow + u_ambient[0].rgb*rim;
    vec3 color = base*light;

    float distance = length(u_view[0].xyz - position);
    float fog = clamp((distance - u_view[0].w)/max(u_view[1].w - u_view[0].w, 1.0), 0.0, 1.0)*u_misc[1].x;
    color = mix(color, u_view[1].rgb, fog);
    color = mix(color, u_aim[2].rgb, aimMark(position));

    int view = int(u_misc[0].y + 0.5);
    if (view == 1)
        color = albedo.rgb;
    else if (view == 2)
        color = normal*0.5 + 0.5;
    else if (view == 3)
        color = vec3(sun);
    else if (view == 4)
        color = fract(position/500.0);
    else if (view == 5)
        color = vec3(readDepth(v_texCoords));

    gl_FragColor = vec4(color, 1.0);
}
