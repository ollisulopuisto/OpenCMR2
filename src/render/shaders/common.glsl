// Shared by the fixed-function emulation shaders. Matrices are Direct3D's
// row-vector matrices uploaded as they are, so in GLSL they act transposed:
// v * M (D3D) == M_glsl * v.

struct Light {
    vec4 diffuse;
    vec4 specular;
    vec4 ambient;
    vec4 position;      // eye space; w: type (1 point, 2 spot, 3 directional)
    vec4 direction;     // eye space; w: range
    vec4 attenuation;   // a0, a1, a2, falloff
    vec4 spot;          // cos(theta / 2), cos(phi / 2), enabled, -
};

layout(std140, set = 1, binding = 0) uniform VertexUniforms {
    mat4 worldView;
    mat4 world;               // model-to-world, for shadow map space
    mat4 lightViewProj;       // light's view * projection, for shadow mapping
    mat4 projection;
    mat4 textureMatrix[2];
    vec4 materialDiffuse;
    vec4 materialAmbient;
    vec4 materialSpecular;
    vec4 materialEmissive;
    vec4 globalAmbient;     // w: material power
    Light lights[8];
    ivec4 lightFlags;       // lighting, colour vertex, specular, local viewer
    ivec4 sources;          // diffuse, specular, ambient, emissive (0 material, 1 colour 1, 2 colour 2)
    ivec4 fogFlags;         // vertex fog mode (3 linear) when fog is on, normalise normals, fog from specular alpha, -
    vec4 fogParams;         // start, end, -, -
    ivec4 texCoordIndex;    // stage 0, stage 1, texture transform 0, texture transform 1
    vec4 target;            // render target width, height; viewport half-pixel offset x, y (NDC)
    vec4 wind;              // Gfx_SetWind: offset of the top, leaf rustle, bottom, height (0: still)
    vec4 windPhase;         // the four waves of the rustle
};

// Tree sway in model space, the same for the picture and the shadow. Mirrors SceneryMotion::ApplyWind (checked by
// tests/tree_wind_render.cpp): the base stays, the crown leans along x and its texture shifts a little.
void Wind(inout vec3 position, inout vec2 uv)
{
    if (wind.w <= 0.0)
        return;
    float y = (position.y - wind.z) / wind.w, lean = clamp(y, 0.0, 1.0);
    position.x += wind.x * lean * lean;
    float crown = clamp((y - 0.35) / 0.3, 0.0, 1.0);
    float edge = clamp(min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y)) / 0.06, 0.0, 1.0);
    vec4 wave = sin(windPhase + vec4(uv.x * 37.0 + uv.y * 23.0, uv.y * 41.0 - uv.x * 53.0,
                                     uv.x * 29.0 - uv.y * 43.0, uv.x * 47.0 + uv.y * 31.0));
    uv += wind.y * crown * edge * vec2(0.6 * wave.x + 0.4 * wave.y, 0.6 * wave.z + 0.4 * wave.w);
}
