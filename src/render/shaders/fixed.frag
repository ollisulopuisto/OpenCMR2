#version 450

layout(location = 0) in vec4 inDiffuse;
layout(location = 1) in vec4 inSpecular;
layout(location = 2) in vec4 inTex0;
layout(location = 3) in vec4 inTex1;
layout(location = 4) in float inFog;
layout(location = 5) in float inEyeDepth;
layout(location = 6) in vec3 inEyePosition;
layout(location = 7) in vec4 inLightPosition;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D tex0;
layout(set = 2, binding = 1) uniform samplerCube cube0;
layout(set = 2, binding = 2) uniform sampler2D tex1;
layout(set = 2, binding = 3) uniform samplerCube cube1;
layout(set = 2, binding = 4) uniform sampler2D backdrop;   // Gfx_CaptureBackdrop
layout(set = 2, binding = 5) uniform sampler2D native0;
layout(set = 2, binding = 6) uniform sampler2D native1;
layout(set = 2, binding = 7) uniform sampler2D shadowMap;   // directional light shadow map

layout(std140, set = 3, binding = 0) uniform FragmentUniforms {
    ivec4 stage0;       // colour op, colour arg1, colour arg2, alpha op
    ivec4 stage0b;      // alpha arg1, alpha arg2, texture kind (0 none, 1 2D, 2 cube, 3 bump, 4 distance field, 5 menu dot, 6 vector icon), scaled point filter
    ivec4 stage1;
    ivec4 stage1b;
    vec4 textureFactor;
    ivec4 alphaTest;    // enabled, compare function, debug object mask (1 = paint magenta), -
    vec4 alphaRef;      // reference / 255
    vec4 fogColor;
    ivec4 fogMode;      // fog enabled, table mode (3 linear), specular enabled, -
    vec4 fogParams;     // start, end
    vec4 bumpMatrix;    // m00, m01, m10, m11 (of the bump stage)
    vec4 bumpLuminance; // scale, offset
    vec4 distanceFade;  // distance where the fade into the backdrop starts, ends; on (z != 0)
    vec4 shadowParams;  // x: bias, y: enabled, z: PCF radius in texels, -
    vec4 bodyDirt; // amount, soil RGB
};

const int TOP_DISABLE = 1, TOP_SELECTARG1 = 2, TOP_SELECTARG2 = 3, TOP_MODULATE = 4, TOP_MODULATE2X = 5,
          TOP_MODULATE4X = 6, TOP_ADD = 7, TOP_ADDSIGNED = 8, TOP_ADDSIGNED2X = 9, TOP_SUBTRACT = 10,
          TOP_BUMPENVMAP = 22, TOP_BUMPENVMAPLUMINANCE = 23;

vec4 Arg(int arg, vec4 current, vec4 texel)
{
    vec4 v;
    switch (arg & 0xf) {
    case 0: v = inDiffuse; break;
    case 1: v = current; break;
    case 2: v = texel; break;
    case 3: v = textureFactor; break;
    case 4: v = inSpecular; break;
    default: v = current; break;
    }
    if ((arg & 0x10) != 0)
        v = vec4(1.0) - v;
    if ((arg & 0x20) != 0)
        v = v.aaaa;
    return v;
}

vec4 Op(int op, vec4 a, vec4 b)
{
    switch (op) {
    case TOP_SELECTARG1: return a;
    case TOP_SELECTARG2: return b;
    case TOP_MODULATE: return a * b;
    case TOP_MODULATE2X: return clamp(a * b * 2.0, 0.0, 1.0);
    case TOP_MODULATE4X: return clamp(a * b * 4.0, 0.0, 1.0);
    case TOP_ADD: return clamp(a + b, 0.0, 1.0);
    case TOP_ADDSIGNED: return clamp(a + b - 0.5, 0.0, 1.0);
    case TOP_ADDSIGNED2X: return clamp((a + b - 0.5) * 2.0, 0.0, 1.0);
    case TOP_SUBTRACT: return clamp(a - b, 0.0, 1.0);
    default: return a;
    }
}

