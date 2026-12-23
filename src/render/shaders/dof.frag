#version 450
layout(location = 0) out vec4 outColor;
layout(set = 2, binding = 0) uniform sampler2D sceneTex;
layout(set = 2, binding = 1) uniform sampler2D depthTex;
layout(std140, set = 3, binding = 0) uniform DoFUniforms {
    float focalDistance;
    float focalRange;
    float maxBlur;
    float tunnel;  // 0..1 speed-driven tunnel vision (0 = off, identical to the old pass)
    vec4 extra;    // x aspect ratio, y peripheral (tunnel) blur radius in pixels at full tunnel, z near plane, w far plane (0 = unknown)
    vec4 carRect;  // car screen rectangle (uv, v downwards): x0 y0 x1 y1, from the car's own projected vertices; zeros when unused
    vec4 carMode;  // x blur mode (0 peripheral = the old look, 1 whole scene except the car), y car depth min, z car depth max (log depth position), w feather
    vec4 tunnelFocus; // x focus u, y focus v in gl_FragCoord space (the upload pre-flips per runtime), z 1.0 = valid (0/unset = screen centre, the old look), w reserved
};
float edge01(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }
// The golden-angle disk: tap i is sqrt(i + 0.5) * (cos, sin)(i * 2.39996323). Constants, not computed per tap: over a
// third of this pass was the trigonometry (Apple M2, 2214x1440, tunnel 1.48: 3.07 -> 1.93 ms). tests/shader_tap_tables.py checks them.
const vec2 TAPS[32] = vec2[](
    vec2(0.707106781, 0), vec2(-0.903088752, 0.827303273), vec2(0.138232209, -1.57508471),
    vec2(1.13828488, 1.48469106), vec2(-2.08889275, -0.369495717), vec2(1.97878157, -1.25873886),
    vec2(-0.661863712, 2.4621), vec2(-1.26224587, -2.43037762), vec2(2.73856864, 1.00012088),
    vec2(-2.84902435, 1.17603583), vec2(1.373418, -2.93491448), vec2(1.01492095, 3.23572796),
    vec2(-3.05898356, -1.77274351), vec2(3.58853594, -0.788929546), vec2(-2.19002763, 3.11508892),
    vec2(-0.505947076, -3.90435879), vec2(3.10601889, 2.61775603), vec2(-4.17972782, 0.172844849),
    vec2(3.04879061, -3.03395383), vec2(-0.203975925, 4.41116695), vec2(-2.90093402, -3.47628851),
    vec2(4.59539981, 0.618304572), vec2(-3.89367299, 2.70911621), vec2(1.06397544, -4.72947738),
    vec2(2.46091975, 4.29463316), vec2(-4.81086269, -1.53479645), vec2(4.67314089, -2.15910958),
    vec2(-2.02452143, 4.83749036), vec2(-1.8068407, -5.02347755), vec2(4.80780926, 2.52684985),
    vec2(-5.34026641, 1.40767704), vec2(3.03544432, -4.72081326));
