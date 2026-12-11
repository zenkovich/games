// The forward lighting of the world, included by its surface shaders: the sun and its shadow map, the light of the sky
// and of the ground, the rim, the soft shine, the lights of the fires and explosions, the scorches, the shadows of the
// clouds, the fog, the aim mark and at the end the grading of the frame. The colors are mediump where the surface asks
// for it: on Mali half the registers and twice the arithmetic; the places, the distances, the time and the shadow
// depth stay highp

uniform highp sampler2D u_shadowMap; // Depth along the light in three bytes, r the high one
uniform sampler2D u_noiseTex;  // 512 x 512 random values, repeated: r - for the noise, g - for the hash

uniform highp vec4 u_sun[2];      // [0] xyz - direction to the sun, w - wrap; [1] rgb - color by intensity
uniform highp vec4 u_skyLight[2]; // [0] rgb - light of the sky; [1] rgb - light of the ground, w - rim
uniform highp vec4 u_shadowVP[4]; // View-projection of the light by columns
uniform highp vec4 u_shadow[3];   // [0] xyz - direction the light goes, w - depth the map starts from;
                            // [1] x - one over the depth range, y - bias, z - normal offset, w - blur radius;
                            // [2] x - shadows on, y - strength, z - read upside down, w - looks
uniform highp vec4 u_view[2];     // [0] xyz - camera position, w - fog start; [1] rgb - fog color, w - fog end
uniform highp vec4 u_aim[3];      // [0] xyz - aimed point, w - radius; [1] xyz - direction of the shot, w - depth;
                            // [2] rgb - color, w - opacity
uniform highp vec4 u_misc[2];     // [0] x - time, z - ground patches, w - their size; [1] x - fog max, y - fill of the mark
uniform highp vec4 u_glow[12];    // Four lights, three vectors each: xyz - position, w - reach; rgb - color by strength;
                            // x - the moment it flared, y - how long, a moment below zero flickers
uniform highp vec4 u_extra[3];    // [0] x - water level, y - water on, w - ripple size; [2] rgb - deep water
uniform highp vec4 u_look[2];     // [0] x - cloud shadows, y - one over their size, zw - their speed;
                            // [1] x - soft shine of the sun, y - shore foam, zw - where the land sinks into the horizon
uniform highp vec4 u_scorch[12];  // Six scorches, two vectors each: xyz - the middle, w - radius; x - darkness, y - seed
uniform highp vec4 u_grade[6];    // [0] x - exposure, y - filmic curve, z - lift, w - saturation; [1] rgb - tint of the
                            // shadows, w - brightness; [2] rgb - tint of the lights, w - contrast; [3] rgb - tint of the
                            // middle, w - its strength; [4] rgb - lift color, w - vibrance; [5] xy - one over the size
                            // of the frame, z - the vignette

mediump float hash(highp vec2 p)
{
    return texelFetch(u_noiseTex, ivec2(mod(floor(p), 512.0)), 0).g;
}

// The filtered texels make the smooth value noise: the curve is in the place read between them
mediump float noise(highp vec2 p)
{
    highp vec2 i = floor(p);
    highp vec2 f = fract(p);
    f = f*f*(3.0 - 2.0*f);
    return textureLod(u_noiseTex, (mod(i, 512.0) + f + 0.5)/512.0, 0.0).r;
}

highp vec2 shadowUV(highp vec3 position)
{
    highp mat4 vp = mat4(u_shadowVP[0], u_shadowVP[1], u_shadowVP[2], u_shadowVP[3]);
    highp vec4 clip = vp*vec4(position, 1.0);
    highp vec2 ndc = clip.xy/clip.w;
    return vec2(ndc.x*0.5 + 0.5, u_shadow[2].z > 0.5 ? 0.5 + ndc.y*0.5 : 0.5 - ndc.y*0.5);
}

highp float readDepth(highp vec2 uv)
{
    highp vec3 bytes = floor(texture(u_shadowMap, uv).rgb*255.0 + 0.5);
    return dot(bytes, vec3(65536.0, 256.0, 1.0))/16777215.0;
}

