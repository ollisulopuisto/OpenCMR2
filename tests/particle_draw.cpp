// Dust, spray, rain and snow through the game's own drawing (Particle_DrawAll, StageWeather_DrawViewPrecipitation,
// Billboard_Draw, Quad2D_DrawLayer), as recorded for the renderer (capture_executor.h): a car light must reach the drawn
// colour of the particles inside its beam and of no others, and wheel specks must lie along their motion.
#include "port/types.h"
#include "Car.h"
#include "DustPlume.h"
#include "Game.h"
#include "Graphics.h"
#include "LightField.h"
#include "Particle.h"
#include "PrecipitationQuad.h"
#include "SceneNode.h"
#include "Sprite.h"
#include "StageWeather.h"
#include "StageWeatherParticle.h"
#include "Texture.h"
#include "WeatherSidecar.h"
#include "port/sys.h"
#include "capture_executor.h"
#include "test_mesh.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

extern int g_particleCount, g_particleTypeCount, g_nextParticle;
extern Particle *g_particles;
extern ParticleType *g_particleTypes;
extern SceneNode *g_viewNodes[3];
extern SceneNode *g_stageSkyNode;
extern BYTE *g_sceneLightTable;
extern int g_sceneLightDirty;
extern Car *g_carBuffer, *g_cars[40];
extern PrecipitationQuad g_precipitation;
extern Texture *g_rainTexture, *g_splatTexture, *g_snowTextures[3];
extern BillboardDef g_rainSplashBillboard, g_snowBillboard;
void Particle_DrawAll(SceneNode *camera, BYTE view);
void Particle_BuildTriangleStripIndices(void);
void Billboard_Draw(SceneNode *camera);
void Quad2D_DrawLayer(unsigned int layer);
void StageWeather_DrawViewPrecipitation(int index, int view);
void Scene_InitFixedMathTables(void);
void CarEffect_UpdateWheelSurfaceParticles(int car, bool emitParticles);

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "particle draw: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static const int ONE = 65536;
enum { SMOKE = 1, SPRAY, RAIN, SPLASH, SNOW, TEXTURES };
static Texture textures[TEXTURES];
static SceneNode camera;
static Capture *capture;

