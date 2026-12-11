#version 300 es
precision highp float;

// The see-through glass: the frame behind it, bent by the slow ripples of drawn glass and tinted, with the sky and the
// sun mirrored by the angle. The painted panes of its tile are blue; what is not - the wooden frame of a window - stays
// a solid lit surface
in vec4 v_color;
in vec2 v_texCoords;
in vec3 v_normal;
in vec3 v_worldPos;

uniform sampler2D u_texture;
uniform sampler2D u_sceneTex;
uniform vec4 u_glass[2]; // [0] x - how far the ripples bend the view, in parts of the frame, y - their size in the
                         // world, z - tint, w - mirror; [1] rgb - the zenith, w - the sun's glint

out vec4 o_color;

#include "ForwardLight.fsh"

void main()
{
    vec4 texel = texture(u_texture, v_texCoords);
    float pane = smoothstep(0.03, 0.12, texel.b - texel.r);
    vec3 toCamera = normalize(u_view[0].xyz - v_worldPos);
    vec3 normal = normalize(v_normal);
    if (dot(normal, toCamera) < 0.0)
        normal = -normal;

    vec3 solid = litSurface(v_color.rgb*texel.rgb, normal, v_worldPos, 0.0, 0.0, false);
    if (pane < 0.01)
    {
        o_color = vec4(solid, 1.0);
        return;
    }

    vec3 across = abs(normal.z) > 0.9 ? vec3(1.0, 0.0, 0.0) : normalize(cross(vec3(0.0, 0.0, 1.0), normal));
    vec3 up = cross(normal, across);
    vec2 q = vec2(dot(v_worldPos, across), dot(v_worldPos, up))/u_glass[0].y;
    vec2 ripple = vec2(sin(q.x*1.7 + sin(q.y*0.9)*1.6) + 0.3*sin(q.y*2.3 + q.x*0.7),
                       sin(q.y*1.3 + sin(q.x*1.1)*1.4) + 0.3*sin(q.x*2.1 - q.y*0.6));
    vec2 uv = clamp(gl_FragCoord.xy*u_grade[5].xy + ripple*u_glass[0].x, vec2(0.001), vec2(0.999));
    vec3 behind = texture(u_sceneTex, uv).rgb;

    float facing = abs(dot(normal, toCamera));
    float fresnel = 0.16 + 0.84*pow(1.0 - facing, 5.0);
    float streak = smoothstep(0.86, 0.98, min(texel.r, texel.g));
    vec3 mirrored = reflect(-toCamera, normalize(normal + vec3(ripple*0.04, 0.0)));
    vec3 sky = mix(u_view[1].rgb, u_glass[1].rgb, smoothstep(0.0, 0.7, mirrored.z));
    sky = mix(u_skyLight[1].rgb*0.55, sky, smoothstep(-0.12, 0.04, mirrored.z));
    float lit = sunShare(v_worldPos, normal, clamp(dot(normal, u_sun[0].xyz), 0.0, 1.0));
    vec3 glint = u_sun[1].rgb*pow(clamp(dot(mirrored, u_sun[0].xyz), 0.0, 1.0), 300.0)*u_glass[1].w*lit;

    float mirror = clamp(fresnel*u_glass[0].w + streak*0.45, 0.0, 1.0);
    vec3 tint = mix(vec3(1.0), clamp(v_color.rgb*1.15, 0.0, 1.0), u_glass[0].z);
    vec3 glass = mix(behind*tint*0.92, grade(sky + glint), mirror) + glint*0.6;
    o_color = vec4(mix(solid, glass, pane), 1.0);
}