// Share of the sun that gets to the point: looks around it in a disk turned in every pixel, from the outer ring in -
// where its four looks agree the point is clear of the edge of a shadow
float sunShare(highp vec3 position, vec3 normal, float facing)
{
    if (u_shadow[2].x < 0.5)
        return 1.0;

    highp vec3 shifted = position + normal*u_shadow[1].z*(1.5 - facing);
    highp vec2 uv = shadowUV(shifted);
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0)
        return 1.0;

    highp float depth = (dot(shifted, u_shadow[0].xyz) - u_shadow[0].w)*u_shadow[1].x - u_shadow[1].y;
    if (depth > 0.995)
        return 1.0;

    float looks = clamp(u_shadow[2].w, 1.0, 12.0);
    float turn = (looks < 6.0 ? 0.4 : hash(gl_FragCoord.xy)*6.2831853) + (looks - 1.0)*2.3999632;
    vec2 dir = vec2(cos(turn), sin(turn));
    float lit = 0.0;
    float taken = 0.0;
    for (int i = 0; i < 12; i++)
    {
        if (taken >= looks || (taken == 4.0 && looks > 4.0 && (lit == 0.0 || lit == 4.0)))
            break;

        highp float reach = sqrt((looks - taken - 0.5)/looks)*u_shadow[1].w;
        lit += depth > readDepth(uv + dir*reach) ? 0.0 : 1.0;
        taken += 1.0;
        dir = vec2(dir.x*-0.7373688 + dir.y*0.6754903, dir.x*-0.6754903 - dir.y*0.7373688);
    }

    return lit/taken;
}

// Light of the explosions and the fires around the point
vec3 glows(highp vec3 position, vec3 normal)
{
    highp float time = u_misc[0].x;
    vec3 sum = vec3(0.0);

    // The glows are packed from the first: without it there are none
    if (u_glow[0].w <= 0.0)
        return sum;
    for (int i = 0; i < 4; i++)
    {
        highp vec4 place = u_glow[i*3];
        if (place.w <= 0.0)
            continue;

        // Out of its reach the square root is not taken
        highp vec3 toLight = place.xyz - position;
        highp float square = dot(toLight, toLight);
        if (square >= place.w*place.w)
            continue;

        vec4 color = u_glow[i*3 + 1];
        highp vec4 moment = u_glow[i*3 + 2];
        highp float distance = sqrt(square);
        float fade = 1.0 - distance/place.w;

        float strength = moment.x < 0.0 ? 0.75 + 0.25*noise(vec2(time*9.0 + float(i)*7.3, float(i))) :
            pow(clamp(1.0 - (time - moment.x)/moment.y, 0.0, 1.0), 1.6);
        float facing = clamp(dot(normal, toLight/max(distance, 1.0))*0.8 + 0.2, 0.0, 1.0);
        sum += color.rgb*fade*fade*facing*strength;
    }

    return sum;
}

// How burnt the point is by the scorches of the explosions: a ragged dark blot on what faces up near the blast
float scorched(highp vec3 position, vec3 normal)
{
    float burnt = 0.0;
    float up = smoothstep(0.35, 0.75, normal.z);
    if (up <= 0.0 || u_scorch[0].w <= 0.0)
        return 0.0;

    for (int i = 0; i < 6; i++)
    {
        highp vec4 place = u_scorch[i*2];
        highp vec4 look = u_scorch[i*2 + 1];
        if (place.w <= 0.0 || look.x <= 0.0)
            continue;

        highp vec3 delta = position - place.xyz;
        float r = length(delta.xy)/place.w;
        if (r > 1.4 || abs(delta.z) > place.w*0.7)
            continue;

        highp vec2 p = delta.xy/place.w;
        float edge = noise(p*3.0 + look.y)*0.5 + noise(p*7.0 - look.y)*0.25;
        float blot = 1.0 - smoothstep(0.35, 0.95, r + (edge - 0.37)*0.7);
        float streaks = 0.6 + 0.4*noise(vec2(atan(p.y, p.x)*4.0 + look.y, r*2.0));
        burnt = max(burnt, blot*mix(1.0, streaks, smoothstep(0.2, 0.7, r))*look.x);
    }

    return burnt*up;
}

// Shadows of the clouds running over the ground with the wind
float cloudShade(highp vec3 position)
{
    if (u_look[0].x <= 0.0)
        return 1.0;

    highp vec2 p = (position.xy - u_look[0].zw*u_misc[0].x)*u_look[0].y;
    float cover = noise(p)*0.65 + noise(p*2.3 + 7.1)*0.35;
    return 1.0 - smoothstep(0.48, 0.72, cover)*u_look[0].x;
}

// The aim mark projected along the shot on whatever is around the aimed point: a solid ring, a see-through inside
float aimMark(highp vec3 position)
{
    if (u_aim[2].w <= 0.0)
        return 0.0;

    highp vec3 direction = u_aim[1].xyz;
    highp vec3 delta = position - u_aim[0].xyz;
    highp float along = dot(delta, direction);
    float soak = 1.0 - smoothstep(0.5, 1.0, abs(along)/u_aim[1].w);
    if (soak <= 0.0)
        return 0.0;

    highp vec3 across = delta - direction*along;
    float r = length(across)/u_aim[0].w;
    if (r > 1.1)
        return 0.0;

    float ring = smoothstep(0.83, 0.88, r)*(1.0 - smoothstep(0.96, 1.01, r));
    float fill = (1.0 - smoothstep(0.84, 0.9, r))*u_misc[1].y;
    return max(ring, fill)*soak*u_aim[2].w;
}

