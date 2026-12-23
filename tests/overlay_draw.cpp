// The F10 panel, the camera readout and the replay's own line are drawn in front of the world and of the pause menu.
// The game's view drawing (Game_DrawSceneViewport) runs with something queued in the world, in the background layer
// and in the menu's layer, and the order of the recorded draws is read back (capture_executor.h).
#include "port/types.h"
#include "CameraRecord.h"
#include "Car.h"
#include "Font.h"
#include "Game.h"
#include "Graphics.h"
#include "GraphicsOptions.h"
#include "ReplayStream.h"
#include "SceneNode.h"
#include "Sprite.h"
#include "Texture.h"
#include "platform/testing.h"
#include "port/sys.h"
#include "capture_executor.h"
#include "test_mesh.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

extern BYTE *g_playerReplayStreams[8];
extern Car *g_carBuffer, *g_cars[40];
extern Graphics *g_pGraphics;
extern SceneNode *g_viewNodes[3];
void Particle_BuildTriangleStripIndices(void);
void Billboard_Add(BillboardDef *def, Texture *texture);
void DebugOverlays_RequestView(int view);
void TuningPanel_Update();
int Game_DrawSceneViewport(SceneNode *root, SceneNode *camera, void *rect, int bit, BYTE flag);
void Tri2D_Init(void);

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "overlay draw: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

enum { WORLD = 1, LETTERS, TEXTURES };
static Texture textures[TEXTURES];
static Capture *capture;
static SceneNode camera;

static const BYTE kBackdrop[4] = {200, 10, 10, 255}, kMenu[4] = {10, 200, 10, 128};   // red, green, blue, alpha
static const DWORD kPanel = 0x0c1016;   // the dark ground the overlays lay under their text

// One letter for each step, repeats dropped: B background layer, W world, | end of the world, M the pause menu,
// O an overlay's ground, T an overlay's text.
static std::string View()
{
    short rect[4] = {0, 0, 640, 480}, all[4] = {0, 0, 640, 480};
    BYTE back[4], menu[4];
    memcpy(back, kBackdrop, 4); memcpy(menu, kMenu, 4);
    Sprite_FillRect(nullptr, all, back, 4);
    Sprite_FillRect(nullptr, all, menu, 1);
    BillboardDef dust = {};
    dust.pos.z = 10 << 16; dust.top = dust.left = -65536; dust.bottom = dust.right = 65536; dust.a = 255;
    Billboard_Add(&dust, &textures[WORLD]);
    DebugOverlays_RequestView(0);
    Game_DrawSceneViewport(nullptr, &camera, rect, 0, 1);
    capture->Take();
    std::string order;
    bool ended = false;
    for (const CapturedDraw &d : capture->draws) {
        if (d.afterWorld && !ended) { order += '|'; ended = true; }
        char step = '?';
        const DWORD colour = d.transformed ? d.flat[0].color & 0xffffff : 0;
        if (!d.transformed) step = d.state.stages[0].texture == textures[WORLD].pSurface ? 'W' : '?';
        else if (d.state.stages[0].texture == textures[LETTERS].pSurface) step = 'T';
        else if (colour == 0xc80a0a) step = 'B';
        else if (colour == 0x0ac80a) step = 'M';
        else if (colour == kPanel || colour == 0) step = 'O';
        if (order.empty() || order.back() != step) order += step;
    }
    return order;
}

int main()
{
    namespace fs = std::filesystem;
    const fs::path back = fs::current_path(), dir = fs::temp_directory_path() / ("cmr-overlay-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    fs::current_path(dir);
    std::ofstream("opencmr2.ini", std::ios::binary) << "[video]\n";

    capture = Capture::Install();
    for (int i = 0; i < TEXTURES; i++) {
        textures[i].textureId = (USHORT)i;
        textures[i].width = textures[i].height = 8;
        textures[i].pSurface = Gfx_CreateTexture(8, 8, GFX_FORMAT_BGRA8, 1, 0);
        GraphicsTestAccess::Textures()[i] = &textures[i];
    }
    g_pGraphics->resX = 640;
    g_pGraphics->resY = 480;
    // A font in which every character is the same letter.
    static FontHeader header;
    static FontGlyph glyph;
    static short map[256];
    header.glyphCount = 1; header.lineHeight = 8; header.spaceWidth = 4;
    glyph.width = glyph.height = 8;
    static FontSlot fonts[2];
    for (FontSlot &f : fonts) { f.pHeader = &header; f.pGlyphs = &glyph; f.pTexture = &textures[LETTERS]; f.pCharMap = map; f.loaded = 1; }
    g_fonts = fonts;
    g_fontCount = 2;
    Place(camera, nullptr, 0, nullptr);
    g_viewNodes[0] = &camera;
    Particle_BuildTriangleStripIndices();
    Tri2D_Init();
    static Car car;
    g_carBuffer = g_cars[0] = &car;
    BYTE keys[256] = {};
    Platform_SetTestKeyboard(keys);
    TuningPanel_Update();

    Sys_SetOptionTemporary("video.debug_draw", 1);
    CHECK(View() == "BW|MOT");               // the camera readout
    Sys_SetOptionTemporary("video.debug_draw", 0);
    CHECK(View() == "BW|M");                 // nothing open: the view as it is
    keys[68] = 0x80;                          // F10
    TuningPanel_Update();
    keys[68] = 0;
    TuningPanel_Update();
    CHECK(View() == "BW|MOT");               // the panel, over the pause menu too
    CHECK(View() == "BW|MOT");               // in every frame
    for (int i = 0; i < 3; i++) { keys[68] = 0x80; TuningPanel_Update(); keys[68] = 0; TuningPanel_Update(); }

    static ReplayStream stream;
    stream.playing = 1;
    g_playerReplayStreams[0] = (BYTE *)&stream;
    CHECK(View() == "BW|MOT");               // the replay's clock and keys
    stream.playing = 0;
    CHECK(View() == "BW|M");

    Platform_SetTestKeyboard(nullptr);
    fs::current_path(back);
    std::error_code ignored;
    fs::remove_all(dir, ignored);
    puts("overlay draw: F10 panel and replay line lie over the world and the menu");
    return 0;
}
