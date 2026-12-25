// --replay-export inside the game: what ReplayExport.h asks for (replay_export.cpp runs its rules with stand-ins) reaches
// the real mixer, the race clock, the race's frame and the main menu. Sound goes to SDL's dummy device.
#include "port/types.h"
#include "Car.h"
#include "Frontend.h"
#include "Graphics.h"
#include "Menu.h"
#include "ReplayControls.h"
#include "ReplayExport.h"
#include "ReplayStream.h"
#include "main.h"
#include "platform/testing.h"
#include "port/audio.h"
#include "capture_executor.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <vector>

extern BYTE *g_playerReplayStreams[8];
extern Car *g_carBuffer, *g_cars[40];
extern short g_carOrderCount, g_carOrder[48];
extern Graphics *g_pGraphics;
int Car_UpdateEngineNoteFalloff(int *);
void Race_UpdateFrameEffects(int step);
void FrontendMenu_EnterMain(Menu *menu, int param);

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "replay export hooks: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static DWORD now = 10000;
static DWORD Ticks() { return now; }
static double Precise() { return now; }

static int Mixer()   // while the export holds it, nobody else takes a sample, and the export gets each one once
{
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    CHECK(Audio_Init(44100, 2));
    const int rate = Audio_GetOutputRate(), channels = Audio_GetOutputChannels();
    CHECK(rate > 0 && channels > 0);
    const DWORD length = (DWORD)rate * 2;   // two seconds, rising evenly
    AudioBuffer *buffer = Audio_CreateBuffer(rate, 16, 1, length * 2);
    void *data = nullptr, *more = nullptr;
    DWORD bytes = 0, moreBytes = 0;
    CHECK(buffer && Audio_LockBuffer(buffer, 0, length * 2, &data, &bytes, &more, &moreBytes) && bytes == length * 2);
    for (DWORD i = 0; i < length; i++) ((short *)data)[i] = (short)(i / 8);
    Audio_UnlockBuffer(buffer);

    const int slice = rate / 25;
    std::vector<short> a((size_t)slice * channels), b(a), c(a);
    CHECK(Audio_MixOffline(a.data(), slice) == 0);          // the device is running: hands off
    Audio_SetPaused(TRUE);
    Audio_SetExportHold(TRUE);
    Audio_Play(buffer, FALSE);
    CHECK(Audio_MixOffline(a.data(), slice) == slice);
    Audio_SetPaused(FALSE);                                  // the window gets the focus back
    CHECK(Audio_IsPaused());
    SDL_Delay(150);                                          // a running device would have taken three slices or more
    CHECK(Audio_MixOffline(b.data(), slice) == slice);
    CHECK(Audio_MixOffline(c.data(), slice) == slice);
    const int first = a[(size_t)(slice - 1) * channels], step = b[(size_t)(slice - 1) * channels] - first;
    CHECK(first > 50 && step > 50);
    CHECK(std::abs(c[(size_t)(slice - 1) * channels] - first - 2 * step) <= 2);
    CHECK(std::abs(step - slice * first / (slice - 1)) <= 2);   // the second follows the first without a gap
    // Volume counts once: 6.02 dB down is half (it was applied twice, a quarter).
    for (LONG volume : {0, -602, -2000}) {
        Audio_SetVolume(buffer, volume);
        Audio_SetPlayPosition(buffer, length);                   // bytes: one second in, loud enough to measure
        CHECK(Audio_MixOffline(a.data(), slice) == slice);
        const float full = (float)(length / 2 + slice - 1) / 8, wanted = volume == 0 ? full : volume == -602 ? full / 2 : full / 10;
        CHECK(std::abs(a[(size_t)(slice - 1) * channels] - wanted) <= full / 100 + 2);
    }
    Audio_SetExportHold(FALSE);
    Audio_SetPaused(FALSE);
    CHECK(!Audio_IsPaused() && Audio_MixOffline(a.data(), slice) == 0);
    Audio_ReleaseBuffer(buffer);
    return 0;
}

int main(int argc, char **argv)
{
    // ffmpeg is looked for and its verdict is waited for: here cmake stands in, which can succeed and fail on demand.
    CHECK(argc == 2);
    const char *good[] = {"cmake", "-E", "true", nullptr}, *bad[] = {"cmake", "-E", "false", nullptr};
    CHECK(Sys_RunAndWait(argv[1], good) == 0 && Sys_RunAndWait(argv[1], bad) != 0);
    CHECK(Sys_RunAndWait("opencmr2-no-such-program", good) != 0);
    CHECK(!Sys_CommandExists("opencmr2-no-such-program") && !Sys_CommandExists(""));

    Capture::Install();
    if (Mixer()) return 1;

    static ReplayStream stream;
    stream.playing = 1;
    g_playerReplayStreams[0] = (BYTE *)&stream;
    BYTE keys[256] = {};
    Platform_SetTestKeyboard(keys);
    const PlatformTestClock clock = {Ticks, nullptr, 0, Precise};
    Platform_SetTestClock(&clock);
    static Car car;
    car.simulationRateHz = 25;
    g_cars[0] = g_carBuffer = &car;
    g_carOrderCount = 1;
    auto steps = [&](int frames) {
        int n = 0;
        for (int i = 0; i < frames; i++) {
            int unused = 0;
            now += 40;
            CMain::UpdateFrameTime();
            Car_UpdateEngineNoteFalloff(&unused);
            n += car.simulationStepsRemaining;
        }
        return n;
    };
    steps(1);
    CHECK(steps(10) == 10);                                  // no export: the replay runs by the clock

    ReplayExport::State &s = ReplayExport::S();
    s = ReplayExport::State();
    s.init = s.enabled = s.started = true;
    steps(1);
    CHECK(steps(25) == 0);                                   // a picture is being saved: the race waits, however long
    s.heldMs += ReplayExport::kStepMs;
    CHECK(steps(25) == 1);                                   // saved: one step, not the second that went by
    s.heldMs += ReplayExport::kStepMs;
    CHECK(steps(1) == 1);

    s.pending = true;                                        // each frame of the race asks whether the picture is there
    s.serial = Gfx_GetCaptureSerial();
    CHECK(s.waitFrames == 0);
    g_carOrderCount = 0;                                     // no car is drawn here
    Race_UpdateFrameEffects(0);
    CHECK(s.waitFrames == 1);

    Audio_SetExportHold(TRUE);
    static Menu menu;                                        // back to the main menu: the export ends and lets go
    FrontendMenu_EnterMain(&menu, 0);
    CHECK(s.done);
    Audio_SetPaused(TRUE);
    Audio_SetPaused(FALSE);
    CHECK(!Audio_IsPaused());

    Platform_SetTestClock(nullptr);
    Platform_SetTestKeyboard(nullptr);
    Audio_Shutdown();
    puts("replay export hooks: mixer held, race clock waits for each picture, frame and menu hooks run");
    return 0;
}