// The grading of the level: exposure, the filmic curve, saturation, contrast, the tints of the shadows, the lights and
// the middle, the lift
// The tone of the grading, a function of the color alone - the exposure is applied before it and the vignette after:
// the filmic curve, saturation, contrast, the tints, the lift
vec3 gradeTone(vec3 color)
{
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
    return x*(1.0 - u_grade[0].z) + u_grade[4].rgb*u_grade[0].z;
}

#if !defined(GRADE_TABLE_MAKER)
// gradeTone of the colors 0-3, clamped: 32 slices by blue, 1024 x 32, at sqrt(color/3) - denser in the shadows.
// Made by ForwardScenePass when the grading changes
uniform sampler2D u_gradeTable;

vec3 gradeByTable(vec3 color)
{
    highp vec3 at = sqrt(clamp(color*(1.0/3.0), 0.0, 1.0))*31.0;
    highp float slice = floor(at.b);
    highp vec2 uv = vec2((slice*32.0 + at.r + 0.5)/1024.0, (at.g + 0.5)/32.0);
    vec3 low = texture(u_gradeTable, uv).rgb;
    vec3 high = texture(u_gradeTable, uv + vec2(slice < 31.0 ? 32.0/1024.0 : 0.0, 0.0)).rgb;
    return mix(low, high, at.b - slice);
}
#endif

vec3 grade(vec3 color)
{
    color *= u_grade[0].x;
#if defined(GRADE_TABLE_MAKER)
    vec3 x = gradeTone(color);
#else
    vec3 x = gradeByTable(color);
#endif

    // The lens darkens the corners a little
    vec2 uv = gl_FragCoord.xy*u_grade[5].xy - 0.5;
    x *= 1.0 - u_grade[5].z*smoothstep(0.3, 1.0, dot(uv, uv)*2.0);
    return clamp(x, 0.0, 1.0);
}

// How much of a point the fog of the distance and the horizon hide
float fogShare(highp vec3 position)
{
    highp float distance = length(u_view[0].xyz - position);
    float fog = clamp((distance - u_view[0].w)/max(u_view[1].w - u_view[0].w, 1.0), 0.0, 1.0)*u_misc[1].x;
    return max(fog, smoothstep(u_look[1].z, u_look[1].w, distance));
}

// The fog over a lit color, then the grading
vec3 finishFogged(vec3 color, highp vec3 position, vec3 normal, float fog)
{
    // The haze greens the ground to the horizon, where the land haze of the sky's plains and hills takes it
    vec3 haze = mix(u_view[1].rgb, u_view[1].rgb*vec3(0.8, 0.93, 0.82), smoothstep(0.5, 0.95, normal.z)*0.85);
    color = mix(color, haze, fog);
    // Over the graded color: the mark keeps the exact color of the dashed line
    return mix(grade(color), u_aim[2].rgb, aimMark(position));
}

vec3 finish(vec3 color, highp vec3 position, vec3 normal)
{
    return finishFogged(color, position, normal, fogShare(position));
}

// A surface of the world lit: its color, normal and place, the glow of burning coal, the sparkles of the sun on the
// water. Grass gets lighter and darker patches and no shine; the water takes no scorches
vec3 litSurface(vec3 base, vec3 normal, highp vec3 position, float ember, float glint, bool water)
{
    // The light does not show through the full haze of the distance
    float fog = fogShare(position);
    if (fog >= 0.999)
        return finishFogged(base, position, normal, fog);

    vec3 toCamera = normalize(u_view[0].xyz - position);
    bool grassy = base.g > base.r*1.05 && base.g > base.b*1.1;
    if (u_misc[0].z > 0.0 && normal.z > 0.75 && grassy && !water)
    {
        float patches = noise(position.xy/u_misc[0].w)*0.65 + noise(position.xy/(u_misc[0].w*0.3))*0.35;
        base *= 1.0 + (patches - 0.5)*2.0*u_misc[0].z;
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

    vec3 sky = mix(u_skyLight[1].rgb, u_skyLight[0].rgb, normal.z*0.5 + 0.5);
    float rim = pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 3.0)*u_skyLight[1].w;

    vec3 light = sky*(0.8 + 0.2*sun) + u_sun[1].rgb*diffuse*shadow + u_skyLight[0].rgb*rim + glows(position, normal);
    vec3 color = base*light + u_sun[1].rgb*glint*shadow;

    if (!grassy && !water)
    {
        vec3 halfway = normalize(u_sun[0].xyz + toCamera);
        color += u_sun[1].rgb*pow(clamp(dot(normal, halfway), 0.0, 1.0), 24.0)*u_look[1].x*shadow;
    }

    color += mix(vec3(0.75, 0.08, 0.0), vec3(1.0, 0.62, 0.16), smoothstep(0.25, 0.9, ember))*ember*2.6;
    return finishFogged(color, position, normal, fog);
}
