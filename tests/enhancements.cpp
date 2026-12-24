#include <vector>
#include "platform/enhancements.h"
#include "platform/process_stream.h"
#include "platform/testing.h"
#include "render/gpu_startup_options.h"
#include "Input.h"
#include "GameInfo.h"
#include "InstallInfo.h"
#include "platform/platform.h"
#include "port/sys.h"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <string>
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line%d %s\n",__LINE__,#x);return 1;}}while(0)
void write(fs::path p,std::string s){fs::create_directories(p.parent_path());std::ofstream(p)<<s;}
std::string read(fs::path p){std::ifstream f(p);return std::string(std::istreambuf_iterator<char>(f),{});}
int main(){
 EnhancementOptions e;std::string error;
 CHECK(Sys_GetOption("video.fog_amount",65)==20); // real settings path, no INI or CLI

 {EnhancementOptions hedge;std::string e2;auto run=[&](std::string value){std::string a[]={"test","--strip-hedge",value};char*av[]={a[0].data(),a[1].data(),a[2].data()};int i=1;e2.clear();return hedge.Consume(i,3,av,e2);};
 CHECK(run("1")&&e2.empty()&&hedge.overrides["video.strip_hedge"]==1);
 CHECK(run("0")&&e2.empty()&&hedge.overrides["video.strip_hedge"]==0);
 CHECK(run("2")&&!e2.empty());CHECK(run("x")&&!e2.empty());}
 {EnhancementOptions g;std::string e2;auto run=[&](std::string value){std::string a[]={"test","--generic-strips",value};char*av[]={a[0].data(),a[1].data(),a[2].data()};int i=1;e2.clear();return g.Consume(i,3,av,e2);};
 CHECK(run("1")&&e2.empty()&&g.overrides["video.generic_strips"]==1);
 CHECK(run("0")&&e2.empty()&&g.overrides["video.generic_strips"]==0);
 CHECK(run("2")&&!e2.empty());}

 {EnhancementOptions pack;char a0[]="test",a1[]="--asset-upgrades";char*av[]={a0,a1};int i=1;CHECK(pack.Consume(i,2,av,error)&&error.empty());pack.Apply();CHECK(pack.trees=="shell"&&pack.treeCoverage=="all"&&pack.spectators=="animated"&&pack.textures=="uprez"&&pack.roads=="round"&&pack.overrides["video.texture_uprez"]==1&&pack.overrides["video.road_round"]==1);}

 {EnhancementOptions road;std::string a[]={"test","--roads","curved"};char*av[]={a[0].data(),a[1].data(),a[2].data()};int k=1;CHECK(road.Consume(k,3,av,error)&&error.empty()&&road.roads=="curved"&&!road.NeedsPack());road.Apply();CHECK(road.overrides.size()==1&&road.overrides["video.road_round"]==0);a[2]="original";av[2]=a[2].data();k=1;CHECK(road.Consume(k,3,av,error)&&error.empty()&&road.roads=="original");road.Apply();CHECK(road.overrides["video.road_round"]==0);{EnhancementOptions none;none.Apply();CHECK(!none.overrides.count("video.road_round"));}a[2]="round";av[2]=a[2].data();k=1;{EnhancementOptions r;CHECK(r.Consume(k,3,av,error)&&error.empty()&&r.roads=="round"&&!r.NeedsPack());r.Apply();CHECK(r.overrides["video.road_round"]==1);}
 {EnhancementOptions v;std::string b[]={"test","--road-crest-rounding","1"};char*bv[]={b[0].data(),b[1].data(),b[2].data()};int j=1;CHECK(v.Consume(j,3,bv,error)&&error.empty());v.Apply();CHECK(v.overrides["video.road_crest_rounding"]==1);
  b[2]="0";bv[2]=b[2].data();j=1;CHECK(v.Consume(j,3,bv,error)&&error.empty());v.Apply();CHECK(v.overrides["video.road_crest_rounding"]==0);b[2]="2";bv[2]=b[2].data();j=1;CHECK(v.Consume(j,3,bv,error)&&!error.empty());error.clear();
  // Default off: neither the asset upgrades nor round roads turn it on.
  {EnhancementOptions w;std::string d[]={"test","--bank-rounding","1"};char*dv[]={d[0].data(),d[1].data(),d[2].data()};int i=1;CHECK(w.Consume(i,3,dv,error)&&error.empty()&&w.overrides["video.bank_rounding"]==1);d[2]="2";dv[2]=d[2].data();i=1;CHECK(w.Consume(i,3,dv,error)&&!error.empty());error.clear();}
  {EnhancementOptions w;std::string d[]={"test","--smooth-cutouts","1"};char*dv[]={d[0].data(),d[1].data(),d[2].data()};int i=1;CHECK(w.Consume(i,3,dv,error)&&error.empty()&&w.overrides["video.smooth_cutouts"]==1);d[2]="2";dv[2]=d[2].data();i=1;CHECK(w.Consume(i,3,dv,error)&&!error.empty());error.clear();}
  EnhancementOptions p;std::string c[]={"test","--asset-upgrades"};char*cv[]={c[0].data(),c[1].data()};j=1;CHECK(p.Consume(j,2,cv,error)&&error.empty());p.Apply();CHECK(!p.overrides.count("video.road_crest_rounding"));}
 {EnhancementOptions v;std::string b[]={"test","--road-round-variation","35"};char*bv[]={b[0].data(),b[1].data(),b[2].data()};int j=1;CHECK(v.Consume(j,3,bv,error)&&error.empty());v.Apply();CHECK(v.overrides["video.road_round_variation"]==35);
  b[2]="101";bv[2]=b[2].data();j=1;EnhancementOptions w;w.Consume(j,3,bv,error);CHECK(!error.empty());error.clear();}
 a[2]="finland1";av[2]=a[2].data();k=1;{EnhancementOptions r;CHECK(r.Consume(k,3,av,error)&&error.empty()&&r.roads=="finland1");r.Apply();CHECK(r.overrides["video.road_round"]==0);}
 a[2]="bad";av[2]=a[2].data();k=1;CHECK(road.Consume(k,3,av,error)&&!error.empty());error.clear();}

 {EnhancementOptions texture;std::string a[]={"test","--textures","france1"};char*av[]={a[0].data(),a[1].data(),a[2].data()};int k=1;CHECK(texture.Consume(k,3,av,error)&&error.empty()&&texture.textures=="france1"&&!texture.NeedsPack());texture.Apply();CHECK(texture.overrides["video.texture_uprez"]==0);a[2]="wrong";av[2]=a[2].data();k=1;CHECK(texture.Consume(k,3,av,error)&&!error.empty());error.clear();}
 std::string args[]={"test","--trees","crossed","--spectators","original","--driver-names","real"};
 char *argv[7];for(int i=0;i<7;i++)argv[i]=args[i].data();
 for(int i=1;i<7;i++)CHECK(e.Consume(i,7,argv,error));
 e.Apply();CHECK(error.empty()&&e.NeedsPack());CHECK(e.overrides["video.tree_overrides"]==1&&e.overrides["video.spectator_overrides"]==0&&e.overrides["video.real_driver_names"]==1);
 args[2]="bogus";for(int i=0;i<7;i++)argv[i]=args[i].data();int i=1;CHECK(e.Consume(i,7,argv,error)&&!error.empty());
 std::string effectArgs[]={"test","--effect","dust_volume=off"};char *ef[]={effectArgs[0].data(),effectArgs[1].data(),effectArgs[2].data()};
 error.clear();i=1;CHECK(e.Consume(i,3,ef,error)&&error.empty()&&e.overrides["video.dust_volume"]==0);
 effectArgs[2]="unknown=on";ef[2]=effectArgs[2].data();i=1;CHECK(e.Consume(i,3,ef,error)&&!error.empty());
 std::string windArgs[]={"test","--tree-wind","off"};char *wv[]={windArgs[0].data(),windArgs[1].data(),windArgs[2].data()};
 error.clear();i=1;CHECK(e.Consume(i,3,wv,error)&&error.empty());e.Apply();CHECK(e.overrides["video.tree_wind"]==0);
 {EnhancementOptions t;std::string e2;auto run=[&](std::vector<std::string> a){std::vector<char*> v;for(auto&x:a)v.push_back(x.data());e2.clear();for(int k=1;k<(int)v.size();k++)if(!t.Consume(k,(int)v.size(),v.data(),e2))return false;return true;};
  CHECK(run({"t","--sun-glare","40"})&&e2.empty()&&t.overrides["video.sun_glare"]==40);
  CHECK(run({"t","--capture-stage","2:0"})&&e2.empty()&&t.captureCountry==2&&t.captureStage==0);
  for(const char*ok:{"0:9","7:10","8:10","8:11","9:0","9:7"})CHECK(run({"t","--capture-stage",ok})&&e2.empty()&&t.captureCountry==ok[0]-'0'&&t.captureStage==atoi(ok+2));
  for(const char*bad:{"0:11","8:0","8:12","9:8","10:0","0:-1"})CHECK(run({"t","--capture-stage",bad})&&!e2.empty());
  CHECK(t.captureTour==0);CHECK(run({"t","--capture-tour","12"})&&e2.empty()&&t.captureTour==12);CHECK(run({"t","--capture-tour=200"})&&e2.empty()&&t.captureTour==200);
  for(const char*bad:{"0","201","x","5x","-3",""}){CHECK(run({"t","--capture-tour",bad})&&!e2.empty());}CHECK(t.captureTour==200);
  CHECK(run({"t","--capture-stage","1"})&&!e2.empty());CHECK(run({"t","--capture-stage","1:2x"})&&!e2.empty());
  CHECK(run({"t","--sun-glare","101"})&&!e2.empty());CHECK(run({"t","--sun-glare","-1"})&&!e2.empty());
  CHECK(run({"t","--speed-fov","12","--speed-motes-stretch=60","--speed-motes-amount","250"})&&e2.empty());
  CHECK(t.overrides["video.speed_fov"]==12&&t.overrides["video.speed_motes_stretch"]==60&&t.overrides["video.speed_motes_amount"]==250);
  CHECK(run({"t","--speed-fov","501"})&&!e2.empty());CHECK(run({"t","--speed-fov","x"})&&!e2.empty());CHECK(run({"t","--speed-motes-stretch","101"})&&!e2.empty());
  CHECK(run({"t","--speed-motes-amount","301"})&&!e2.empty());CHECK(run({"t","--test-preset","bad"})&&!e2.empty());
  CHECK(run({"t","--camera-roll","30"})&&e2.empty());
  CHECK(t.overrides["video.camera_roll"]==30);
  CHECK(run({"t","--camera-roll","101"})&&!e2.empty());
  CHECK(run({"t","--camera-shake-style","dynamic"})&&e2.empty());
  CHECK(t.overrides["video.camera_shake_dynamic"]==1);
  CHECK(run({"t","--camera-shake-style=classic"})&&e2.empty());
  CHECK(t.overrides["video.camera_shake_dynamic"]==0);
  CHECK(run({"t","--camera-shake-style","wild"})&&!e2.empty());
  CHECK(run({"t","--drone-distance","50","--speed-fov-cockpit=25","--cockpit-blur-clear","16"})&&e2.empty());
  CHECK(t.overrides["video.drone_distance"]==50&&t.overrides["video.speed_fov_cockpit"]==25&&t.overrides["video.cockpit_blur_clear"]==16);
  CHECK(run({"t","--drone-distance","49"})&&!e2.empty());CHECK(run({"t","--drone-distance","151"})&&!e2.empty());CHECK(run({"t","--speed-fov-cockpit","101"})&&!e2.empty());CHECK(run({"t","--cockpit-blur-clear","61"})&&!e2.empty());
  EnhancementOptions p;t=p;CHECK(run({"t","--test-preset","overdo","--speed-fov","5","--effect","motion_blur=off"})&&e2.empty());t.Apply();
  CHECK(t.overrides["video.speed_fov"]==5&&t.overrides["video.speed_fov_hold"]==1&&t.overrides["video.motion_blur"]==0&&t.overrides["video.speed_motes"]==0&&!t.overrides.count("video.speed_motes_stretch")&&t.overrides["video.dof_blur"]==100&&t.overrides["video.dof_blur_max_px"]==16&&t.overrides["video.speed_streak"]==100);
  t=p;CHECK(run({"t","--test-preset","overdo","--effect","speed_motes=on"})&&e2.empty());t.Apply();CHECK(t.overrides["video.speed_motes"]==1);   // legacy motes stay opt-in and beat the preset
  t=p;CHECK(run({"t","--test-preset","overdo","--speed-streak","0"})&&e2.empty());t.Apply();CHECK(t.overrides["video.speed_streak"]==0);   // explicit flag wins over the preset
  t=p;CHECK(run({"t","--test-preset","overdo","--speed-hold","0","--dof-focus-car","0"})&&e2.empty());t.Apply();CHECK(t.overrides["video.speed_fov_hold"]==0&&t.overrides["video.dof_focus_car"]==0);   // explicit flags beat the preset
  t=p;CHECK(run({"t","--test-preset","overdo"})&&e2.empty());t.Apply();CHECK(t.overrides["video.speed_fov_hold"]==1&&t.overrides["video.dof_focus_car"]==1);   // preset default unchanged except focus
  t=p;CHECK(run({"t","--test-preset","overdo"})&&e2.empty());t.Apply();CHECK(t.overrides["video.motion_blur"]==0);   // motion blur retired: the overdo preset never enables it (owner decision 2026-11-18)
  t=p;CHECK(run({"t","--test-preset","atmosphere"})&&e2.empty());t.Apply();CHECK(!t.overrides.count("video.motion_blur"));   // atmosphere never touches motion blur either
  t=p;CHECK(run({"t","--test-preset","overdo"})&&e2.empty());t.Apply();CHECK(!t.overrides.count("video.fog")&&!t.overrides.count("video.air_motes")&&!t.overrides.count("video.god_rays"));   // overdo never enables atmosphere; --all-mods look unchanged
  t=p;CHECK(run({"t","--test-preset","atmosphere"})&&e2.empty());t.Apply();
  CHECK(t.overrides["video.fog"]==1&&t.overrides["video.fog_amount"]==65&&t.overrides["video.fog_glow"]==100&&t.overrides["video.fog_clear"]==60&&t.overrides["video.fog_lights"]==40&&t.overrides["video.fog_spatial"]==1&&t.overrides["video.fog_evolve"]==60&&t.overrides["video.air_motes"]==1&&t.overrides["video.air_motes_amount"]==500&&t.overrides["video.snow_glint"]==100&&t.overrides["video.god_rays"]==1&&t.overrides["video.god_rays_amount"]==80);   // exaggerated atmosphere starting look, with the light shafts
  CHECK(!t.overrides.count("video.speed_fov"));   // atmosphere leaves the overdo speed look alone
  t=p;CHECK(run({"t","--test-preset","atmosphere","--fog-amount","40","--effect","air_motes=off"})&&e2.empty());t.Apply();
  CHECK(t.overrides["video.fog_amount"]==40&&t.overrides["video.air_motes"]==0);   // explicit flags beat the atmosphere preset
  t=p;CHECK(run({"t","--test-preset","atmosphere","--fog-clear","60","--fog-cull","1"})&&e2.empty());t.Apply();
  CHECK(t.overrides["video.fog_clear"]==60&&t.overrides["video.fog_cull"]==1);   // fog clear/cull flags parse and override the preset defaults
  CHECK(run({"t","--fog-clear","201"})&&!e2.empty());CHECK(run({"t","--fog-clear","x"})&&!e2.empty());CHECK(run({"t","--fog-cull","2"})&&!e2.empty());
  t=p;CHECK(run({"t","--fog-probe","1"})&&e2.empty());t.Apply();
  CHECK(t.overrides["video.fog_probe"]==1);   // one-shot fog depth probe flag parses
  CHECK(run({"t","--fog-probe","2"})&&!e2.empty());
  t=p;CHECK(run({"t","--cockpit-extend-probe","1"})&&e2.empty());t.Apply();
  CHECK(t.overrides["video.cockpit_extend_probe"]==1);   // extension visibility probe flag parses
  CHECK(run({"t","--cockpit-extend-probe","2"})&&!e2.empty());
  t=p;CHECK(run({"t","--fog-spatial","1","--fog-evolve","-40"})&&e2.empty());t.Apply();
  CHECK(t.overrides["video.fog_spatial"]==1&&t.overrides["video.fog_evolve"]==60);   // signed CLI stored 0..200 neutral 100
  CHECK(run({"t","--fog-spatial","2"})&&!e2.empty());CHECK(run({"t","--fog-evolve","101"})&&!e2.empty());CHECK(run({"t","--fog-evolve","-101"})&&!e2.empty());
  t=p;CHECK(run({"t","--test-preset","foggy"})&&!e2.empty());   // unknown preset reports an error
  t=p;CHECK(run({"t","--test-preset","overdo,atmosphere"})&&e2.empty());t.Apply();
  CHECK(t.overrides["video.speed_fov"]==100&&t.overrides["video.fog"]==1&&t.overrides["video.air_motes_amount"]==500);   // combined preset: usual overdo look plus exaggerated atmosphere
  t=p;CHECK(run({"t","--test-preset","off,atmosphere"})&&!e2.empty());   // off does not combine
  t=p;CHECK(run({"t","--speed-hold","1"})&&e2.empty());t.Apply();CHECK(t.overrides["video.speed_fov_hold"]==1&&!t.overrides.count("video.dof_focus_car"));   // without the preset only what was asked
  t=p;CHECK(run({"t","--fov-preview","40"})&&e2.empty());t.Apply();CHECK(t.overrides["video.fov_preview"]==40);
  CHECK(run({"t","--fov-preview","0"})&&e2.empty());CHECK(run({"t","--fov-preview","19"})&&!e2.empty());CHECK(run({"t","--fov-preview","151"})&&!e2.empty());CHECK(run({"t","--fov-preview","x"})&&!e2.empty());
  CHECK(run({"t","--speed-hold","2"})&&!e2.empty());CHECK(run({"t","--dof-focus-car","x"})&&!e2.empty());
  CHECK(run({"t","--speed-streak","101"})&&!e2.empty());CHECK(run({"t","--speed-streak","x"})&&!e2.empty());
  t=p;CHECK(run({"t","--effect","vapor_trails=on","--effect","speed_lines=off"})&&e2.empty());t.Apply();CHECK(t.overrides["video.vapor_trails"]==1&&t.overrides["video.speed_lines"]==0);CHECK(run({"t","--effect","vapor_trails=maybe"})&&!e2.empty());
  CHECK(run({"t","--speed-motes-size","250"})&&e2.empty()&&t.overrides["video.speed_motes_size"]==250);CHECK(run({"t","--speed-motes-size","49"})&&!e2.empty());CHECK(run({"t","--speed-motes-size","801"})&&!e2.empty());
  CHECK(run({"t","--dof-blur-max-px","8"})&&e2.empty()&&t.overrides["video.dof_blur_max_px"]==8);CHECK(run({"t","--dof-blur-max-px","0"})&&!e2.empty());CHECK(run({"t","--dof-blur-max-px","41"})&&!e2.empty());
  CHECK(run({"t","--camera-move-type","5=30"})&&e2.empty()&&t.overrides["video.camera_move_type5"]==30);CHECK(run({"t","--camera-move-type","7=30"})&&!e2.empty());CHECK(run({"t","--camera-move-type","5=201"})&&!e2.empty());CHECK(run({"t","--camera-move-type","5"})&&!e2.empty());
CHECK(run({"t","--camera-move-chase","-60"})&&e2.empty()&&t.overrides["video.camera_move_chase"]==-60);CHECK(run({"t","--camera-move-cockpit","5"})&&e2.empty()&&t.overrides["video.camera_move_cockpit"]==5);CHECK(run({"t","--camera-move-car","201"})&&!e2.empty());
  CHECK(run({"t","--cockpit-eye-shift","-40"})&&e2.empty()&&t.overrides["video.cockpit_eye_shift"]==-40);CHECK(run({"t","--cockpit-eye-shift","101"})&&!e2.empty());CHECK(run({"t","--cockpit-eye-shift","x"})&&!e2.empty());
  CHECK(run({"t","--tree-rustle","150","--spectator-irregular","0"})&&e2.empty()&&t.overrides["video.tree_rustle"]==150&&t.overrides["video.spectator_irregular"]==0);CHECK(run({"t","--tree-rustle","301"})&&!e2.empty());CHECK(run({"t","--spectator-irregular","2"})&&!e2.empty());CHECK(run({"t","--tree-match-lighting","0"})&&e2.empty()&&t.overrides["video.tree_match_lighting"]==0);CHECK(run({"t","--tree-match-lighting=1"})&&e2.empty()&&t.overrides["video.tree_match_lighting"]==1);CHECK(run({"t","--tree-match-lighting","2"})&&!e2.empty());CHECK(run({"t","--spectator-react","1"})&&e2.empty()&&t.overrides["video.spectator_react"]==1);CHECK(run({"t","--spectator-react=0"})&&e2.empty()&&t.overrides["video.spectator_react"]==0);CHECK(run({"t","--spectator-react","2"})&&!e2.empty());
  CHECK(run({"t","--tree-coverage","all","--spectator-gain","250"})&&e2.empty()&&t.treeCoverage=="all"&&t.spectatorGain==250);CHECK(run({"t","--tree-coverage","some"})&&!e2.empty());CHECK(run({"t","--spectator-gain","99"})&&!e2.empty());CHECK(run({"t","--spectator-gain","401"})&&!e2.empty());
  {EnhancementOptions q2;t=q2;CHECK(run({"t","--test-preset","overdo"})&&e2.empty());t.Apply();CHECK(t.overrides["video.tunnel_vision"]==130&&t.overrides["video.tunnel_lines"]==1);   // the preset follows the new default
   EnhancementOptions q3;t=q3;CHECK(run({"t","--test-preset","overdo","--tunnel-vision","120","--tunnel-lines=0"})&&e2.empty());t.Apply();CHECK(t.overrides["video.tunnel_vision"]==120&&t.overrides["video.tunnel_lines"]==0);   // explicit flags beat the preset
   {EnhancementOptions b;t=b;CHECK(run({"t","--tree-rows","1"})&&e2.empty());t.Apply();CHECK(t.overrides["video.tree_rows"]==1);CHECK(run({"t","--tree-rows","2"})&&!e2.empty());}
   {EnhancementOptions b;t=b;CHECK(run({"t","--brush-volume","1"})&&e2.empty());t.Apply();CHECK(t.overrides["video.brush_volume"]==1);}
   {EnhancementOptions b;t=b;CHECK(run({"t","--brush-volume","2"})&&!e2.empty());}
   {EnhancementOptions b;t=b;CHECK(run({"t"})&&e2.empty());t.Apply();CHECK(t.overrides.count("video.brush_volume")==0);}   // default stays off
   EnhancementOptions q4;t=q4;CHECK(run({"t","--tunnel-vision","201"})&&!e2.empty());CHECK(run({"t","--tunnel-lines","2"})&&!e2.empty());
   {EnhancementOptions q6;t=q6;CHECK(run({"t","--tunnel-track","0"})&&e2.empty());t.Apply();CHECK(t.overrides["video.tunnel_track"]==0);CHECK(run({"t","--tunnel-track","2"})&&!e2.empty());}
   {EnhancementOptions q7;t=q7;CHECK(run({"t","--particle-light","1"})&&e2.empty());t.Apply();CHECK(t.overrides["video.particle_light"]==1);   // particle light response (ParticleLight.h)
    t=q7;CHECK(run({"t","--particle-light=0"})&&e2.empty());t.Apply();CHECK(t.overrides["video.particle_light"]==0);
    t=q7;CHECK(run({"t","--particle-light","2"})&&!e2.empty());
    t=q7;CHECK(run({"t","--test-preset","atmosphere"})&&e2.empty());t.Apply();CHECK(t.overrides["video.particle_light"]==1);
    t=q7;CHECK(run({"t","--test-preset","atmosphere","--particle-light","0"})&&e2.empty());t.Apply();CHECK(t.overrides["video.particle_light"]==0);}
   EnhancementOptions q5;t=q5;CHECK(run({"t","--speed-fov","500"})&&e2.empty());CHECK(t.overrides["video.speed_fov"]==500);}
  EnhancementOptions q;t=q;CHECK(run({"t","--effect","bloom=on"})&&e2.empty());t.Apply();CHECK(!t.overrides.count("video.speed_fov")&&!t.overrides.count("video.dof_blur"));}
 auto root=fs::temp_directory_path()/(std::string("cmr-enhancements-")+std::to_string(SDL_GetPerformanceCounter()));
 auto game=root/"owned game",user=root/"profile";
 write(game/"Game/Bigfiles/common.bfl","base");write(game/"FrontEnd/common.bfl","front");write(game/"Sounds/surface.bfl","sound");
 write(game/"CountrySpecific/Europe/englishtext.bfl","text");write(game/"SetupRep/640/common.bfl","setup");
 write(user/"opencmr2.ini","[video]\ndriver_name_overrides=1\nscenery_overrides=1\ntree_overrides=1\n");
 write(user/"pps/valued.pps","driver progress");write(user/"gamesave/race.rcs","race save");
 std::string ini=read(user/"opencmr2.ini");
 SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);
 std::string actual[]={"test","--data",game.string(),"--user-dir",user.string(),"--trees","original","--spectators","original","--driver-names","original"};
 char *av[11];for(int j=0;j<11;j++)av[j]=actual[j].data();
 CHECK(Platform_Init(11,av));CHECK(Sys_GetOption("video.tree_overrides",1)==0&&Sys_GetOption("video.spectator_overrides",1)==0&&Sys_GetOption("video.driver_name_overrides",1)==0);
 CHECK(std::string(Platform_GetUserDir())==user.string()+"/");Platform_Shutdown();
 CHECK(read(user/"pps/valued.pps")=="driver progress"&&read(user/"gamesave/race.rcs")=="race save"&&read(user/"opencmr2.ini")==ini);
 // Starting without flags resets transient overrides, not the persisted profile.
 SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);
 CHECK(Platform_Init(5,av));CHECK(Sys_GetOption("video.tree_overrides",1)==1);Platform_Shutdown();
 // Fog defaults and overrides pass through the actual startup/settings path.
 SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(5,av));CHECK(Sys_GetOption("video.fog_amount",65)==20);Platform_Shutdown();
 write(user/"opencmr2.ini",ini+"fog_amount=37\n");
 SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(5,av));CHECK(Sys_GetOption("video.fog_amount",65)==37);Platform_Shutdown();
 std::string fogArgs[]={"test","--data",game.string(),"--user-dir",user.string(),"--fog-amount","20","--test-preset","atmosphere"};
 char* fv[9];for(int j=0;j<9;j++)fv[j]=fogArgs[j].data();
 SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(9,fv));CHECK(Sys_GetOption("video.fog_amount",65)==20);Platform_Shutdown();
 CHECK(read(user/"opencmr2.ini")==ini+"fog_amount=37\n");write(user/"opencmr2.ini",ini);
 // Option cache: repeated lookups are served from the cache, and every way an option changes
 // (temporary override, saved menu change, a fresh launch with another INI) is visible at once.
 {SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(5,av));
  unsigned long long h0=0,m0=0,h1=0,m1=0;Sys_GetOptionCacheStats(&h0,&m0);
  for(int k=0;k<100;k++)CHECK(Sys_GetOption("video.fog_amount",65)==20);
  Sys_GetOptionCacheStats(&h1,&m1);CHECK(h1-h0>=99&&m1-m0<=1);
  CHECK(Sys_GetOption("video.fog_amount",11)==20);                       // a different fallback, same stored value
  Sys_SetOptionTemporary("video.fog_amount",44);CHECK(Sys_GetOption("video.fog_amount",65)==44);
  CHECK(Sys_SetOption("video.fog_amount",55));CHECK(Sys_GetOption("video.fog_amount",65)==55);
  char key[32];snprintf(key,sizeof key,"video.%s","fog_amount");CHECK(Sys_GetOption(key,65)==55);
  snprintf(key,sizeof key,"video.%s","fog_glow");CHECK(Sys_GetOption(key,65)==Sys_GetOption("video.fog_glow",65)); // reused buffer, new name
  Platform_Shutdown();write(user/"opencmr2.ini",ini+"[video]\nfog_amount=12\n");
  SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(5,av));
  CHECK(Sys_GetOption("video.fog_amount",65)==12);Platform_Shutdown();write(user/"opencmr2.ini",ini);}
 // Same startup reader the actual GPU constructor uses, not a log-only check.
 std::string aa[]={"test","--data",game.string(),"--user-dir",user.string(),"--effect=spatial_aa=on","--effect","metalfx_spatial=on"};
 char* aaArgs[8];for(int j=0;j<8;j++)aaArgs[j]=aa[j].data();
 SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(8,aaArgs));auto gpu=GPUStartupOptions::Read();CHECK(gpu.spatialAA&&gpu.metalFXSpatial);
 CHECK(std::string(Sys_GetLaunchSummary(2)).find("CLI effects:2")!=std::string::npos);
 for(int i=0;i<3;i++){std::string summary=Sys_GetLaunchSummary(i);CHECK(summary.find(user.string())==std::string::npos&&summary.find("/tmp/")==std::string::npos);}

 CHECK(Platform_GetSettingInt("video.spatial_aa",0)==0&&Platform_GetSettingInt("video.metalfx_spatial",0)==0);Platform_Shutdown();
 CHECK(read(user/"opencmr2.ini")==ini);SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(5,av));gpu=GPUStartupOptions::Read();CHECK(!gpu.spatialAA&&!gpu.metalFXSpatial);Platform_Shutdown();
 // Per-launch keys reach real gameplay polling, not persisted records/menu keys.
 write(user/"Configuration/Controller.rcf","sentinel saved controls");
 std::string bound[]={"test","--data",game.string(),"--user-dir",user.string(),"--bind-key","left=A","--bind-key","right=D"};
 char *bv[9];for(int j=0;j<9;j++)bv[j]=bound[j].data();SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(9,bv));
 auto &device=CInput::m_availableDevices[0];device.type=1;device.keyboard.steerLeftKey=0xcb;device.keyboard.steerRightKey=0xcd;
 BYTE keys[256]={};
 Platform_SetTestKeyboard(keys);
 CGameInfo::m_fixedMenuKeys=0;keys[0x1e]=0x80;Input_Update();CInput::ReadKeyboardDevice(&device);CHECK(device.held==1&&device.keyboard.steerLeftKey==0xcb);
 keys[0x1e]=0;keys[0xcb]=0x80;Input_Update();CInput::ReadKeyboardDevice(&device);CHECK(device.held==0);
 CGameInfo::m_fixedMenuKeys=1;Input_Update();CInput::ReadKeyboardDevice(&device);CHECK(device.held==1);
 CHECK(read(user/"Configuration/Controller.rcf")=="sentinel saved controls");
 // Explicit in-game save serializes only actual control edits, never CLI keys.
 char installPath[]=".";CInstallInfo::SetGameHDPath(installPath);CInput::m_playerControllers[0]=0;CInput::m_playerControllers[1]=1;
 memset(CInput::m_controllerInfo,0,sizeof CInput::m_controllerInfo);CInput::m_controllerInfo[0].keys[0]=0x2c;
 strcpy(CInput::m_controllerInfo[0].keyNames[0],"Z");
 // The merged input layer persists controls.ini, never Controller.rcf; the
 // edit enters the bindings layer the way LoadControllerInfo imports legacy
 // tables. The per-launch CLI keys (block above: left=A right=D) must not.
 Input_ImportKeyboardKeys(0,CInput::m_controllerInfo[0].keys);
 CInput::SaveControllerInfo();
 auto saved=read(user/"controls.ini");
 CHECK(saved.find("steer_left = Z")!=std::string::npos&&saved.find("steer_left = A")==std::string::npos&&saved.find("steer_right = D")==std::string::npos);
 CInput::m_controllerInfo[0].keys[0]=0;CInput::LoadControllerInfo(); // the sentinel rcf is no legacy table: no import, controls.ini stands
 Platform_Shutdown();CHECK(read(user/"Configuration/Controller.rcf")=="sentinel saved controls");
 SDL_SetEnvironmentVariable(SDL_GetEnvironment(),"SDL_VIDEODRIVER","dummy",true);CHECK(Platform_Init(5,bv));CGameInfo::m_fixedMenuKeys=0;memset(keys,0,sizeof keys);keys[0x2c]=0x80;Input_Update();CInput::ReadKeyboardDevice(&device);CHECK(device.held==1);Platform_SetTestKeyboard(nullptr);Platform_Shutdown();
 CHECK(read(user/"controls.ini")==saved&&read(user/"opencmr2.ini")==ini);
 { // Pack preparation progress must reach stdout while the helper runs: the launcher
   // streams the child's output as it arrives. SDL_ReadProcess held everything until
   // the helper exited, so the game still looked hung through the verify/convert
   // phases even though the helper flushed every line (Devin finding on PR #386).
  char msg[]="Reading originals 1/2: grehit.bfl\nConverted 1/3: tre_wb1 (source-fitted-interpolated)\n";
  SDL_IOStream *io=SDL_IOFromMem(msg,sizeof msg -1);CHECK(io!=nullptr);
  std::string collected=StreamProcessOutput(io);
  CHECK(collected==msg);
  SDL_CloseIO(io);
 }
 fs::remove_all(root);puts("CLI parsing, transient settings, profile/save preservation: pass");return 0;
}
