#version 300 es
precision mediump float;

// The water lit. The first texture coordinate is how deep the water is over the ground there, the second is the depth
// that already looks deep; the normal leans the way the water flows. Ripples drift with the flow and the wind, the sky
// is reflected by the fresnel of the still surface, the sun breaks into sparkles near by, foam runs along the banks;
// at the very bank the color goes to the wet sand under the thin water, so the line where it meets the ground is soft
in vec4 v_color;
in highp vec2 v_texCoords;
in vec3 v_normal;
in highp vec3 v_worldPos;

out vec4 o_color;

#include "ForwardLight.fsh"

void main()
{
    float shallow = 1.0 - clamp(v_texCoords.x/max(v_texCoords.y, 1.0), 0.0, 1.0);
    vec3 albedo = mix(v_color.rgb, vec3(0.52, 0.5, 0.4), smoothstep(0.86, 1.0, shallow)*0.8);
    highp vec3 position = v_worldPos;
    highp float time = u_misc[0].x;
    vec3 toCamera = normalize(u_view[0].xyz - position);
    highp float distance = length(u_view[0].xyz - position);

    vec2 flow = normalize(v_normal).xy*3.0;
    highp vec2 q = position.xy/u_extra[0].w;
    highp vec2 drift = flow*time*0.3;
    float swell = noise(q*0.4 + drift*0.5 + vec2(time*0.05, time*0.035));
    float a = noise(q + drift + vec2(time*0.21, time*0.13));
    float b = noise(q*2.3 + drift*1.7 - vec2(time*0.17, -time*0.19));
    vec2 tilt = vec2((swell - 0.5)*0.12 + (a - 0.5)*0.14 + (b - 0.5)*0.08, (a - 0.5)*0.1 + (b - 0.5)*0.12 - (swell - 0.5)*0.06);
    float far = smoothstep(2500.0, 9000.0, distance);
    float edge = smoothstep(0.86, 1.0, shallow);
    tilt *= (1.0 - 0.7*far)*(1.0 - 0.6*shallow);
    vec3 normal = normalize(vec3(tilt, 1.0));

    // The fresnel of the still surface, the ripples only stir it: they do not blink white at a glancing look
    float still = 0.04 + 0.96*pow(1.0 - clamp(toCamera.z, 0.0, 1.0), 5.0);
    float stirred = 0.04 + 0.96*pow(1.0 - clamp(dot(normal, toCamera), 0.0, 1.0), 5.0);
    float fresnel = mix(still, stirred, 0.45);
    vec3 reflected = reflect(-toCamera, normal);
    vec3 horizon = mix(u_view[1].rgb, u_skyLight[0].rgb, 0.35)*0.94;
    vec3 sky = mix(horizon, u_skyLight[0].rgb*0.9, smoothstep(0.0, 0.35, reflected.z));
    vec3 base = mix(u_extra[2].rgb, albedo, shallow*shallow);
    base = mix(base, sky, clamp(0.08 + fresnel*1.1, 0.0, 0.7)*(1.0 - 0.75*edge));
    base *= 1.0 + ((a - 0.5)*0.16 + (b - 0.5)*0.08)*(1.0 - far)*(1.0 - edge);

    // The sun shows as a soft sheen broken into small sparkles near by
    vec3 halfway = normalize(u_sun[0].xyz + toCamera);
    float sheen = pow(clamp(dot(normal, halfway), 0.0, 1.0), 80.0);
    float glitter = smoothstep(0.78, 0.96, noise(position.xy/11.0 + vec2(time*0.9, -time*0.7)));
    float glint = sheen*(0.1 + 0.9*glitter*(1.0 - far))*(1.0 - 0.8*shallow);

    if (u_look[1].y > 0.0)
    {
        float waves = 0.5 + 0.5*sin(time*1.3 - shallow*7.0 + noise(position.xy/220.0)*6.0);
        float churn = noise(position.xy/48.0 + flow*time*0.4 + vec2(time*0.15, -time*0.1));
        float line = shallow + (churn - 0.5)*0.3*(1.0 - far) + waves*0.07;
        float foam = smoothstep(0.66, 0.8, line)*(1.0 - smoothstep(0.9, 0.98, line))*u_look[1].y;
        base = mix(base, vec3(0.94, 0.96, 0.97), foam*0.65);
    }

    o_color = vec4(litSurface(base, normal, position, 0.0, glint, true), 1.0);
}
