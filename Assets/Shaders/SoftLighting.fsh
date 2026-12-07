precision highp float;

varying vec4 v_color;
varying vec2 v_texCoords;

uniform sampler2D u_texture;      // G-buffer albedo
uniform sampler2D u_normalsTex;   // G-buffer world normals, alpha 0 where nothing was drawn; a longer one glows
uniform sampler2D u_positionsTex; // G-buffer world positions
uniform sampler2D u_shadowMap;    // Depth along the light: r + g/1024

uniform vec4 u_sun[2];      // [0] xyz - direction to the sun, w - wrap; [1] rgb - color by intensity
uniform vec4 u_skyLight[2];  // [0] rgb - light of the sky; [1] rgb - light of the ground, w - rim
uniform vec4 u_shadowVP[4]; // View-projection of the light by columns
uniform vec4 u_shadow[3];   // [0] xyz - direction the light goes, w - depth the map starts from;
                            // [1] x - one over the depth range, y - bias, z - normal offset, w - blur radius;
                            // [2] x - shadows on, y - strength, z - read upside down
uniform vec4 u_view[2];     // [0] xyz - camera position, w - fog start; [1] rgb - fog color, w - fog end
uniform vec4 u_aim[3];      // [0] xyz - aimed point, w - radius; [1] xyz - direction of the shot, w - depth;
                            // [2] rgb - color, w - opacity
uniform vec4 u_misc[2];     // [0] x - time, y - debug view, z - ground patches, w - their size;
                            // [1] x - fog max, y - spin of the mark, z - pulses of the mark
uniform vec4 u_glow[12];    // Four lights of explosions and fires, three vectors each: xyz - position, w - reach;
                            // rgb - color by strength; x - the moment it flared, y - how long, a moment below zero flickers
uniform vec4 u_extra[3];    // [0] x - water level, y - water on, z - shading of the corners, w - ripple size;
                            // [1] xy - texel of the frame, z - focal length in pixels, w - reach of the corner shading;
                            // [2] rgb - deep water
uniform vec4 u_look[2];     // [0] x - cloud shadows, y - one over their size, zw - their speed;
                            // [1] x - soft shine of the sun, y - shore foam, zw - where the land sinks into the horizon
uniform vec4 u_scorch[12];  // Six scorches of the explosions, two vectors each: xyz - the middle, w - radius;
                            // x - darkness, y - seed of the ragged edge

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

    // Beyond the far side of the map nothing was drawn: lit, not a dark slab over the far field
    if (depth > 0.995)
        return 1.0;

    // As many looks as the quality allows; a few of them turned in every pixel would only make grain. They go from the
    // outer ring in: where its four looks agree the point is clear of a shadow's edge, the inner ones would repeat them
    float looks = clamp(u_shadow[2].w, 1.0, 12.0);
    float turn = (looks < 6.0 ? 0.4 : hash(gl_FragCoord.xy)*6.2831853) + (looks - 1.0)*2.3999632;
    vec2 dir = vec2(cos(turn), sin(turn));
    float lit = 0.0;
    float taken = 0.0;
    for (int i = 0; i < 12; i++)
    {
        if (taken >= looks || (taken == 4.0 && looks > 4.0 && (lit == 0.0 || lit == 4.0)))
            break;

        float reach = sqrt((looks - taken - 0.5)/looks)*u_shadow[1].w;
        lit += depth > readDepth(uv + dir*reach) ? 0.0 : 1.0;
        taken += 1.0;

        // The golden angle back: the next look in without a sine of its own
        dir = vec2(dir.x*-0.7373688 + dir.y*0.6754903, dir.x*-0.6754903 - dir.y*0.7373688);
    }

    return lit/taken;
}

// How open the point is to the sky: six looks at the positions around it in the frame, a neighbour standing
// over the surface darkens it
float openness(vec2 uv, vec3 position, vec3 normal, float distance)
{
    if (u_extra[0].z <= 0.0)
        return 1.0;

    // A fixed pattern turned by a 2x2 dither: no grain, and the looks still cover the circle
    float pixels = clamp(u_extra[1].w*u_extra[1].z/max(distance, 1.0), 3.0, 40.0);
    vec2 cell = mod(floor(gl_FragCoord.xy), 2.0);
    float turn = (cell.x*2.0 + cell.y)*0.3926991;
    vec2 dir = vec2(cos(turn), sin(turn));
    float closed = 0.0;
    for (int i = 0; i < 6; i++)
    {
        float reach = pixels*(0.4 + 0.12*float(i));
        vec2 at = uv + dir*reach*u_extra[1].xy;
        dir = vec2(dir.x*0.5 - dir.y*0.8660254, dir.x*0.8660254 + dir.y*0.5);

        // Where nothing was drawn the positions keep alpha 0
        vec4 other = texture2D(u_positionsTex, at);
        if (other.a < 0.5)
            continue;

        vec3 toOther = other.xyz - position;
        float length2 = dot(toOther, toOther);
        float along = dot(normal, toOther)/sqrt(length2 + 0.01);
        float near = 1.0 - smoothstep(u_extra[1].w*0.4, u_extra[1].w*1.6, sqrt(length2));
        closed += max(along - 0.12, 0.0)*near;
    }

    return clamp(1.0 - closed/6.0*u_extra[0].z*2.2, 0.0, 1.0);
}

