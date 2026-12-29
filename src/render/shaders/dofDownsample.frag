#version 450
// Half-resolution color + depth downsample for depth of field / tunnel vision (SDL_GPU).
// Keeps the 16..32-tap disk blur inside L2 cache on mobile/tile GPUs.
layout(location = 0) out vec4 outColor;
layout(location = 1) out float outDepth;
layout(set = 2, binding = 0) uniform sampler2D sceneTex;
layout(set = 2, binding = 1) uniform sampler2D depthTex;
void main()
{
    vec2 uv = gl_FragCoord.xy * 2.0 / vec2(textureSize(sceneTex, 0));
    outColor = textureLod(sceneTex, uv, 0.0);
    outDepth = textureLod(depthTex, uv, 0.0).r;
}
