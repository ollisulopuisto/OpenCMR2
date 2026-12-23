// Which speed effects the race hands the renderer in each view (Race_ApplySpeedEffectParams): all of them while
// driving, in a replay only in the view from the driver's seat, never in the drone's. No window, no game data.
#include "port/types.h"
#include "Car.h"
#include "CameraRecord.h"
#include "ReplayStream.h"
#include "FixedPoint.h"
#include "Graphics.h"
#include "port/sys.h"
#include "capture_executor.h"
#include <cstdio>
#include <initializer_list>

extern void Race_ApplySpeedEffectParams();
extern void View_SetPlayerProjection(unsigned int player);
extern int g_viewZooms[2], g_viewNearPlanes[2], g_viewFarPlanes[2];
extern Car *g_cars[40];
extern BYTE *g_playerReplayStreams[8];
extern CameraRecord g_viewRecords[4];
extern BYTE g_activeViewRecord[4], g_playerCameraMode[8], g_droneVariant[8];

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "race speed effects feed: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main()
{
    static Car car;
    static ReplayStream stream;
    Capture *capture = Capture::Install();
    g_cars[0] = &car;
    car.speed = 98304;   // 1.5 world units/s, the full-speed scale of these effects
    Sys_SetOptionTemporary("video.speed_effects", 1);
    Sys_SetOptionTemporary("video.speed_streak", 100);
    Sys_SetOptionTemporary("video.tunnel_vision", 130);
    Sys_SetOptionTemporary("video.vapor_trails", 1);
    Sys_SetOptionTemporary("video.speed_fov_hold", 0);
    Sys_SetOptionTemporary("video.camera_operator", 0);
    auto apply = [&](int view, bool replay) {
        g_viewRecords[g_activeViewRecord[0]].type = view;
        stream.playing = replay;
        g_playerReplayStreams[0] = (BYTE *)&stream;
        capture->Forget();
        Race_ApplySpeedEffectParams();
    };
    const int chase = 5, bonnet = 4, cockpit = 3;
    for (int view : {chase, bonnet, cockpit}) {
        apply(view, false);
        CHECK(capture->cleared == 0 && capture->streak > .9f && capture->focus > 1.2f && capture->vapor > .9f);
    }
    // Replay: from outside the car the picture is a film of it, so the driver's impressions go at once.
    for (int view : {chase, bonnet}) {
        apply(view, true);
        CHECK(capture->cleared == 1 && capture->streak <= 0 && capture->focus <= 0 && capture->vapor <= 0);
    }
    apply(cockpit, true);
    CHECK(capture->cleared == 0 && capture->streak > .9f && capture->focus > 1.2f && capture->vapor <= 0);
    // The drone: its pilot does not feel the speed, driving or in a replay.
    Sys_SetOptionTemporary("video.camera_operator", 1);
    g_playerCameraMode[g_activeViewRecord[0]] = 4;
    g_droneVariant[g_activeViewRecord[0]] = 1;
    apply(chase, false);
    CHECK(capture->cleared == 1 && capture->streak <= 0 && capture->focus <= 0 && capture->vapor > .9f);
    // Drawing the drone's view says so to the renderer once more: a late speed update must not come through.
    static Graphics graphics;
    graphics.resX = 640;
    graphics.resY = 480;
    g_pGraphics = &graphics;
    CGraphics::m_projectionScale = 1;
    g_viewZooms[0] = g_viewNearPlanes[0] = 65536;
    g_viewFarPlanes[0] = 1000 * 65536;
    View_SetPlayerProjection(0);
    CHECK(capture->suppressed == 1);
    g_droneVariant[g_activeViewRecord[0]] = 0;
    View_SetPlayerProjection(0);
    CHECK(capture->suppressed == 0);
    apply(chase, false);
    CHECK(capture->cleared == 0 && capture->streak > .9f);
    // The menu's switch holds the screen effects at zero; the vapour trails have their own.
    Sys_SetOptionTemporary("video.speed_effects", 0);
    apply(chase, false);
    CHECK(capture->cleared == 1 && capture->streak <= 0 && capture->focus <= 0 && capture->vapor > .9f);
    Sys_SetOptionTemporary("video.speed_effects", 1);
    // Standing still there is nothing to feel; settings at 0 feed 0.
    car.speed = 0;
    apply(chase, false);
    CHECK(capture->cleared == 0 && capture->streak == 0 && capture->focus == 0);
    car.speed = 98304;
    Sys_SetOptionTemporary("video.speed_streak", 0);
    Sys_SetOptionTemporary("video.tunnel_vision", 0);
    Sys_SetOptionTemporary("video.vapor_trails", 0);
    apply(chase, false);
    CHECK(capture->streak == 0 && capture->focus == 0 && capture->vapor == 0);
    puts("race speed effects feed: driving, replay views, switches");
    return 0;
}