struct Colour { int r, g, b, a; };
static Colour Of(DWORD c) { return { (int)(c >> 16 & 255), (int)(c >> 8 & 255), (int)(c & 255), (int)(c >> 24) }; }
static bool Same(Colour a, Colour b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

// What was drawn with a texture: one entry for each particle, in order (a billboard is 6 indices, a rain streak 3 vertices).
static std::vector<std::vector<GfxVertex>> Drawn(int texture)
{
    std::vector<std::vector<GfxVertex>> out;
    for (const CapturedDraw &d : capture->draws) {
        if (d.state.stages[0].texture != textures[texture].pSurface) continue;
        const size_t each = texture == RAIN ? 3 : 6;
        for (size_t i = 0; i + each <= d.vertices.size(); i += each)
            out.push_back(std::vector<GfxVertex>(d.vertices.begin() + i, d.vertices.begin() + i + each));
    }
    return out;
}
static std::vector<Colour> Colours(int texture)
{
    std::vector<Colour> out;
    for (const auto &p : Drawn(texture)) out.push_back(Of(p[0].diffuse));
    return out;
}

static void Show()   // the queues, drawn as the game does at the end of a view
{
    Billboard_Draw(&camera);
    Quad2D_DrawLayer(0x10);
    capture->Take();
}

static FixVector At(float x, float y, float z) { return { (int)(x * ONE), (int)(y * ONE), (int)(z * ONE) }; }

static void Lamp(bool on)   // 8 units ahead of the eye, shining away from it along +z, orange
{
    LightField_Clear();
    const FixVector from = At(0, 0, 8), along = At(0, 0, 1);
    if (on) LightField_Add(&from, &along, ONE, ONE, ONE / 2, 0);
}

// Lit orange: red gains most, green about half of that, blue nothing; how see-through it is stays.
static bool LitOrange(Colour plain, Colour lit)
{
    const float r = lit.r / (float)plain.r - 1, g = lit.g / (float)plain.g - 1;
    return r > .1f && std::fabs(g - r / 2) < .06f && lit.b == plain.b && lit.a == plain.a;
}

static Particle MakeParticle(int type, FixVector where, Texture *texture)
{
    Particle p = {};
    p.active = 1;
    p.field0x55 = 1;   // seen by the first view
    p.pType = &g_particleTypes[type];
    p.vector0x1c = p.sourceVector = p.vector0x10 = where;
    p.size = ONE;
    p.type0x53 = 80;
    p.colour[0] = 60; p.colour[1] = 50; p.colour[2] = 40;
    p.texture = texture;
    return p;
}

int main()
{
    capture = Capture::Install();
    for (int i = 0; i < TEXTURES; i++) {
        textures[i].textureId = (USHORT)i;
        textures[i].pSurface = Gfx_CreateTexture(4, 4, GFX_FORMAT_BGRA8, 1, 0);
        GraphicsTestAccess::Textures()[i] = &textures[i];
    }
    GraphicsTestAccess::QuadBuffer(Gfx_CreateVertexBuffer(0x400 * 3));
    for (FixMatrix *m : {&camera.local, &camera.current, &camera.world}) m->right.x = m->up.y = m->forward.z = m->pw = ONE;
    g_viewNodes[0] = &camera;
    Particle_BuildTriangleStripIndices();
    Scene_InitFixedMathTables();

    static Particle pool[400];
    static ParticleType types[40];
    g_particles = pool; g_particleTypes = types; g_particleCount = 400; g_particleTypeCount = 40; g_nextParticle = 0;
    for (ParticleType &t : types) { t.field0x3c = -ONE; t.field0x40 = -ONE; t.field0x44 = ONE; t.field0x48 = ONE; }
    types[DUST_PLUME_TYPE].texture = &textures[SMOKE];

    // ---- dust, spray and chips from the pool: in the beam, beside it, behind the lamp; and exhaust, which does not answer
    Sys_SetOptionTemporary("video.dust_volume", 0);
    Sys_SetOptionTemporary("video.dust_speck_streak", 0);
    Sys_SetOptionTemporary("video.dust_amount", 100);
    const int answering[] = {DUST_PLUME_TYPE, 0x0f, 0x12, 0x1d};
    for (int type : answering) {
        const FixVector places[] = {At(0, 0, 16), At(9, 0, 16), At(0, 0, 4)};
        for (int i = 0; i < 3; i++) pool[i] = MakeParticle(type, places[i], &textures[SPRAY]);
        pool[3] = MakeParticle(0, places[0], &textures[SPRAY]);
        Particle before[4];
        memcpy(before, pool, sizeof before);
        std::vector<Colour> seen[3];
        for (int pass = 0; pass < 3; pass++) {   // option on without a lamp, with it, option off with it
            Sys_SetOptionTemporary("video.particle_light", pass < 2);
            Lamp(pass > 0);
            Particle_DrawAll(&camera, 0);
            Show();
            seen[pass] = Colours(SPRAY);
            CHECK(seen[pass].size() == 4);
        }
        for (int i = 0; i < 4; i++) {
            CHECK(Same(seen[0][i], {60, 50, 40, 80}) && Same(seen[2][i], seen[0][i]));
            CHECK(i == 0 ? LitOrange(seen[0][i], seen[1][i]) : Same(seen[0][i], seen[1][i]));
        }
        CHECK(!memcmp(before, pool, sizeof before));   // drawing changes no particle: a replay stays a replay
    }

    // ---- the same dust as a volume: its lobes carry the light to the renderer
    for (Particle &p : pool) p.active = 0;
    capture->dustVolume = true;
    GfxMatrix view = {}, projection = {};
    view._11 = view._22 = view._33 = view._44 = 1;
    projection._11 = projection._22 = projection._33 = projection._34 = 1; projection._43 = -1;
    Gfx_SetTransform(GFX_TRANSFORM_VIEW, &view);
    Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &projection);
    Gfx_SetVirtualScreen(320, 200);
    GfxViewport all = {};
    all.width = 320; all.height = 200; all.maxZ = 1;
    Gfx_SetViewport(&all);
    Sys_SetOptionTemporary("video.dust_volume", 1);
    Sys_SetOptionTemporary("video.dust_plume_amount", 200);
    types[DUST_PLUME_TYPE].flags = 1;
    types[DUST_PLUME_TYPE].lifetime = DUST_PLUME_LIFE << 16;
    FixVector wheels[] = {At(0, 0, 16), At(12, 0, 16)}, still = {};
    BYTE soil[] = {90, 70, 50, 255};
    for (FixVector &w : wheels) DustPlume_Emit(&w, &still, soil, 0, 1);
    DustPlume_AdvanceWorld(ONE);
    std::vector<GfxDustLobe> lobes[2];
    for (int lit = 0; lit < 2; lit++) {
        Sys_SetOptionTemporary("video.particle_light", 1);
        Lamp(lit);
        capture->lobes.clear();
        Particle_DrawAll(&camera, 0);
        Gfx_FlushDustVolume();
        capture->Take();
        lobes[lit] = capture->lobes;
    }
    CHECK(lobes[0].size() == 2 && lobes[1].size() == 2);
    for (int i = 0; i < 2; i++) {
        const float *plain = lobes[0][i].colourDensity, *lit = lobes[1][i].colourDensity;
        CHECK(lit[3] == plain[3] && lit[2] == plain[2]);
        if (std::fabs(lobes[0][i].centreRadius[0]) < 4) CHECK(lit[0] > plain[0] * 1.1f && lit[1] > plain[1] * 1.04f && lit[0] / plain[0] > lit[1] / plain[1]);
        else CHECK(lit[0] == plain[0] && lit[1] == plain[1]);
    }
    CHECK(std::fabs(lobes[0][0].centreRadius[0] - lobes[0][1].centreRadius[0]) > 8);   // one in the beam, one beside it
    for (Particle &p : pool) p.active = 0;

    // ---- wheel specks lie along their motion on screen; spray does not
    Lamp(false);
    Sys_SetOptionTemporary("video.dust_volume", 0);
    struct { int type; float dx, dy; bool streak; } const moving[] = {
        {0x12, 1, 0, true}, {0x12, 0, 1, true}, {0x10, 1, 1, true}, {0x17, -1, 1, true}, {0x0f, 1, 0, false}, {0x18, 1, 0, false}, {0x12, 0, 0, false}};
    for (int option = 0; option < 2; option++)
        for (const auto &m : moving) {
            Sys_SetOptionTemporary("video.dust_speck_streak", option);
            pool[0] = MakeParticle(m.type, At(0, 0, 16), &textures[SPRAY]);
            pool[0].vector0x10 = At(-m.dx, -m.dy, 16);   // where it was a step ago
            Particle_DrawAll(&camera, 0);
            Show();
            const auto drawn = Drawn(SPRAY);
            CHECK(drawn.size() == 1);
            const float length = std::hypot(m.dx, m.dy), ux = length ? m.dx / length : 1, uy = length ? m.dy / length : 0;
            float along = 0, across = 0;
            for (const GfxVertex &v : drawn[0]) {
                along = std::fmax(along, std::fabs(v.x * ux + v.y * uy));
                across = std::fmax(across, std::fabs(v.x * uy - v.y * ux));
            }
            const bool streak = option && m.streak;
            if (streak) CHECK(along > 1.4f && across < 1.05f && across > .95f);
            else CHECK(std::fabs(drawn[0][0].x) == 1 && std::fabs(drawn[0][0].y) == 1);   // the plain square
        }
    pool[0].active = 0;

    // ---- rain and snow, the original particles and the port's extra ones
    static ViewWeatherState weather;
    static Car car;                          // rain also strikes sparks of water off the followed car: none without its parts
    g_carBuffer = g_cars[0] = &car;
    g_viewWeather = &weather;
    weather.particleCapacity = 400;
    weather.particleCount = 2 << 16;
    weather.precipitationFade = ONE;
    weather.relativeVelocity = At(0, -1, 0);
    g_precipitation.particleScale = ONE / 400;
    g_rainTexture = &textures[RAIN];
    g_splatTexture = &textures[SPLASH];
    for (Texture *&t : g_snowTextures) t = &textures[SNOW];
    Sys_SetOptionTemporary("video.weather_particle_amount", 200);
    for (StageWeatherParticle *p : {g_weatherParticles, g_weatherSidecar})
        for (int i = 0; i < 2; i++) {
            const FixVector at = i ? At(0, 0, 16) : At(12, 0, 16);   // the second in the beam
            p[i] = {};
            p[i].x = at.x; p[i].y = at.y; p[i].z = at.z;
            p[i].wrapped = 1;                                        // it reached the ground: a splash too
            p[i].splashGroundHeight = at.y - (12 << 16);
        }
    for (int pass = 0; pass < 3; pass++) {
        weather.kind = 1;
        for (auto &v : g_precipitation.quad.v) v.colour = 0x1e505050;
        g_rainSplashBillboard.r = g_rainSplashBillboard.g = g_rainSplashBillboard.b = 100;
        g_rainSplashBillboard.top = g_rainSplashBillboard.left = -ONE; g_rainSplashBillboard.bottom = g_rainSplashBillboard.right = ONE;
        Sys_SetOptionTemporary("video.particle_light", pass < 2);
        Lamp(pass > 0);
        if (pass > 0) {   // the splashes are 12 units lower: a second lamp down there
            const FixVector from = At(0, -12, 8), along = At(0, 0, 1);
            LightField_Add(&from, &along, ONE, ONE, ONE / 2, 0);
        }
        StageWeather_DrawViewPrecipitation(0, 0);
        Show();
        const std::vector<Colour> streaks = Colours(RAIN), splashes = Colours(SPLASH);
        static std::vector<Colour> plainStreaks, plainSplashes;
        CHECK(streaks.size() == 4 && splashes.size() == 4);
        if (pass == 0) { plainStreaks = streaks; plainSplashes = splashes; }
        for (int i = 0; i < 4; i++) {
            const bool lit = pass == 1 && i % 2 == 1;
            CHECK(lit ? LitOrange(plainStreaks[i], streaks[i]) : Same(plainStreaks[i], streaks[i]));
            CHECK(lit ? LitOrange(plainSplashes[i], splashes[i]) : Same(plainSplashes[i], splashes[i]));
        }
        CHECK(g_rainSplashBillboard.r == 100 && g_rainSplashBillboard.g == 100);   // the next view starts from the plain colour
    }

    // Snow: a lamp brightens the flakes in its beam (in white: video.snow_glint), at any strength of the glitter.
    weather.kind = 2;
    static SceneNode sky;
    g_stageSkyNode = &sky;
    static BYTE dusk[50 * 4];
    memset(dusk, 0x50, sizeof dusk);
    g_sceneLightTable = dusk;
    g_sceneLightDirty = 0;
    g_stageLighting.intensity = 0;                            // no sun, so that only the lamp can brighten
    for (int amount : {100, 50}) {
        Sys_SetOptionTemporary("video.snow_glint", amount);
        std::vector<Colour> flakes[2];
        for (int lit = 0; lit < 2; lit++) {
            Lamp(lit);
            StageWeather_DrawViewPrecipitation(0, 0);
            Show();
            flakes[lit] = Colours(SNOW);
            CHECK(flakes[lit].size() == 4);
        }
        for (int i = 0; i < 4; i++) CHECK(i % 2 == 1 ? flakes[1][i].r > flakes[0][i].r + 20 : Same(flakes[0][i], flakes[1][i]));
    }

    // Four wheels on gravel, 40 steps: the dust cloud thins in light rain and stays away in heavy rain; what the wheels throw
    // up does not. Falling snow leaves it alone.
    Sys_SetOptionTemporary("video.dust_plume", 1);
    Sys_SetOptionTemporary("video.dust_plume_amount", 200);
    static Car rally;
    static SceneNode bodyNode;
    Place(bodyNode, nullptr, 0, nullptr);
    g_carBuffer = g_cars[0] = &rally;
    rally.pBodyNode = &bodyNode;
    for (int w = 0; w < 4; w++) {
        rally.wheelSurfaceType[w] = 0x16;
        rally.cornerOnGround[w] = 1;
        rally.wheelLoad[w] = 8 * ONE;
    }
    for (int type = 0x10; type <= 0x17; type++) types[type].flags = 1;
    auto spawned = [&](int kind, int strength, bool clouds) {
        weather.kind = kind;
        weather.intensity = strength;
        int n = 0;
        for (int step = 0; step < 40; step++) {
            for (int i = 0; i < g_particleCount; i++) g_particles[i].active = 0;
            CarEffect_UpdateWheelSurfaceParticles(0, true);
            for (int i = 0; i < g_particleCount; i++)
                n += g_particles[i].active && (g_particles[i].pType == &g_particleTypes[DUST_PLUME_TYPE]) == clouds;
        }
        return n;
    };
    const int dry = spawned(0, 0, true), light = spawned(1, 26214, true);   // the game's light, middle and heavy rain
    CHECK(dry == 160);
    CHECK(light > 10 && light < 60);
    CHECK(spawned(1, 45875, true) == 0 && spawned(1, ONE, true) == 0);
    CHECK(spawned(2, ONE, true) == dry);
    CHECK(spawned(1, ONE, false) > 40);

    capture->Take();
    puts("particle draw: lamps on dust, spray, chips, dust volume, rain and snow; wheel specks along their motion; no dust cloud in rain");
    return 0;
}