// Light of the explosions and the fires around the point
vec3 glows(vec3 position, vec3 normal)
{
    float time = u_misc[0].x;
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 4; i++)
    {
        vec4 place = u_glow[i*3];
        vec4 color = u_glow[i*3 + 1];
        vec4 moment = u_glow[i*3 + 2];
        vec3 toLight = place.xyz - position;
        float distance = length(toLight);
        float fade = 1.0 - clamp(distance/place.w, 0.0, 1.0);
        if (fade <= 0.0)
            continue;

        float strength = moment.x < 0.0 ? 0.75 + 0.25*noise(vec2(time*9.0 + float(i)*7.3, float(i))) :
            pow(clamp(1.0 - (time - moment.x)/moment.y, 0.0, 1.0), 1.6);
        float facing = clamp(dot(normal, toLight/max(distance, 1.0))*0.8 + 0.2, 0.0, 1.0);
        sum += color.rgb*fade*fade*facing*strength;
    }

    return sum;
}

// How burnt the point is by the scorches of the explosions: a ragged dark blot on what faces up near the blast
float scorched(vec3 position, vec3 normal)
{
    float burnt = 0.0;
    float up = smoothstep(0.35, 0.75, normal.z);
    if (up <= 0.0)
        return 0.0;

    for (int i = 0; i < 6; i++)
    {
        vec4 place = u_scorch[i*2];
        vec4 look = u_scorch[i*2 + 1];
        if (place.w <= 0.0 || look.x <= 0.0)
            continue;

        vec3 delta = position - place.xyz;
        float r = length(delta.xy)/place.w;
        if (r > 1.4 || abs(delta.z) > place.w*0.7)
            continue;

        vec2 p = delta.xy/place.w;
        float edge = noise(p*3.0 + look.y)*0.5 + noise(p*7.0 - look.y)*0.25;
        float blot = 1.0 - smoothstep(0.35, 0.95, r + (edge - 0.37)*0.7);
        float streaks = 0.6 + 0.4*noise(vec2(atan(p.y, p.x)*4.0 + look.y, r*2.0));
        burnt = max(burnt, blot*mix(1.0, streaks, smoothstep(0.2, 0.7, r))*look.x);
    }

    return burnt*up;
}

