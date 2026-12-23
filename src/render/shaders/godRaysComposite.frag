#version 450
// Second half of the sun rays (SDL_GPU): the light godRays.frag gathered at a fraction of the size, screen blended over the scene.
// The light is scaled to 0..1 there and reaches at most 0.2 here, so neither the smaller target nor its 8 bits show
// (at most 1/255 from the full-size pass on real frames, 3/255 on a few pixels round a tiny bright sky gap).
layout(location = 0) out vec4 outColor;
layout(set = 2, binding = 0) uniform sampler2D scene;
layout(set = 2, binding = 1) uniform sampler2D lightTex;
layout(std140, set = 3, binding = 0) uniform GodRaysUniforms {
    vec4 settings; // as in godRays.frag
};
void main()
{
    vec4 center = textureLod(scene, gl_FragCoord.xy / vec2(textureSize(scene, 0)), 0.0);
    vec3 light = textureLod(lightTex, gl_FragCoord.xy / (vec2(textureSize(lightTex, 0)) * settings.w), 0.0).rgb;
    vec3 shafts = light * settings.x * 0.2 * vec3(1.0, 0.97, 0.9);
    outColor = vec4(vec3(1.0) - (vec3(1.0) - center.rgb) * (vec3(1.0) - shafts), center.a);
}
