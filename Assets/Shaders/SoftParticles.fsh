precision highp float;

varying vec4 v_color;
varying vec2 v_texCoords;
varying vec3 v_world;

uniform sampler2D u_texture;      // The particle image
uniform sampler2D u_positionsTex; // G-buffer world positions, alpha 0 where nothing was drawn

uniform vec4 u_soft[3]; // [0] xyz - camera position, w - softness; [1] xy - one over the frame size in pixels,
                        // z - read the G-buffer upside down, w - brightness; [2] x - near fade, y - debug view,
                        // z - depth bias towards the camera

void main()
{
    vec4 color = texture2D(u_texture, v_texCoords)*v_color;

    vec2 uv = gl_FragCoord.xy*u_soft[1].xy;
    if (u_soft[1].z > 0.5)
        uv.y = 1.0 - uv.y;

    // Distances along the ray of the pixel: the particle fades as it gets close to the surface behind it,
    // and is gone behind it
    float own = length(v_world - u_soft[0].xyz);
    float fade = 1.0;
    vec4 scene = texture2D(u_positionsTex, uv);
    if (scene.a > 0.5)
        fade = clamp((length(scene.xyz - u_soft[0].xyz) - own + u_soft[2].z)/max(u_soft[0].w, 1.0), 0.0, 1.0);

    fade *= clamp((own - u_soft[2].x*0.5)/max(u_soft[2].x*0.5, 1.0), 0.0, 1.0);

    if (u_soft[2].y > 0.5)
    {
        gl_FragColor = vec4(1.0 - fade, fade, 0.0, color.a > 0.02 ? 0.8 : 0.0);
        return;
    }

    gl_FragColor = vec4(color.rgb*u_soft[1].w, color.a*fade);
}
