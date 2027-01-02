// A game keeps hundreds of textures resident, and every mip level below the top
// of one is dead weight in RAM once the GPU has it: it is only read again if
// something locks it. Gfx_TextureUploaded() frees those levels, and
// Gfx_LockTexture() allocates one back when it is asked for.
//
// This drives the real gfx_core through the null executor: create a mipmapped
// texture and a one-level one, present a frame (the executor takes the upload
// there), and check what is still held.
#include "port/gfx.h"
#include "render/gfx_internal.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" unsigned int Sys_GetTicksPrecise(void) { return 0; }
extern "C" void Sys_Log(const char *, ...) {}
extern "C" void *Sys_GetDesktopSize(void) { return nullptr; }
int Platform_GetSettingInt(const char *, int value) { return value; }
const char *Platform_GetSetting(const char *, const char *value) { return value; }

// The null executor is the one under test; no GPU device is created.
GfxExecutor *Gfx_CreateGpuExecutor() { return nullptr; }

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

// Every byte the texture holds on the CPU.
static size_t Held(GfxTexture *t) {
    size_t n = 0;
    for (int f = 0; f < 6; f++)
        for (int m = 0; m < 16; m++)
            n += t->levels[f][m].size();
    return n;
}

int main() {
#ifdef _WIN32
    _putenv_s("OPENCMR2_HEADLESS", "1");
#else
    setenv("OPENCMR2_HEADLESS", "1", 1);
#endif
    Gfx_SetVideoMode(640, 480, FALSE);

    GfxTexture *t = Gfx_CreateTexture(64, 64, GFX_FORMAT_BGRA8, 7, 0);
    CHECK(t != NULL);
    const size_t full = Held(t);
    CHECK(full > (size_t)64 * 64 * 4);          // level 0 plus the mip chain
    GfxLockedRect lr;
    CHECK(Gfx_LockTexture(t, 0, 0, &lr));
    memset(lr.pixels, 0x40, (size_t)lr.pitch * lr.height);
    Gfx_UnlockTexture(t, 0, 0);

    GfxTexture *flat = Gfx_CreateTexture(16, 16, GFX_FORMAT_BGRA8, 1, 0);
    const size_t flatFull = Held(flat);
    CHECK(Gfx_LockTexture(flat, 0, 0, &lr));
    memset(lr.pixels, 0x11, (size_t)lr.pitch * lr.height);
    Gfx_UnlockTexture(flat, 0, 0);

    // One frame: the executor takes the upload here.
    Gfx_BeginScene();
    Gfx_Present(FALSE);
    Gfx_EndScene();

    const size_t after = Held(t);
    CHECK(t->levels[0][0].size() == (size_t)64 * 64 * 4);   // the top level stays
    CHECK(after == t->levels[0][0].size());                 // the levels below it are gone
    CHECK(Held(flat) == flatFull);                          // a one-level texture is untouched

    // Locking a freed level brings it back at its own size, and the texture is
    // uploaded again.
    CHECK(Gfx_LockTexture(t, 0, 2, &lr));
    CHECK(lr.width == 16 && lr.height == 16);
    CHECK(t->levels[0][2].size() == (size_t)16 * 16 * 4);
    Gfx_UnlockTexture(t, 0, 2);
    CHECK(t->dirty);

    // Generating mipmaps on an uploaded texture writes into levels that are no
    // longer held: they have to come back rather than be written through null.
    Gfx_GenerateMipmaps(t);
    CHECK(t->levels[0][1].size() == (size_t)32 * 32 * 4);
    CHECK(t->levels[0][6].size() == (size_t)1 * 1 * 4);
    CHECK(t->dirty);

    printf("mipmapped 64x64 held %zu bytes before the frame and %zu after\n", full, after);
    if (failures)
        printf("FAILED (%d)\n", failures);
    return failures != 0;
}