// A point-filtered texture through a linear sampler: filtered smoothly where
// it is scaled, the nearest texel, as the point filter reads it, where it
// keeps its size.
vec4 SampleScaledPoint(sampler2D t2, vec2 uv)
{
    vec2 size = vec2(textureSize(t2, 0));
    vec2 t = uv * size;
    vec2 d = fwidth(t);
    t = mix(floor(t) + 0.5, t, bvec2(abs(d.x - 1.0) > 0.01, abs(d.y - 1.0) > 0.01));
    return textureLod(t2, t / size, 0.0);
}

// A distance field in alpha (0.5 on the edge): its coverage of the pixel,
// with an edge one pixel wide at any scale.
vec4 SampleDistanceField(sampler2D t2, vec2 uv)
{
    vec4 t = texture(t2, uv);
    float w = max(fwidth(t.a), 1e-5);
    return vec4(t.rgb, clamp((t.a - 0.5) / w + 0.5, 0.0, 1.0));
}

// The large matrix sprite is a white circle in a padded cell: 11 pixels
// across in the 16x16 set, 18 in the 32x32 set. Keep its original coverage
// at native size and below; enlarged, evaluate its edge at screen resolution.
// The surrounding game code still controls every dot's position and colour.
vec4 SampleMenuDot(sampler2D t2, vec2 uv)
{
    vec2 size = vec2(textureSize(t2, 0));
    vec2 p = uv * size;
    if (all(greaterThanEqual(fwidth(p), vec2(0.999))))
        return SampleScaledPoint(t2, uv);
    float radius = size.x < 24.0 ? 5.5 : 9.0;
    float distance = length(p - vec2(radius)) - radius;
    float coverage = clamp(0.5 - distance / max(fwidth(distance), 1e-5), 0.0, 1.0);
    return vec4(1.0, 1.0, 1.0, coverage);
}

float IconCoverage(float distance)
{
    return clamp((distance - 0.5) / max(fwidth(distance), 1e-5) + 0.5, 0.0, 1.0);
}

vec4 SampleVectorIcon(sampler2D field, sampler2D original, vec2 uv, int scaledPoint)
{
    // The original image remains bound, including its compressed format.
    // Native-size and smaller draws therefore preserve the original pixels.
    vec2 pixels = uv * vec2(textureSize(original, 0));
    if (all(greaterThanEqual(fwidth(pixels), vec2(0.999))))
        return scaledPoint != 0 ? SampleScaledPoint(original, uv) : texture(original, uv);
    // Keep the field's filter footprint inside its band. Padded matrix
    // points touch the texture edges; sampling a palette band there would
    // turn transparent padding into thin lines across adjacent map cells.
    vec2 halfTexel = 0.5 / vec2(textureSize(field, 0));
    vec2 fieldUV = clamp(uv * vec2(1.0, 1.0 / 3.0), halfTexel,
                         vec2(1.0, 1.0 / 3.0) - halfTexel);
    vec4 distances = textureLod(field, fieldUV, 0.0);
    vec3 colour = textureLod(field, fieldUV + vec2(0.0, 1.0 / 3.0), 0.0).rgb;
    vec3 detail = textureLod(field, fieldUV + vec2(0.0, 2.0 / 3.0), 0.0).rgb;
    float ink = distances.r > 0.5 ? IconCoverage(distances.g) : 1.0;
    return vec4(mix(detail, colour, ink), IconCoverage(distances.b));
}

vec4 Sample(int kind, int scaledPoint, sampler2D t2, samplerCube tc, sampler2D original, vec4 coord)
{
    if (kind == 2)
        return texture(tc, coord.xyz);
    if (kind == 0)
        return vec4(1.0);
    if (kind == 4)
        return SampleDistanceField(t2, coord.xy);
    if (kind == 5)
        return SampleMenuDot(t2, coord.xy);
    if (kind == 6)
        return SampleVectorIcon(t2, original, coord.xy, scaledPoint);
    if (scaledPoint != 0)
        return SampleScaledPoint(t2, coord.xy);
    return texture(t2, coord.xy);
}

