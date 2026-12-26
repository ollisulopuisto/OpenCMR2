#include "DriveLog.h"
#include "Car.h"
#include "platform/platform.h"
#include "port/sys.h"
#include <string>

unsigned char RallyDataCountryIndex(void);
unsigned char RallyDataStageIndex(void);
int Race_GetPlayerRecordField4(BYTE index);   // whether this player's car is played back

// The last thing of a physics step's controls: gas, brake and wheels as the step will use them.
void DriveLog_Step(const Car *car)
{
    static FILE *file = nullptr;
    static bool tried = false;
    static int rows = 0;
    if (car->index != 0 || !Sys_GetOption("diagnostics.drive_log", 0))
        return;
    if (!tried) {
        tried = true;
        file = std::fopen((std::string(Platform_GetUserDir()) + "drive.csv").c_str(), "a");
        if (file)
            std::fprintf(file, "# start\n%s\n", DriveLog_Header());
        Sys_Log("drive log: %s", file ? "on, drive.csv" : "could not be written");
    }
    if (!file)
        return;
    const double k = 1 / 65536.0;
    DriveLogRow r;
    r.ms = Sys_GetTicksPrecise();
    r.country = RallyDataCountryIndex(); r.stage = RallyDataStageIndex();
    r.replay = Race_GetPlayerRecordField4(0) != 0 ? 1 : 0;
    r.speed = car->speed * k;
    r.wheel = (short)car->wheelSteeringAngle * (360.0 / 4096);
    r.steer = (unsigned char)car->flag0x1d0[1] - (unsigned char)car->flag0x1d0[0];
    r.gas = car->maxThrottleTorque > 0 ? (double)car->throttleTorque / car->maxThrottleTorque : 0;
    r.brake = car->maxBrakeForce > 0 ? (double)car->brakeInput / car->maxBrakeForce : 0;
    r.hand = car->handbrakeForce > 0;
    r.gear = car->gear;
    r.x = car->position.x * k; r.z = car->position.z * k;
    r.slip = DriveLog_Slip(car->right.x * k, car->right.z * k, car->velocity.x * k, car->velocity.z * k);   // right: the driving direction
    char line[256];
    DriveLog_Format(line, sizeof line, r);
    std::fputs(line, file);
    if (++rows % 50 == 0)
        std::fflush(file);
}
