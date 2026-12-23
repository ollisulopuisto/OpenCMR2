#include "port/types.h"
#include "platform/testing.h"
#include "ReplayStream.h"
#include "ReplayControls.h"
#include "CameraRecord.h"
#include "Car.h"
#include "Input.h"
#include "Main.h"
#include <cstring>
#include <initializer_list>
#include <cstdio>
extern BYTE *g_playerReplayStreams[8];
void ReplayControls_Update();float ReplayControls_TimeScale();bool ReplayControls_KeyIsReplayKey(int);
extern CameraRecord g_viewRecords[4];
extern Car *g_carBuffer,*g_cars[40];extern short g_carOrderCount,g_carOrder[48];
extern int Car_UpdateEngineNoteFalloff(int*);
static DWORD now;static DWORD ticks(){return now;}static double precise(){return now;}
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line%d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(){
 ReplayStream stream={};stream.playing=1;g_playerReplayStreams[0]=reinterpret_cast<BYTE*>(&stream);
 BYTE keys[256]={};Platform_SetTestKeyboard(keys);
 ReplayControls_Update();CHECK(ReplayControls_TimeScale()==1);
 keys[kReplayKeyPause]=0x80;ReplayControls_Update();CHECK(ReplayControls_TimeScale()==0);
 ReplayControls_Update();CHECK(ReplayControls_TimeScale()==0); // hold is not a second press
 keys[kReplayKeyPause]=0;ReplayControls_Update();keys[kReplayKeyPause]=0x80;ReplayControls_Update();CHECK(ReplayControls_TimeScale()==1);
 CHECK(ReplayControls_KeyIsReplayKey(kReplayKeyPause));
 stream.playing=0;ReplayControls_Update();CHECK(ReplayControls_TimeScale()==1&&!ReplayControls_KeyIsReplayKey(kReplayKeyPause));
 // What the game itself gets to see of the keyboard: every key held, the replay's own taken out.
 auto gameSees=[](int key){memset(CInput::m_keyboardState,0x80,256);CInput::ReadKeyboardState();return CInput::m_keyboardState[key]==0x80;};
 const int comma=0x33,dot=0x34,tab=0x0f,arrowLeft=0xcb,accelerate=0x1e;
 g_viewRecords[0].type=5; // chase camera: the arrows turn it in a replay
 for(int key:{kReplayKeyPause,comma,dot,tab,arrowLeft,accelerate})CHECK(gameSees(key));
 stream.playing=1;
 for(int key:{kReplayKeyPause,comma,dot,tab,arrowLeft})CHECK(!gameSees(key));
 CHECK(gameSees(accelerate));
 g_viewRecords[0].type=3;CHECK(gameSees(arrowLeft)&&!gameSees(kReplayKeyPause)); // from the driver's seat there is nothing to turn
 // The race clock: 25 steps a second, none while paused, and no catching up afterwards.
 PlatformTestClock clock={ticks,nullptr,0,precise};now=10000;Platform_SetTestClock(&clock);
 static Car car;car.simulationRateHz=25;g_cars[0]=g_carBuffer=&car;g_carOrderCount=1;g_carOrder[0]=0;
 auto steps=[&](int frames){int n=0;for(int i=0;i<frames;i++){int unused=0;now+=40;CMain::UpdateFrameTime();Car_UpdateEngineNoteFalloff(&unused);n+=car.simulationStepsRemaining;}return n;};
 auto press=[&](){keys[kReplayKeyPause]=0;ReplayControls_Update();keys[kReplayKeyPause]=0x80;ReplayControls_Update();};
 keys[kReplayKeyPause]=0;ReplayControls_Update();steps(1);
 CHECK(steps(10)==10);
 press();CHECK(steps(25)==0);
 press();CHECK(steps(10)==10);
 press();stream.playing=0;ReplayControls_Update();CHECK(steps(10)==10); // a race started from a paused replay runs
 Platform_SetTestClock(nullptr);g_carBuffer=nullptr;g_cars[0]=nullptr;g_carOrderCount=0;
 Platform_SetTestKeyboard(nullptr);g_playerReplayStreams[0]=nullptr;
 puts("replay keys: pause/hold/release/resume/reset, hidden from the game, race clock stops and goes on");
}