float SignedByte(float v)
{
    float b = floor(v * 255.0 + 0.5);
    return (b >= 128.0 ? b - 256.0 : b) / 128.0;
}

bool Compare(int func, float a, float b)
{
    switch (func) {
    case 1: return false;
    case 2: return a < b;
    case 3: return a == b;
    case 4: return a <= b;
    case 5: return a > b;
    case 6: return a != b;
    case 7: return a >= b;
    default: return true;
    }
}

// Shadow filter taps without their rotation: tap i is sqrt((i + 0.5) / 12) * (cos, sin)(i * 2.39996323) (Shadow_FilterTap).
const vec2 SHADOW_TAPS[12] = vec2[](
    vec2(0.204124145, 0), vec2(-0.260699267, 0.238821884), vec2(0.0399042015, -0.454687792),
    vec2(0.32859454, 0.428593391), vec2(-0.603011395, -0.106664226), vec2(0.571225035, -0.363366609),
    vec2(-0.191063596, 0.71074705), vec2(-0.364378996, -0.701589586), vec2(0.790556672, 0.288710031),
    vec2(-0.822442487, 0.339492301), vec2(0.396471627, -0.847236832), vec2(0.292982443, 0.934074206));

void main()
{
    vec4 current = inDiffuse;
    vec2 bumpOffset = vec2(0.0);
    float luminance = 1.0;

    // Stage 0.
    if (stage0.x != TOP_DISABLE) {
        if (stage0.x == TOP_BUMPENVMAP || stage0.x == TOP_BUMPENVMAPLUMINANCE) {
            vec4 bump = texture(tex0, inTex0.xy);
            float du = SignedByte(bump.r), dv = SignedByte(bump.g);
            bumpOffset = vec2(du * bumpMatrix.x + dv * bumpMatrix.z, du * bumpMatrix.y + dv * bumpMatrix.w);
            if (stage0.x == TOP_BUMPENVMAPLUMINANCE)
                luminance = clamp(bump.b * bumpLuminance.x + bumpLuminance.y, 0.0, 1.0);
        } else {
            vec4 texel = Sample(stage0b.z, stage0b.w, tex0, cube0, native0, inTex0);
            vec4 color = Op(stage0.x, Arg(stage0.y, current, texel), Arg(stage0.z, current, texel));
            float alpha = stage0.w == TOP_DISABLE ? current.a
                                                  : Op(stage0.w, Arg(stage0b.x, current, texel), Arg(stage0b.y, current, texel)).a;
            current = vec4(color.rgb, alpha);
        }
        // Stage 1. Its commonest use, the converted trees' card colour (video.tree_match_lighting:
        // colour = current * texture factor, alpha = current's), is computed directly: the general
        // path below gives the same values (Op's a * b, SELECTARG1) but runs its texture kind, Arg
        // and Op switches for every fragment of every tree.
        if (stage1 == ivec4(TOP_MODULATE, 1, 3, TOP_SELECTARG1) && stage1b.x == 1) {
            current = vec4((current * textureFactor).rgb, current.a);
        } else if (stage1.x != TOP_DISABLE) {
            vec4 coord = inTex1 + vec4(bumpOffset, 0.0, 0.0);
            vec4 texel = Sample(stage1b.z, stage1b.w, tex1, cube1, native1, coord);
            texel.rgb *= luminance;
            vec4 color = Op(stage1.x, Arg(stage1.y, current, texel), Arg(stage1.z, current, texel));
            float alpha = stage1.w == TOP_DISABLE ? current.a
                                                  : Op(stage1.w, Arg(stage1b.x, current, texel), Arg(stage1b.y, current, texel)).a;
            current = vec4(color.rgb, alpha);
        }
    }

    // Non-destructive pigment overlay on qualified paint draws only. UVs
    // anchor the mottling to the car rather than the screen/camera.
    if(bodyDirt.x>0.){
        vec2 uv=inTex0.xy;
        float coarse=.5+.5*sin(uv.x*91.+sin(uv.y*47.)*2.3)*sin(uv.y*103.);
        float speck=fract(sin(dot(floor(uv*256.),vec2(12.9898,78.233)))*43758.5453);
        float cover=clamp(bodyDirt.x*(.25+.75*coarse)+bodyDirt.x*speck*.15,0.,.82);
        float shade=clamp(dot(current.rgb,vec3(.299,.587,.114))*1.8,.18,1.);
        current.rgb=mix(current.rgb,bodyDirt.yzw*shade,cover);
    }
    if (fogMode.z != 0)
        current.rgb = clamp(current.rgb + inSpecular.rgb, 0.0, 1.0);

    if (alphaTest.x != 0 && !Compare(alphaTest.y, floor(current.a * 255.0 + 0.5), floor(alphaRef.x * 255.0 + 0.5)))
        discard;

    // Debug object mask (video.debug_object_mask): repaint the followed car's own draws, depth tested against the scene.
    if (alphaTest.z != 0) {
        outColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }

    if (fogMode.x != 0) {
        float f = inFog;
        if (fogMode.y == 3) {
            float range = fogParams.y - fogParams.x;
            f = range != 0.0 ? clamp((fogParams.y - inEyeDepth) / range, 0.0, 1.0) : 1.0;
        }
        current.rgb = mix(fogColor.rgb, current.rgb, f);
    }

    // Toward the far plane the scenery dissolves into the sky and backdrop
    // behind it, the back buffer's pixel as it was before the scenery. By the
    // distance from the eye, not the depth along the view, so that a point
    // fades the same however the view turns.
    if (distanceFade.z != 0.0) {
        float f = smoothstep(distanceFade.x, distanceFade.y, length(inEyePosition));
        if (f > 0.0)
            current.rgb = mix(current.rgb, texelFetch(backdrop, ivec2(gl_FragCoord.xy), 0).rgb, f);
    }

    // Directional light shadow map: fragments in shadow are darkened. The
    // light-space position is interpolated from the vertex shader; perspective
    // divide and a small PCF filter soften the shadow edges.
    if (shadowParams.y != 0.0) {
        vec4 l = inLightPosition;
        if (l.w > 0.0) {
            l /= l.w;
            // SDL GPU uses D3D depth [0,1] and top-left texture coordinates.
            l.xy = vec2(l.x * 0.5 + 0.5, 0.5 - l.y * 0.5);
            float bias = shadowParams.x;
            float vis = 1.0;
            if (l.x >= 0.0 && l.x <= 1.0 && l.y >= 0.0 && l.y <= 1.0 && l.z >= 0.0 && l.z <= 1.0) {
                // Rotated golden-angle (Vogel) disk, mirrored by Shadow_FilterTap in
                // src/render/shadow_filter.h. The old 5-tap cross left stair-steps on
                // the car silhouette; a per-pixel rotation turns them into soft noise.
                float radius = (0.5 + max(shadowParams.z, 0.0)) / float(textureSize(shadowMap, 0).x);   // Shadow_FilterRadius
                float rot = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
                vec2 turn = vec2(cos(rot), sin(rot)) * radius;
                float lit = 0.0;
                for (int i = 0; i < 12; i++) {
                    vec2 tap = SHADOW_TAPS[i];
                    vec2 o = vec2(tap.x * turn.x - tap.y * turn.y, tap.x * turn.y + tap.y * turn.x);
                    lit += (l.z - bias) <= textureLod(shadowMap, l.xy + o, 0.0).r ? 1.0 : 0.0;
                }
                vis = lit / 12.0;
            }
            // Preserve ambient/base detail rather than crushing shadows to black.
            current.rgb *= mix(0.55, 1.0, vis);
        }
    }
    outColor = current;
}
