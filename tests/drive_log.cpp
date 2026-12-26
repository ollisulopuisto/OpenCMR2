// --drive-log (game/DriveLog.h): how much the car slides, and rows that have every column of the header.
#include "DriveLog.h"
#include <algorithm>
#include <cstring>
#include <string>
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL %d: %s\n", __LINE__, #c); ++fails; } }while(0)
static bool near_(double a, double b) { return std::fabs(a - b) < 0.05; }
int main()
{
    CHECK(DriveLog_Slip(0, 1, 0, 1) == 0 && near_(DriveLog_Slip(0, 1, 1, 1), 45) && near_(DriveLog_Slip(0, 1, -1, 1), -45));
    CHECK(near_(DriveLog_Slip(1, 0, 1, -1), 45) && near_(DriveLog_Slip(0, 2, .5, .5), 45));   // whichever way it points, at any speed
    CHECK(DriveLog_Slip(0, 1, .05, .05) == 0 && DriveLog_Slip(0, 1, .2, -1) == 0 && DriveLog_Slip(0, 0, 1, 1) == 0);
    DriveLogRow r; r.ms = 1234567; r.country = 7; r.stage = 10; r.speed = 1.25; r.wheel = -31.5; r.steer = -63; r.gas = 1; r.x = -1023.456; r.z = 88; r.slip = -12.345;
    char line[256]; const int n = DriveLog_Format(line, sizeof line, r);
    CHECK(n > 0 && n < (int)sizeof line && line[n - 1] == '\n');
    const std::string row = line, head = DriveLog_Header();
    CHECK(std::count(row.begin(), row.end(), ',') == std::count(head.begin(), head.end(), ','));
    CHECK(row.find("1234567,7,10,0,1.2500,-31.50,-63,1.000,") == 0);
    if (!fails) std::puts("drive log ok");
    return fails;
}