void main()
{
    vec2 pixel = 1.0 / vec2(textureSize(sceneTex, 0));
    vec2 uv = gl_FragCoord.xy * pixel;
    vec4 center = texture(sceneTex, uv);
    float depth = texture(depthTex, uv).r;
    // Raw hardware depth is hyperbolic (depth = far/(far-near) * (1 - near/z)), so with near 0.1 almost
    // every pixel sits above 0.9 and a linear |depth - focus| saturated the blur everywhere. Recover the
    // view distance and measure focus on a log scale between near and far (unit free):
    // 0 = near plane, 1 = far plane.
    float focusPos = depth;
    float viewZ = 1.0e6;   // view distance of this pixel in world units, when the projection is known
    if (extra.z > 0.0 && extra.w > extra.z) {
        float z = extra.z * extra.w / max(extra.w - depth * (extra.w - extra.z), 1e-6);
        viewZ = z;
        focusPos = clamp(log(max(z, extra.z) / extra.z) / log(extra.w / extra.z), 0.0, 1.0);
    }
    float coc = smoothstep(0.0, max(focalRange, 0.001), abs(focusPos - focalDistance));
    float tunnelRadius = 0.0;
    // Tunnel vision: blur grows with distance from the screen centre, and the sharp circle
    // closes as speed rises. The car sits low in the frame (r about 0.5) and stays sharp.
    if (tunnel > 0.0) {
        vec2 focusUv = tunnelFocus.z > 0.5 ? tunnelFocus.xy : vec2(0.5);   // road tracking: clear zone follows the road ahead (cockpit); centre otherwise
        vec2 centered = (uv - focusUv) * 2.0;
        centered.x *= extra.x;
        centered.y *= 0.5; // mirrors kTunnelVerticalScale: bonnet and car (low, centred) stay sharp, the sides blur
        float edge = length(centered);
        float inner = max(mix(1.4, 0.5, tunnel), 0.1);   // mirrors kTunnelInnerMin; tunnel may exceed 1 (overdrive up to 2.0)
        float peripheral = smoothstep(inner, inner + 0.8, edge) * tunnel;
        if (carMode.x > 0.5) {
            // Whole-scene mode: the same speed-driven tunnel strength, but blurring everywhere. The car is kept sharp by a rectangle from its own
            // projected vertices intersected with its depth range, feathered. Not a per-pixel silhouette: the road around the car is also kept sharp.
            float f = carMode.w, zp = 0.012;
            float inU = edge01(carRect.x - f, carRect.x, uv.x) * (1.0 - edge01(carRect.z, carRect.z + f, uv.x));
            float inV = edge01(carRect.y - f, carRect.y, uv.y) * (1.0 - edge01(carRect.w, carRect.w + f, uv.y));
            float inZ = edge01(carMode.y - 2.0 * zp, carMode.y - zp, focusPos) * (1.0 - edge01(carMode.z + zp, carMode.z + 2.0 * zp, focusPos));
            peripheral = tunnel * (1.0 - inU * inV * inZ);
        }
        // Cockpit: carRect.x (peripheral mode only, 0 elsewhere) is a view distance in world units. Pixels nearer than that are the interior
        // (dashboard, wheel, hands, roof): their real depth keeps them out of the tunnel blur, fading in over 40 percent more distance.
        // The road and scenery beyond are blurred as before. A depth test on the pixel, not a screen-position guess.
        if (carMode.x < 0.5 && carRect.x > 0.0) peripheral *= edge01(carRect.x, carRect.x * 1.4, viewZ);
        coc = max(coc, peripheral);
        tunnelRadius = peripheral * extra.y;
    }
    // The peripheral blur has its own radius: dof_blur (about 1 px at the default) is far too small to see.
    float radius = max(coc * max(maxBlur, 0.0), tunnelRadius);
    if (radius < 0.25) { outColor = center; return; }
    // Golden-angle disk: smoother defocus than a box, with foreground rejection
    // to avoid pulling a sharp foreground silhouette into the blurred distance.
    vec3 sum = center.rgb;
    float weight = 1.0;
    // 16 taps up to tunnel strength 1 (unchanged look), growing to 32 at strength 2 so the larger overdrive radius stays dense.
    int taps = 16 + int(16.0 * clamp(tunnel - 1.0, 0.0, 1.0) + 0.5);
    vec2 tapScale = pixel * (radius / sqrt(float(taps)));
    for (int i = 0; i < taps; ++i) {
        vec2 pos = uv + TAPS[i] * tapScale;
        float sampleDepth = textureLod(depthTex, pos, 0.0).r;
        float w = 1.0 - smoothstep(0.002, 0.02, depth - sampleDepth);
        sum += textureLod(sceneTex, pos, 0.0).rgb * w;
        weight += w;
    }
    outColor = vec4(sum / weight, center.a);
}