// Shadows of the clouds running over the ground with the wind
float cloudShade(vec3 position)
{
    if (u_look[0].x <= 0.0)
        return 1.0;

    vec2 p = (position.xy - u_look[0].zw*u_misc[0].x)*u_look[0].y;
    float cover = noise(p)*0.65 + noise(p*2.3 + 7.1)*0.35;
    return 1.0 - smoothstep(0.48, 0.72, cover)*u_look[0].x;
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

    float normalLength = length(normalSample.xyz);
    vec3 normal = normalSample.xyz/max(normalLength, 0.0001);
    float ember = clamp((normalLength - 1.0)*0.125, 0.0, 1.0);
    vec3 position = texture2D(u_positionsTex, v_texCoords).xyz;
    vec3 base = albedo.rgb;
    float time = u_misc[0].x;
    vec3 toCamera = normalize(u_view[0].xyz - position);

    // The ground: patches of lighter and darker grass where it is green and flat
    bool grassy = albedo.g > albedo.r*1.05 && albedo.g > albedo.b*1.1;
    if (u_misc[0].z > 0.0 && normal.z > 0.75 && grassy)
    {
        float patches = noise(position.xy/u_misc[0].w)*0.65 + noise(position.xy/(u_misc[0].w*0.3))*0.35;
        base *= 1.0 + (patches - 0.5)*2.0*u_misc[0].z;
    }

    // Water: its normal is shorter than 1, the length holds how shallow it is, and leans the way it flows. Ripples tilt
    // the normal, calmer far away where they would sparkle; the color goes from the deep blue to the greener
    // shallows, the sky shows in it at a glancing look, the sun glints in the deep water, a soft foam breathes along
    // the banks - all of it in the world, so nothing shimmers when the camera moves
    // The G-buffer is read smoothly: on the edge between two faces the normals of both blend into a shorter one, so the
    // water is the short normal that looks up and lies at the level of the water
    bool water = u_extra[0].y > 0.5 && normalLength < 0.88 && normal.z > 0.9 && abs(position.z - u_extra[0].x) < 8.0;
    float glint = 0.0;
    float distance = length(u_view[0].xyz - position);
    if (water)
    {
        float shallow = clamp((normalLength - 0.25)/0.5, 0.0, 1.0);
        vec2 flow = normal.xy*3.0;
        vec2 p = position.xy/u_extra[0].w;
        vec2 drift = flow*time*0.3;
        float swell = noise(p*0.4 + drift*0.5 + vec2(time*0.05, time*0.035));
        float a = noise(p + drift + vec2(time*0.21, time*0.13));
        float b = noise(p*2.3 + drift*1.7 - vec2(time*0.17, -time*0.19));
        vec2 tilt = vec2((swell - 0.5)*0.12 + (a - 0.5)*0.14 + (b - 0.5)*0.08, (a - 0.5)*0.1 + (b - 0.5)*0.12 - (swell - 0.5)*0.06);
        float far = smoothstep(2500.0, 9000.0, distance);
        float edge = smoothstep(0.86, 1.0, shallow);
        tilt *= (1.0 - 0.7*far)*(1.0 - 0.6*shallow);
        normal = normalize(vec3(tilt, 1.0));

        // The fresnel of the still surface, the ripples only stir it: they do not blink white at a glancing look
        float still = 0.04 + 0.96*pow(1.0 - clamp(toCamera.z, 0.0, 1.0), 5.0);
        float stirred = 0.04 + 0.96*pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 5.0);
        float fresnel = mix(still, stirred, 0.45);
        vec3 reflected = reflect(-toCamera, normal);
        vec3 horizon = mix(u_view[1].rgb, u_skyLight[0].rgb, 0.35)*0.94;
        vec3 sky = mix(horizon, u_skyLight[0].rgb*0.9, smoothstep(0.0, 0.35, reflected.z));
        base = mix(u_extra[2].rgb, albedo.rgb, shallow*shallow);
        base = mix(base, sky, clamp(0.08 + fresnel*1.1, 0.0, 0.7)*(1.0 - 0.75*edge));
        base *= 1.0 + ((a - 0.5)*0.16 + (b - 0.5)*0.08)*(1.0 - far)*(1.0 - edge);
        // The sun shows as a soft sheen broken into small sparkles near by
        vec3 halfway = normalize(u_sun[0].xyz + toCamera);
        float sheen = pow(clamp(dot(normal, halfway), 0.0, 1.0), 80.0);
        float glitter = smoothstep(0.78, 0.96, noise(position.xy/11.0 + vec2(time*0.9, -time*0.7)));
        glint = sheen*(0.1 + 0.9*glitter*(1.0 - far))*(1.0 - 0.8*shallow);

        if (u_look[1].y > 0.0)
        {
            float waves = 0.5 + 0.5*sin(time*1.3 - shallow*7.0 + noise(position.xy/220.0)*6.0);
            float churn = noise(position.xy/48.0 + flow*time*0.4 + vec2(time*0.15, -time*0.1));
            float line = shallow + (churn - 0.5)*0.3*(1.0 - far) + waves*0.07;
            float foam = smoothstep(0.66, 0.8, line)*(1.0 - smoothstep(0.9, 0.98, line))*u_look[1].y;
            base = mix(base, vec3(0.94, 0.96, 0.97), foam*0.65);
        }
    }

    if (!water)
    {
        float burnt = scorched(position, normal);
        base = mix(base, base*vec3(0.2, 0.18, 0.16) + vec3(0.025, 0.02, 0.015), burnt);
    }

    float facing = dot(normal, u_sun[0].xyz);
    float diffuse = clamp((facing + u_sun[0].w)/(1.0 + u_sun[0].w), 0.0, 1.0);
    float sun = sunShare(position, normal, clamp(facing, 0.0, 1.0));
    float shadow = mix(1.0, sun, u_shadow[2].y)*cloudShade(position);

    float open = water ? 1.0 : openness(v_texCoords, position, normal, distance);

    vec3 sky = mix(u_skyLight[1].rgb, u_skyLight[0].rgb, normal.z*0.5 + 0.5);
    float rim = pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 3.0)*u_skyLight[1].w;

    vec3 light = sky*(0.8 + 0.2*sun)*open + u_sun[1].rgb*diffuse*shadow*(0.75 + 0.25*open) + u_skyLight[0].rgb*rim +
        glows(position, normal);
    vec3 color = base*light + u_sun[1].rgb*glint*shadow;

    // A soft shine of the sun: the toys look polished, the grass and the water keep to their own
    if (!grassy && !water)
    {
        vec3 halfway = normalize(u_sun[0].xyz + toCamera);
        color += u_sun[1].rgb*pow(clamp(dot(normal, halfway), 0.0, 1.0), 24.0)*u_look[1].x*shadow*(0.4 + 0.6*open);
    }

    // Glowing coal of burning wood: deep red when faint, orange to yellow when hot
    color += mix(vec3(0.75, 0.08, 0.0), vec3(1.0, 0.62, 0.16), smoothstep(0.25, 0.9, ember))*ember*2.6;

    float fog = clamp((distance - u_view[0].w)/max(u_view[1].w - u_view[0].w, 1.0), 0.0, 1.0)*u_misc[1].x;

    // The far land sinks all the way into the haze, which the sky has at its horizon
    fog = max(fog, smoothstep(u_look[1].z, u_look[1].w, distance));
    // The far ground melts into a greener haze than the sky's: the field goes on into the distant plains
    vec3 haze = mix(u_view[1].rgb, u_view[1].rgb*vec3(0.8, 0.93, 0.82), smoothstep(0.5, 0.95, normal.z)*0.7);
    color = mix(color, haze, fog);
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
    else if (view == 6)
        color = vec3(open);

    gl_FragColor = vec4(color, 1.0);
}
