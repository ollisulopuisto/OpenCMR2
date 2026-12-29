#version 450
// Second half of half-res depth of field / tunnel vision (SDL_GPU): keeps sharp pixels
// (radius < 0.25, including the clear circle and car mask) at full scene resolution while
// upsampling the blurred periphery from dof.frag's half-size target.
layout(location = 0) out vec4 outColor;
layout(set = 2, binding = 0) uniform sampler2D sceneTex;
layout(set = 2, binding = 1) uniform sampler2D blurTex;
layout(set = 2, binding = 2) uniform sampler2D depthTex;
layout(std140, set = 3, binding = 0) uniform DoFUniforms {
    float focalDistance;
    float focalRange;
    float maxBlur;
    float tunnel;
    vec4 extra;
    vec4 carRect;
    vec4 carMode;
    vec4 tunnelFocus;
};
float edge01(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }
void main()
{
    vec2 uv = gl_FragCoord.xy / vec2(textureSize(sceneTex, 0));
    vec4 center = textureLod(sceneTex, uv, 0.0);
    float depth = textureLod(depthTex, uv, 0.0).r;
    float focusPos = depth;
    float viewZ = 1.0e6;
    if (extra.z > 0.0 && extra.w > extra.z) {
        float z = extra.z * extra.w / max(extra.w - depth * (extra.w - extra.z), 1e-6);
        viewZ = z;
        if (maxBlur > 0.0 || carMode.x > 0.5)
            focusPos = clamp(log(max(z, extra.z) / extra.z) / log(extra.w / extra.z), 0.0, 1.0);
    }
    float coc = smoothstep(0.0, max(focalRange, 0.001), abs(focusPos - focalDistance));
    float tunnelRadius = 0.0;
    if (tunnel > 0.0) {
        vec2 focusUv = tunnelFocus.z > 0.5 ? tunnelFocus.xy : vec2(0.5);
        vec2 centered = (uv - focusUv) * 2.0;
        centered.x *= extra.x;
        centered.y *= 0.5;
        float inner = max(mix(1.4, 0.5, tunnel), 0.1);
        float peripheral = smoothstep(inner, inner + 0.8, length(centered)) * tunnel;
        if (carMode.x > 0.5) {
            float f = carMode.w, zp = 0.012;
            float inU = edge01(carRect.x - f, carRect.x, uv.x) * (1.0 - edge01(carRect.z, carRect.z + f, uv.x));
            float inV = edge01(carRect.y - f, carRect.y, uv.y) * (1.0 - edge01(carRect.w, carRect.w + f, uv.y));
            float inZ = edge01(carMode.y - 2.0 * zp, carMode.y - zp, focusPos) * (1.0 - edge01(carMode.z + zp, carMode.z + 2.0 * zp, focusPos));
            peripheral = tunnel * (1.0 - inU * inV * inZ);
        }
        if (carMode.x < 0.5 && carRect.x > 0.0) peripheral *= edge01(carRect.x, carRect.x * 1.4, viewZ);
        coc = max(coc, peripheral);
        tunnelRadius = peripheral * extra.y;
    }
    float radius = max(coc * max(maxBlur, 0.0), tunnelRadius);
    if (radius < 0.25) { outColor = center; return; }
    vec3 blur = textureLod(blurTex, gl_FragCoord.xy / (vec2(textureSize(blurTex, 0)) * 2.0), 0.0).rgb;
    outColor = vec4(mix(center.rgb, blur, smoothstep(0.25, 1.5, radius)), center.a);
}
