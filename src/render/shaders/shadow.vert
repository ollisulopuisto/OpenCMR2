#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 inPosition;
layout(location = 4) in vec2 inTex;
layout(location = 2) in vec4 inDiffuse;
layout(location = 1) out float shadowAlpha;
layout(location = 0) out vec2 shadowUV;

void main()
{
    // Model -> world -> light clip space. Only depth matters here.
    vec3 position = inPosition;
    shadowUV = inTex;
    Wind(position, shadowUV);
    gl_Position = lightViewProj * (world * vec4(position, 1.0));
    shadowAlpha = inDiffuse.a;
}
