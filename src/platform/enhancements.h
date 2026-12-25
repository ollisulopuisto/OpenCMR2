// Optional enhancements are per launch. Never save selections into the profile.
#ifndef OPENCMR2_ENHANCEMENTS_H
#define OPENCMR2_ENHANCEMENTS_H
#include <string>
#include <map>
#include <cstdlib>
#include <utility>
struct EnhancementOptions {
    std::string captureDir;int captureInterval=5,captureCount=7,captureCountry=-1,captureStage=-1,captureRepeat=1,captureTour=0;
    std::string replayExportDir;   // --replay-export: fixed-step PNG+WAV dump of the first replay played, MP4 when ffmpeg is on PATH
    std::string trees, spectators, names, cars, modsDir, carNames, roads, textures;
    bool installDependencies=false,prepareOnly=false;
    std::string packsDir,exportPacksDir;bool exportLight=true;   // prepared packs as one folder (prepared_packs.h)
    std::string treeCoverage;int spectatorGain=100;   // experimental pack options: --tree-coverage reviewed|all, --spectator-gain 100..400 (percent)
    std::string testPreset;
    std::map<std::string,int> overrides;
    bool Consume(int &i,int argc,char **argv,std::string &error) {
        std::string key=argv[i];
        auto equal=key.find('=');
        std::string inlineValue;
        if(equal!=key.npos){inlineValue=key.substr(equal+1);key.resize(equal);}
        if(equal==key.npos && key=="--asset-upgrades"){trees="shell";treeCoverage="all";spectators="animated";textures="uprez";roads="round";return true;}
        if(equal==key.npos && key=="--prepare-only"){prepareOnly=true;return true;}
        if(equal==key.npos && key=="--install-enhancement-deps"){installDependencies=true;return true;}
        if(key=="--packs-dir"||key=="--prepared-packs"||key=="--export-packs"||key=="--export-packs-size"){
            if(equal==std::string::npos&&i+1>=argc){error="Missing value for "+key;return true;}
            std::string value=equal==std::string::npos?argv[++i]:inlineValue;
            if(value.empty())error=key+" needs a value";
            else if(key=="--packs-dir")packsDir=value;
            else if(key=="--export-packs"){exportPacksDir=value;prepareOnly=true;}
            else if(key=="--prepared-packs"){if(value!="0"&&value!="1")error="--prepared-packs expects 0 or 1";else overrides["video.prepared_packs"]=value=="1";}
            else if(value!="light"&&value!="full")error="--export-packs-size expects light or full";
            else exportLight=value=="light";
            return true;
        }
        if(key!="--road-crest-rounding"&&key!="--bank-rounding"&&key!="--smooth-cutouts"&&key!="--road-round-variation"&&key!="--capture-repeat"&&key!="--capture-tour"&&key!="--capture-stage"&&key!="--cockpit-cabin-hull"&&key!="--cockpit-full-interior"&&key!="--windshield-dirt-fine"&&key!="--particle-light"&&key!="--tail-light-amount"&&key!="--wiper-geometry"&&key!="--spectator-react"&&key!="--camera-shake-style"&&key!="--strip-hedge"&&key!="--generic-strips"&&key!="--tree-rows"&&key!="--camera-roll"&&key!="--sun-glare"&&key!="--textures"&&key!="--roads"&&key!="--tree-wind"&&key!="--car-names"&&key!="--trees"&&key!="--spectators"&&key!="--driver-names"&&key!="--cars"&&key!="--mods-dir"&&key!="--effect"&&key!="--attract-capture"&&key!="--capture-interval"&&key!="--capture-count"&&key!="--speed-fov"&&key!="--tunnel-vision"&&key!="--tunnel-lines"&&key!="--speed-motes-stretch"&&key!="--speed-motes-amount"&&key!="--speed-motes-size"&&key!="--dof-blur-max-px"&&key!="--speed-streak"&&key!="--speed-hold"&&key!="--tree-coverage"&&key!="--spectator-gain"&&key!="--cockpit-eye-shift"&&key!="--tree-coverage"&&key!="--spectator-gain"&&key!="--camera-move-chase"&&key!="--camera-move-cockpit"&&key!="--camera-move-car"&&key!="--fov-dolly-curve"&&key!="--tire-debris"&&key!="--dirt-cone"&&key!="--tail-light-beam"&&key!="--brake-glow-inset"&&key!="--tree-rustle"&&key!="--tree-match-lighting"&&key!="--spectator-irregular"&&key!="--tire-track-length"&&key!="--tire-track-history"&&key!="--camera-move-type"&&key!="--fov-preview"&&key!="--dof-focus-car"&&key!="--drone-speed-drop"&&key!="--drone-distance"&&key!="--speed-fov-cockpit"&&key!="--cockpit-blur-clear"&&key!="--test-preset"&&key!="--fog-amount"&&key!="--fog-glow"&&key!="--fog-clear"&&key!="--fog-lights"&&key!="--fog-cull"&&key!="--fog-probe"&&key!="--fog-spatial"&&key!="--brush-volume"&&key!="--fog-evolve"&&key!="--air-motes-amount"&&key!="--snow-glint"&&key!="--cockpit-door-extend"&&key!="--cockpit-extend-rear"&&key!="--cockpit-extend-probe"&&key!="--dump-interior"&&key!="--cockpit-mesh"&&key!="--windshield-crack-overlay"&&key!="--windshield-dirt-fade-cracked"&&key!="--tunnel-track"&&key!="--diag-replay-glass"&&key!="--replay-export")return false;
        if(equal==std::string::npos && i+1>=argc){error="Missing value for "+key;return true;}
        std::string value=equal==std::string::npos?argv[++i]:inlineValue;
        if(key=="--camera-shake-style"){if(value!="classic"&&value!="dynamic")error="--camera-shake-style expects classic or dynamic";else overrides["video.camera_shake_dynamic"]=value=="dynamic"?1:0;}
        if(key=="--camera-roll"){char*end=nullptr;long n=strtol(value.c_str(),&end,10);if(value.empty()||*end||n<0||n>100)error="--camera-roll expects 0..100";else overrides["video.camera_roll"]=(int)n;}
        if(key=="--sun-glare") {char*end=nullptr;long n=strtol(value.c_str(),&end,10);if(value.empty()||*end||n<0||n>100)error="--sun-glare expects0..100";else overrides["video.sun_glare"]=(int)n;}
        if(key=="--textures"){if(value!="original"&&value!="france1"&&value!="uprez")error="--textures expects original, france1 or uprez";else textures=value;}
        if(key=="--roads"){if(value!="original"&&value!="curved"&&value!="finland1"&&value!="round")error="--roads expects original, curved, finland1 or round";else roads=value;}
        if(key=="--tree-rows"){if(value!="0"&&value!="1")error="--tree-rows expects 0 or 1";else overrides["video.tree_rows"]=value=="1";}
        if(key=="--tree-wind"){if(value!="on"&&value!="off")error="--tree-wind expects on or off";else overrides["video.tree_wind"]=value=="on";}
        if(key=="--car-names"){if(value!="original"&&value!="skin")error="--car-names expects original or skin";else carNames=value;}
        if(key=="--trees") {if(value!="original"&&value!="shell"&&value!="crossed")error="--trees expects original, shell or crossed";else trees=value;}
        if(key=="--tree-coverage"){if(value!="reviewed"&&value!="all")error="--tree-coverage expects reviewed or all";else treeCoverage=value;}
        if(key=="--spectator-gain"){char *end=nullptr;long n=strtol(value.c_str(),&end,10);if(value.empty()||*end||n<100||n>400)error="--spectator-gain expects 100..400";else spectatorGain=(int)n;}
        if(key=="--spectators"){if(value!="original"&&value!="animated")error="--spectators expects original or animated";else spectators=value;}
        if(key=="--driver-names"){if(value!="original"&&value!="real"&&value!="sidecar")error="--driver-names expects original, real or sidecar";else names=value;}
        if(key=="--effect"){
            auto at=value.find('=');std::string name=value.substr(0,at),v=at==value.npos?"":value.substr(at+1);
            static const char *allowed[]={"dust_plume","body_dirt","dust_volume","volumetric_clouds","spatial_aa","metalfx_spatial","motion_blur","bloom","particles","shadows","depth_of_field","god_rays","color_grading","temporal_aa","speed_motes","debug_object_mask","vapor_trails","speed_lines","tunnel_lines","fog","air_motes"};
            bool known=false;for(auto key:allowed)if(name==key)known=true;
            if(!known||(v!="on"&&v!="off"))error="--effect expects a listed NAME=on/off";
            else overrides["video."+name]=v=="on";
        }
        if(key=="--speed-fov"||key=="--speed-motes-stretch"||key=="--speed-motes-amount"||key=="--speed-motes-size"||key=="--dof-blur-max-px"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            int hi=key=="--speed-fov"?500:key=="--speed-motes-stretch"?100:key=="--dof-blur-max-px"?40:key=="--speed-motes-size"?800:300,lo=key=="--dof-blur-max-px"?1:key=="--speed-motes-size"?50:0;
            if(value.empty()||*end||n<lo||n>hi)error=key+" expects "+std::to_string(lo)+".."+std::to_string(hi);
            else overrides[key=="--speed-fov"?"video.speed_fov":key=="--speed-motes-stretch"?"video.speed_motes_stretch":key=="--dof-blur-max-px"?"video.dof_blur_max_px":key=="--speed-motes-size"?"video.speed_motes_size":"video.speed_motes_amount"]=(int)n;
        }
        if(key=="--cockpit-eye-shift"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);   // signed: negative moves the eye the other way
            if(value.empty()||*end||n<-100||n>100)error=key+" expects -100..100";else overrides["video.cockpit_eye_shift"]=(int)n;
        }
        if(key=="--camera-move-type"){   // N=V, N one of the camera types 1 2 3 4 5 6 10, V -200..200 (0.05 model unit steps at full speed); replaces the family value for that type when not 0
            auto eq=value.find('=');int n=-1;long v=0;bool ok=eq!=std::string::npos;
            if(ok){char *end=nullptr;n=(int)strtol(value.substr(0,eq).c_str(),&end,10);ok=!*end&&(n==1||n==2||n==3||n==4||n==5||n==6||n==10);std::string vs=value.substr(eq+1);char *e2=nullptr;v=strtol(vs.c_str(),&e2,10);ok=ok&&!vs.empty()&&!*e2&&v>=-200&&v<=200;}
            if(!ok)error="--camera-move-type expects TYPE=VALUE, TYPE 1 2 3 4 5 6 or 10, VALUE -200..200";else overrides["video.camera_move_type"+std::to_string(n)]=(int)v;
        }
        if(key=="--tire-track-history"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>64)error="--tire-track-history expects 0..64";else overrides["video.tire_track_history"]=(int)n;
        }
        if(key=="--tire-track-length"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>1000)error="--tire-track-length expects 0..1000";else overrides["video.tire_track_length"]=(int)n;
        }
        if(key=="--tree-rustle"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>300)error="--tree-rustle expects 0..300";else overrides["video.tree_rustle"]=(int)n;
        }
        if(key=="--tree-match-lighting"){   // converted 3D trees take the original card's lighting; default 1
            if(value!="0"&&value!="1")error=key+" expects 0 or 1";else overrides["video.tree_match_lighting"]=value=="1"?1:0;
        }
        if(key=="--spectator-irregular"){
            if(value!="0"&&value!="1")error=key+" expects 0 or 1";else overrides["video.spectator_irregular"]=value=="1"?1:0;
        }
        if(key=="--spectator-react"){   // heads follow the car, hands up and hops on fast close passes; 2D cards only, default 0
            if(value!="0"&&value!="1")error=key+" expects 0 or 1";else overrides["video.spectator_react"]=value=="1"?1:0;
        }
        if(key=="--dirt-cone"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>300)error="--dirt-cone expects 0..300";else overrides["video.dirt_cone"]=(int)n;
        }
        if(key=="--tail-light-beam"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>300)error="--tail-light-beam expects 0..300";else overrides["video.tail_light_beam"]=(int)n;
        }
        if(key=="--road-crest-rounding"){
            if(value!="0"&&value!="1")error="--road-crest-rounding expects 0 or 1";else overrides["video.road_crest_rounding"]=value=="1"?1:0;
        }
        if(key=="--smooth-cutouts"){
            if(value!="0"&&value!="1")error="--smooth-cutouts expects 0 or 1";else overrides["video.smooth_cutouts"]=value=="1"?1:0;
        }
        if(key=="--bank-rounding"){
            if(value!="0"&&value!="1")error="--bank-rounding expects 0 or 1";else overrides["video.bank_rounding"]=value=="1"?1:0;
        }
        if(key=="--road-round-variation"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>100)error="--road-round-variation expects 0..100";else overrides["video.road_round_variation"]=(int)n;
        }
        if(key=="--tail-light-amount"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>200)error="--tail-light-amount expects 0..200";else overrides["video.tail_light_amount"]=(int)n;
        }
        if(key=="--brake-glow-inset"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>400)error="--brake-glow-inset expects 0..400";else overrides["video.brake_glow_inset"]=(int)n;
        }
        if(key=="--tire-debris"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>2000)error="--tire-debris expects 0..2000";else overrides["video.tire_debris"]=(int)n;
        }
        if(key=="--drone-speed-drop"||key=="--drone-distance"||key=="--speed-fov-cockpit"||key=="--cockpit-blur-clear"||key=="--tunnel-vision"||key=="--tunnel-lines"){   // wins over opencmr2.ini, so a value saved there earlier cannot hide the default
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            int lo=key=="--drone-distance"?50:0,hi=key=="--drone-speed-drop"?200:key=="--drone-distance"?150:key=="--speed-fov-cockpit"?100:key=="--tunnel-vision"?200:key=="--tunnel-lines"?1:60;
            if(value.empty()||*end||n<lo||n>hi)error=key+" expects "+std::to_string(lo)+".."+std::to_string(hi);
            else overrides[key=="--drone-speed-drop"?"video.drone_speed_drop":key=="--drone-distance"?"video.drone_distance":key=="--speed-fov-cockpit"?"video.speed_fov_cockpit":key=="--tunnel-vision"?"video.tunnel_vision":key=="--tunnel-lines"?"video.tunnel_lines":"video.cockpit_blur_clear"]=(int)n;
        }
        if(key=="--fov-dolly-curve"){
            if(value!="0"&&value!="1")error="--fov-dolly-curve expects 0 or 1";else overrides["video.fov_dolly_curve"]=value=="1"?1:0;
        }
        if(key=="--camera-move-chase"||key=="--camera-move-cockpit"||key=="--camera-move-car"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);   // signed: positive forward, negative back, 0.05 model units per step
            if(value.empty()||*end||n<-200||n>200)error=key+" expects -200..200";else overrides[key=="--camera-move-chase"?"video.camera_move_chase":key=="--camera-move-cockpit"?"video.camera_move_cockpit":"video.camera_move_car"]=(int)n;
        }
        if(key=="--speed-hold"||key=="--dof-focus-car"){
            // 0/1. --speed-hold 0 makes --test-preset overdo run its speed effects (FOV, tunnel, streak) at the real car speed instead of
            // pretending full speed; --dof-focus-car 0 keeps the fixed focus plane under the preset. An explicit flag always wins.
            if(value!="0"&&value!="1")error=key+" expects 0 or 1";else overrides[key=="--speed-hold"?"video.speed_fov_hold":"video.dof_focus_car"]=value=="1"?1:0;
        }
        if(key=="--fov-preview"){
            // Debug view of the absolute video.fov number (legacy scale, higher = wider; not a measured angle): 0 = off, else 20..150.
            // Per launch only. Speed FOV % is a different, relative setting.
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||(n!=0&&(n<20||n>150)))error="--fov-preview expects 0 (off) or 20..150";else overrides["video.fov_preview"]=(int)n;
        }
        if(key=="--speed-streak"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>100)error="--speed-streak expects 0..100";else overrides["video.speed_streak"]=(int)n;
        }
        if(key=="--fog-cull"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>1)error="--fog-cull expects 0 or 1";else overrides["video.fog_cull"]=(int)n;
        }
        if(key=="--fog-probe"){
            // One-shot fog depth readback diagnostic (video.fog_probe, SDL_GPU only); see docs/ATMOSPHERE.md.
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>1)error="--fog-probe expects 0 or 1";else overrides["video.fog_probe"]=(int)n;
        }
        if(key=="--strip-hedge"){
            if(value!="0"&&value!="1")error="--strip-hedge expects 0 or 1";else overrides["video.strip_hedge"]=value=="1"?1:0;
        }
        if(key=="--generic-strips"){   // forest-strip / hedge-row volume on every stage with a generic row (StageGates.h)
            if(value!="0"&&value!="1")error="--generic-strips expects 0 or 1";else overrides["video.generic_strips"]=value=="1"?1:0;
        }
        if(key=="--brush-volume"){   // EXPERIMENTAL Greece1 brush-wall extrusion (visual only, away from the road, collision untouched); default 0
            if(value!="0"&&value!="1")error="--brush-volume expects 0 or 1";else overrides["video.brush_volume"]=value=="1"?1:0;
        }
        if(key=="--fog-spatial"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>1)error="--fog-spatial expects 0 or 1";else overrides["video.fog_spatial"]=(int)n;
        }
        if(key=="--fog-evolve"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            // signed on the command line (negative clears toward the finish), stored 0..200 neutral 100
            if(value.empty()||*end||n<-100||n>100)error="--fog-evolve expects -100..100 (negative clears, positive thickens)";else overrides["video.fog_evolve"]=(int)n+100;
        }
        if(key=="--fog-amount"||key=="--fog-glow"||key=="--fog-clear"||key=="--fog-lights"||key=="--air-motes-amount"||key=="--snow-glint"||key=="--snow-material"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            int hi=key=="--fog-glow"?100:key=="--air-motes-amount"?500:200;
            if(value.empty()||*end||n<0||n>hi)error=key+" expects 0.."+std::to_string(hi);
            else overrides[key=="--fog-amount"?"video.fog_amount":key=="--fog-clear"?"video.fog_clear":key=="--fog-lights"?"video.fog_lights":key=="--fog-glow"?"video.fog_glow":key=="--snow-glint"?"video.snow_glint":key=="--snow-material"?"video.snow_material":"video.air_motes_amount"]=(int)n;
        }
        if(key=="--cockpit-door-extend"){
            // OpenCMR2 prototype: extends the Subaru cockpit door card rearward by N/100 model units (0 = off, default).
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>80)error="--cockpit-door-extend expects 0..80 (hundredths of a model unit, 0 = off)";
            else overrides["video.cockpit_door_extend"]=(int)n;
        }
        if(key=="--cockpit-extend-rear"){
            // OpenCMR2 prototype: draws door-card and floor strips continuing the Subaru cockpit rearward by N/100 model units (0 = off, default).
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<0||n>150)error="--cockpit-extend-rear expects 0..150 (hundredths of a model unit, 0 = off)";
            else overrides["video.cockpit_extend_rear"]=(int)n;
        }
        if(key=="--cockpit-extend-probe"){
            // One-shot visibility diagnostic for the cockpit extension (video.cockpit_extend_probe); log only.
            if(value!="0"&&value!="1")error="--cockpit-extend-probe expects 0 or 1";else overrides["video.cockpit_extend_probe"]=value=="1"?1:0;
        }
        if(key=="--dump-interior"){
            // One-shot: write the car's cockpit model as <user dir>/interior_dump.obj (scaffold for modelling add-on pieces). 0 = off, default.
            if(value!="0"&&value!="1")error="--dump-interior expects 0 or 1";
            else overrides["video.dump_interior"]=value=="1"?1:0;
        }
        if(key=="--cockpit-mesh"){
            // Draw the add-on mesh <user dir>/cockpit_mesh.obj inside the cockpit (hot reloaded on file change). 0 = off, default.
            if(value!="0"&&value!="1")error="--cockpit-mesh expects 0 or 1";
            else overrides["video.cockpit_mesh"]=value=="1"?1:0;
        }
        if(key=="--windshield-dirt-fine"){
            // Splashes and film left where the car's own wipers do not reach (default on); 0 = the old soft blobs.
            if(value!="0"&&value!="1")error="--windshield-dirt-fine expects 0 or 1";
            else overrides["video.windshield_dirt_fine"]=value=="1"?1:0;
        }
        if(key=="--cockpit-full-interior"){
            // Passenger door, pillar and rear cabin made from the interior's own parts; visual only, default off.
            if(value!="0"&&value!="1")error="--cockpit-full-interior expects 0 or 1";
            else overrides["video.cockpit_full_interior"]=value=="1"?1:0;
        }
        if(key=="--cockpit-cabin-hull"){
            // Fill the cockpit model's open edges with the car's own exterior body seen from inside (game/CabinHull.h). 0 = off, default.
            if(value!="0"&&value!="1")error="--cockpit-cabin-hull expects 0 or 1";
            else overrides["video.cockpit_cabin_hull"]=value=="1"?1:0;
        }
        if(key=="--diag-replay-glass"){
            // Diagnostic (default 0): in replays, log every glass/part break-flag transition and the
            // saved-damage restore at replay init (Sys_Log), to trace "glass broken from 0:00".
            if(value!="0"&&value!="1")error="--diag-replay-glass expects 0 or 1";
            else overrides["video.diag_replay_glass"]=value=="1"?1:0;
        }
        if(key=="--windshield-dirt-fade-cracked"){
            // Dim the windshield dirt film to half strength on cracked (state 1) glass. 0 = off, default (full dirt on cracked glass).
            if(value!="0"&&value!="1")error="--windshield-dirt-fade-cracked expects 0 or 1";
            else overrides["video.windshield_dirt_fade_cracked"]=value=="1"?1:0;
        }
        if(key=="--wiper-geometry"){
            // Windshield wipers clean where the cockpit's real wiper blades sweep (pivot, length, arc projected onto the glass).
            // 1 = default; 0 = the old fixed-pivot approximation (also the fallback when a car's wiper geometry cannot be resolved).
            if(value!="0"&&value!="1")error="--wiper-geometry expects 0 or 1";
            else overrides["video.windscreen_wiper_geometry"]=value=="1"?1:0;
        }
        if(key=="--windshield-crack-overlay"){
            // OpenCMR2 prototype: draw the front window's damaged/broken glass texture over cockpits with no interior glass part (0 = off, default).
            if(value!="0"&&value!="1")error="--windshield-crack-overlay expects 0 or 1";
            else overrides["video.windshield_crack_overlay"]=value=="1"?1:0;
        }
        if(key=="--particle-light"){
            // Rain, dust plumes, wheel spray/splash and tyre chips brighten in car light beams (shared fog light field; default 0).
            if(value!="0"&&value!="1")error="--particle-light expects 0 or 1";
            else overrides["video.particle_light"]=value=="1"?1:0;
        }
        if(key=="--tunnel-track"){
            // OpenCMR2 (default 1): in the cockpit view the tunnel-vision clear zone and the
            // speed-streak/lines centre follow the stage route ahead (eased, clamped to the
            // central frame half). 0 = the old fixed screen-centre behaviour.
            if(value!="0"&&value!="1")error="--tunnel-track expects 0 or 1";
            else overrides["video.tunnel_track"]=value=="1"?1:0;
        }
        if(key=="--test-preset"){
            bool ok=!value.empty();size_t begin=0;int parts=0;
            for(size_t i=0;ok&&i<=value.size();++i)if(i==value.size()||value[i]==','){
                std::string part=value.substr(begin,i-begin);begin=i+1;++parts;
                if(part!="overdo"&&part!="atmosphere"&&part!="off")ok=false;
                else if(part=="off"&&(parts>1||i<value.size()))ok=false;
            }
            if(!ok)error="--test-preset expects overdo, atmosphere or off (comma-separated to combine)";else testPreset=value;
        }
        if(key=="--attract-capture"){if(value.empty())error="--attract-capture needs an output folder";else captureDir=value;}
        if(key=="--replay-export"){
            // OpenCMR2: export the first replay played after launch as fixed-step PNG frames + a WAV of the
            // mixed game audio (25 sim steps/sec, one frame and one audio slice per step), then assemble
            // replay.mp4 with ffmpeg when it is on PATH (the exact command is always written to the folder).
            if(value.empty())error="--replay-export needs an output folder";else replayExportDir=value;
        }
        if(key=="--capture-stage"){
            // Diagnostics: the attract demo of an --attract-capture run drives COUNTRY:STAGE instead of its first setup.
            // 0-7:0-9 the rally stages, 0-7:10 the special stage where the country has one, 8:10-11 the two in Japan, 9:0-7 the
            // arcade circuits.
            int c=-1,st=-1;char tail=0;
            if(sscanf(value.c_str(),"%d:%d%c",&c,&st,&tail)!=2||c<0||c>9||st<(c==8?10:0)||st>(c==8?11:c==9?7:10))
                error="--capture-stage expects COUNTRY:STAGE (0..7:0..10, 8:10..11 Japan, 9:0..7 arcade)";
            else{captureCountry=c;captureStage=st;}
        }
        if(key=="--capture-repeat"){
            // Diagnostics: run the capture demo N times in one launch (stage unload/reload memory checks).
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<1||n>20)error="--capture-repeat expects 1..20";else captureRepeat=(int)n;
        }
        if(key=="--capture-tour"){
            // Diagnostics: no demo drive; the shown camera visits N points along the stage's route (any stage, no replay needed).
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);
            if(value.empty()||*end||n<1||n>200)error="--capture-tour expects 1..200 shots";else captureTour=(int)n;
        }
        if(key=="--capture-interval"||key=="--capture-count"){
            char *end=nullptr;long n=strtol(value.c_str(),&end,10);bool interval=key=="--capture-interval";
            if(value.empty()||*end||n<1||n>(interval?60:120))error=key+(interval?" expects 1..60 seconds":" expects 1..120 shots");
            else (interval?captureInterval:captureCount)=(int)n;
        }
        if(key=="--cars"){if(value.empty())error="--cars needs a nonempty alternative list";else cars=value;}
        if(key=="--mods-dir"){if(value.empty())error="--mods-dir needs a folder";else modsDir=value;}

        return true;
    }
    // Exaggerated diagnostic look (per launch, nothing saved). Explicit flags always win.
    void ApplyTestPreset(){
        size_t begin=0;
        for(size_t i=0;i<=testPreset.size();++i)if(i==testPreset.size()||testPreset[i]==','){
            std::string part=testPreset.substr(begin,i-begin);begin=i+1;
            if(part=="overdo"){
                static const std::pair<const char*,int> kOverdo[]={{"video.speed_motes",0},
                    {"video.speed_fov",100},{"video.speed_fov_hold",1},{"video.depth_of_field",0},{"video.dof_blur",100},{"video.dof_blur_max_px",16},{"video.tunnel_vision",130},{"video.tunnel_lines",1},{"video.motion_blur",0},{"video.motion_blur_amount",60},{"video.speed_streak",100},{"video.dof_focus_car",1}};
                for(auto&e:kOverdo)if(!overrides.count(e.first))overrides[e.first]=e.second;
            } else if(part=="atmosphere"){
                // The requested exaggerated atmosphere starting look, separate from overdo so
                // --all-mods keeps its established appearance. Per launch, nothing saved.
                static const std::pair<const char*,int> kAtmosphere[]={
                    {"video.fog",1},{"video.fog_amount",65},{"video.fog_glow",100},{"video.fog_clear",60},{"video.fog_lights",40},{"video.fog_spatial",1},{"video.fog_evolve",60},{"video.air_motes",1},{"video.air_motes_amount",500},{"video.snow_glint",100},{"video.particle_light",1},
                    {"video.god_rays",1},{"video.god_rays_amount",80}};
                for(auto&e:kAtmosphere)if(!overrides.count(e.first))overrides[e.first]=e.second;
            }
        }
    }
    void Apply(){
        if(!textures.empty())overrides["video.texture_uprez"]=textures=="uprez";
        // round needs no prepared pack: the game rounds each stage's own render model at load.
        // Any other named road set turns it off, also where it is a default (tuned_defaults.h).
        if(!roads.empty())overrides["video.road_round"]=roads=="round";
        ApplyTestPreset();
        if(!trees.empty()&&!overrides.count("video.tree_wind"))overrides["video.tree_wind"]=trees!="original";
        if(!carNames.empty())overrides["video.skin_car_names"]=carNames=="skin";
        // A generated pack contains both kinds; activate only requested kinds.
        if(NeedsPack()&&trees.empty())overrides["video.tree_overrides"]=0;
        if(NeedsPack()&&spectators.empty())overrides["video.spectator_overrides"]=0;
        if(!trees.empty())overrides["video.tree_overrides"]=trees!="original";
        if(!spectators.empty())overrides["video.spectator_overrides"]=spectators!="original";
        if(trees=="shell"||trees=="crossed"||spectators=="animated")overrides["video.scenery_overrides"]=1;
        if(!names.empty()){overrides["video.driver_name_overrides"]=names!="original";overrides["video.real_driver_names"]=names=="real";}
    }
    bool NeedsPack()const{return trees=="shell"||trees=="crossed"||spectators=="animated";}
};
inline const char *EnhancementHelp(){return
"OpenCMR2 options (per launch, no saved selection changes):\n"
"  Valued enhancement flags accept --name value or --name=value.\n"
"  --asset-upgrades            Opt-in broader trees/bushes + 2Dcrowds + ground2x + rounded roads\n"
"  --data PATH                 Owned installed PC game data\n"
"  --user-dir PATH             Explicit DIFFERENT saves/settings profile\n"
"  --scenery-dir PATH          Existing read-only sidecar pack\n"
"  --trees original|shell|crossed\n"
"                              Prepare/cache selected experimental tree mode\n"
"                              Only3high-source mappings; shell is tiered;\n"
"                              crossed is fixed cutouts, not full3Dtrees\n"
"  --tree-coverage reviewed|all Experimental: all 64 individual trees + 10 bushes, adaptive crown/stem\n"
"                              (default reviewed = the 3 mappings); needs --trees shell|crossed; native unverified\n"
"  --spectator-gain 100..400   Experimental: percent of spectator sway/arm swing (default 100); needs --spectators animated\n"
"  --textures original|france1|uprez  Exact-source opaque ground2x filter (uprez: Finland1 + France1)\n"
"                              uprez: Finland1/France1 ground + forest/hedge/fence cutout2x; no new detail\n"
"                              Other stages stay original; native unverified\n"
"  --roads original|curved|finland1|round  round: every stage, road corners rounded at load (visual only,\n"
"                              original contact/physics/route; default on macOS and Windows, original = off);\n"
"                              finland1: Finland1 only, prepared pack\n"
"                              Exact original source only; others stay original\n"
"                              curved: legacy Ballon paired research; FIN unchanged; native unverified\n"
"  --smooth-cutouts 0|1        Visual only: leaves and bushes seen close up lose their pixel steps (needs prepared textures)\n"
"  --bank-rounding 0|1         Visual only: rounded banks and verges beside the road, at most 40 cm off the original\n"
"  --road-crest-rounding 0|1   Visual only: rounded road crests and dips, at most 10 cm off the original\n"
"                              height; collision and physics unchanged, cars and marks drawn to fit;\n"
"                              default 1 on macOS and Windows, 0 elsewhere\n"
"  --road-round-variation 0..100  --roads round: natural variation of the rounded road, shoulder and verge\n"
"                              edges (per-corner shape, gentle wobble, worn inside verges; default 60, 0 = plain)\n"
"                              Requires Python3.10+ with numpy; no auto download\n"
"  --tree-rows 0|1             Finland reconstructed forest rows, needs private row pack + uprez; default 0, visual only\n"
"  --tree-wind on|off          2D foliage sway, fixed bases; default on with trees\n"
"                              Hash-verified individual tree cards only\n"
"  --spectators original|animated\n"
"                             Four limb poses on10France atlases;38others subtle sway\n"
"  --driver-names original|real|sidecar\n"
"                              Real=15extracted display names, no save edits\n"
"                              Sidecar=existing validated driver-names.tsv\n"
"  --cars LIST                 Comma-separated owned ZIP alternatives (below)\n"
"                              original=use unchanged selected data\n"
"  --car-names skin|original   Selected skin labels (default skin); display only\n"
"                              Original restores labels, not replacement assets\n"
"  --mods-dir PATH             Folder containing original downloaded ZIPs\n"
"                              Required with --cars, no assets downloaded\n"
"                              Hash-checked replacement models/info/textures\n"
"                              Not native-tested; may include physics changes\n"
"  --install-enhancement-deps   Allow uv to create an isolated Python3.12\n"
"                              environment and install Pillow/numpy (network)\n"
"  --effect NAME=on|off        Per-launch existing optional GPU effects:\n"
"                              dust_plume,body_dirt,dust_volume,volumetric_clouds,spatial_aa,metalfx_spatial,\n"
"                              motion_blur,bloom,particles,shadows,\n"
"                              depth_of_field,god_rays,color_grading,temporal_aa,speed_motes,fog,air_motes\n"
"                              Requested is not proof of backend support;\n"
"                              see runtime log. temporal_aa = PARTIAL stage (SDL_GPU only,\n"
"                              camera reprojection, no object velocity), default off.\n"
"  --speed-fov 0..500          Widen the regular cameras' view with speed (percent); default 0 = off\n"
"  --drone-speed-drop 0..100    Drone height reduction at speed (default 100, 0 disables)\n"
"  --drone-distance 50..150     Drone camera distance (default 50; saved locked preset wins)\n"
"  --sun-glare 0..100          Restrained sun halo/eye response;0 off, default 60, capped for readability\n"
"  --camera-shake-style classic|dynamic  Regular chase camera shake (per launch, default classic); dynamic = near-still on smooth ground,\n"
"                              light vertical tremor on rough ground, one damped kick on a hit; uses the Camera shake % amount; native unverified\n"
"  --camera-roll 0..100        Optional damped corner roll for drone/chase, default 30, 100 = up to four degrees\n"
"  --speed-fov-cockpit 0..100  Cockpit camera: share of --speed-fov it uses, percent (default 25; overrides opencmr2.ini)\n"
"  --tunnel-vision 0..200      Tunnel vision strength, percent (default 130; overrides opencmr2.ini; --test-preset overdo sets 130 too)\n"
"  --strip-hedge 0|1          Finland1 forest-strip hedge body (default 0; all-mods enables 1; needs verified uprez textures); 0 = previous relief\n"
"  --generic-strips 0|1       Forest-strip / hedge-row volume on every other stage (default 1 on macOS and Windows, 0 elsewhere; needs verified uprez textures)\n"
"  --brush-volume 0|1          EXPERIMENTAL Greece1 roadside brush walls get depth away from the road (visual only, collision unchanged, needs --textures uprez/asset pack; default 0 = original flat quads; real-stage direction not yet verified)\n"
"  --tunnel-lines 0|1          Radial lines inside the tunnel-vision zone (default 1; overrides opencmr2.ini)\n"
"  --tunnel-track 0|1          Tunnel vision + streak centre follows the road ahead, cockpit only (default 1)\n"
"  --cockpit-blur-clear 0..60  Cockpit: tenths of a world unit; interior nearer than this stays out of the tunnel-vision blur (default 0 = off: the interior fills the blur zone, so any value above 0 hides tunnel vision in the cockpit; 16 = the old 1.6)\n"
"  --speed-streak 0..100       Directional radial speed streak (SDL_GPU only); default 0 = off\n""  --speed-hold 0|1            Hold speed effects at full speed (overdo sets 1); 0 = real car speed\n"
"  Replay keys (no flag): while a replay plays, , slower  . faster  Space pause or resume  Tab next camera (last stop: free camera). In chase cameras (4/5/6, including drone), arrows orbit and R resets the active camera to its normal pose. Free-camera controls are unchanged. A small bar shows replay time, speed and camera.\n"
"    Free camera (replay only, works paused): W/S forward/back, A/D left/right, Q/E down/up, Shift fast, arrow keys turn and tilt, R back to the chase pose, Tab leaves it.\n"
"  --fov-preview 0|20..150     Debug: try an absolute video.fov number (legacy scale, 70 = original, higher = wider, not an angle); F10 row too; 0 = off\n"
"  --dof-focus-car 0|1         Focus depth of field on the followed car (SDL_GPU; overdo sets 1); default 0 = fixed plane\n"

"  --speed-motes-stretch 0..100 Stretch speed motes into radial streaks; needs --effect speed_motes=on\n"
"  --speed-motes-amount 0..300 Percent of the normal mote spawn rate (live cap 64 at 100, up to 192 at 300)\n"
"  --speed-motes-size 50..800  Mote size in percent (default 100)\n"
"  --dof-blur-max-px 1..40     Blur radius in pixels when dof_blur is 100 (default 4)\n"
"  --camera-move-chase|--camera-move-cockpit|--camera-move-car -200..200  Move that camera family along its forward axis by this many 0.05 model unit steps at full speed, blending from 0 standing still; + forward, - back (default 0; visual only)\n"
"  --camera-move-type TYPE=VALUE  Per camera type (1 2 3 4 5 6 10; repeatable): same as the family move, replaces the family value for that type when not 0\n"
"  --tire-track-history 0..64  Optional long-lived tyre tracks: keeps N x 1024 points per wheel (default 0 = off, original ring; replaces the ring drawing when on). Old marks are dropped when full, so this is long, not unlimited. Draws only marks near the car, at most 1000 segments per wheel. Visual only\n"
"  --tire-track-length 0..1000  Optional longer tyre tracks: skid-mark points kept per wheel for the viewed car (default 0 = original 200; 5x longer at 1000; marks never time out in this port, only this ring wraps; visual only, costs triangles per frame)\n"
"  --tree-rustle 0..300         Leaf rustle on the 3D replacement trees (percent, default 100, 0 = off): the crown texture shifts a little in gusts while the geometry is unchanged; needs --tree-wind on and --trees shell or crossed; the 2D original trees are not affected\n"
"  --tree-match-lighting 0|1    1 (default): the 3D replacement trees take the colour (baked lighting) of the original card they replace, slightly darker low and inside the crown; 0 = previous unlit white trees; needs --trees shell or crossed, applies from the next stage load\n"
"  --spectator-irregular 0|1    1 (default) varies crowd sway tempo and phase along each card and per placement instead of one tempo; 0 = previous uniform sway; needs --spectators animated\n"
"  --spectator-react 0|1        1 = heads follow the passing car, hands up and hops on fast close passes (2D cards, any car, split screen too); default 1 on macOS and Windows, 0 elsewhere; needs --spectators animated; not native-verified\n"
"  --dirt-cone 0..300    Dirt cone / rooster tail behind spinning wheels on dirt and gravel, percent (default 100, 0 = off; visual only)\n"
"  --tail-light-beam 0..300  Rear lamps light the ground close behind the car (short, wide, dimmer) instead of a headlight-style beam; percent of a 6 unit run (default 100, 0 = the old long beam; fog lights only)\n"
"  --tail-light-amount 0..200  How strongly rear lamps light fog, motes, glints and particles (default 40; 100 = same as headlights, 0 = off)\n"
"  --brake-glow-inset 0..400  Brake disc glow sits behind the wheel face so spokes and hubcap hide it, percent of the default depth (default 100, 0 = old position level with the hub)\n"
"  --tire-debris 0..400  Optional stronger wheel debris: average chips per wheel per effects step x100 on loose or wet ground above 10 km/h (default 0 = original; visual only, max 4 per wheel step)\n"
"  --fov-dolly-curve 0|1  Experimental: 1 spreads the chase dolly (same 1.0 to 0.70 limits) linearly over widening 1.0 to 2.0 instead of reaching 0.70 at about x1.3 (default 0 = current curve; visual only)\n"
"  --cockpit-eye-shift -100..100  Cockpit camera: move the eye along its forward axis as the view widens (default 0 = off; sign tuned natively; visual only)\n"
"  --fog-amount 0..200         Atmosphere fog density percent (needs --effect fog=on or video.fog; default 20; 100 = heavy)\n"
"  --fog-glow 0..100           Sun-ward brightening of the fog, percent (default 60)\n"
"  --air-motes-amount 0..300   Floating dust motes percent (needs --effect air_motes=on; default 100; live cap 48 at 100)\n"
"  --fog-lights 0..200         Fog brightening inside head/rear light beams, percent (default 100)\n"
"  --fog-probe 0|1             One-shot fog depth readback diagnostic on the next fogged frame (SDL_GPU only; logs depth vs expected fog vs actual shift with a verdict; default 0)\n"
"  --snow-glint 0..200         Ice-crystal glints on snowbanks and falling snow, percent (default 100)\n"
"  --particle-light 0|1        Rain, dust plumes, wheel spray/splash and tyre chips brighten in head/rear light beams (default 1 on macOS and Windows, 0 elsewhere)\n"
"  --dump-interior 0|1       One-shot: write the cockpit model to <user dir>/interior_dump.obj as a scaffold for modelling add-on pieces (default 0)\n"
"  --cockpit-mesh 0|1        Draw the add-on mesh <user dir>/cockpit_mesh.obj in the cockpit; reloads when the file changes (default 0)\n"
"  --windshield-dirt-fine 0|1  Windscreen dirt as small splashes over a thin film, left where the car's own wipers do not reach (default 1; 0 = old soft blobs)\n"
"  --cockpit-full-interior 0|1  Cockpit: add the missing passenger door, pillar and roof edge (mirrored from the driver's side) and continue doors, roof and floor rearward; every car (default 1 on macOS and Windows, 0 elsewhere; visual only)\n"
"  --cockpit-cabin-hull 0|1  Cockpit: fill the interior model's open edges (roof, pillars, rear doors, floor) with the car's own body seen from inside, dark tinted, windows left open; every car (default 1 on macOS and Windows, 0 elsewhere; visual only)\n"
"  --diag-replay-glass 0|1   Diagnostic: in replays, log part break-flag transitions and the saved-damage restore (default 0; log only, no behaviour change)\n"
"  --windshield-dirt-fade-cracked 0|1\n                             Dim the windshield dirt film to half strength on cracked (state 1) glass (default 0; broken glass always hides the dirt)\n"
"  --wiper-geometry 0|1        Wipers clean the real blade sweep of each car's cockpit wipers (default 1; 0 = old fixed-pivot approximation)\n"
"  --cockpit-extend-probe 0|1  One-shot cockpit extension visibility diagnostic: logs where the door-card edge and extension strips land on screen (default 0; log only)\n"
"  --test-preset overdo        Exaggerated diagnostic look for speed lines/streak, FOV, DoF, tunnel vision 130 with lines (legacy motes off; add --effect speed_motes=on)\n"
"  --test-preset atmosphere    The accepted atmosphere set plus the effects under test: fog 100 with full sun\n"
"                              glow, near clear 60, spatial pockets, clearing toward the finish, fog light\n"
"                              response, snow glints, air motes 500%%, god rays 80 (combine: overdo,atmosphere)\n"
"                              Explicit flags override it; nothing is saved. fog_cull stays opt-in (experimental, unmeasured)\n"
"  --attract-capture DIR       Start the attract demo at once, save PNGs of the frame at\n"
"                              stage-clock 0, N, 2N... s into DIR (+ capture.csv), then quit\n"
"  --replay-export DIR         Export the first replay played this launch into DIR: one PNG per sim step\n"
"                              (25 fps, every step captured however long saving takes) plus the mixed game\n"
"                              audio as WAV; replay.mp4 is assembled when ffmpeg is on PATH (the exact\n"
"                              command is saved as export-command.txt either way)\n"
"  --capture-interval SEC      Seconds of stage clock between shots (1..60, default 5)\n"
"  --capture-count N           Number of shots (1..120, default 7 = 0..30 s)\n"
"  --capture-stage C:S         Attract capture only: drive country C (0 Finland .. 7 UK), stage S (0..9; 10 the special\n"
"                              stage of 1, 3, 5, 7), 8:10 and 8:11 Japan, 9:0..9:7 the arcade circuits\n"
"                              instead of the first demo setup. Only stages with a Game/DemoRuns\n"
"                              replay keep driving (France 2:0, Sweden 3:0, Kenya 5:2); boot movies are skipped\n"
"  --capture-repeat N          Attract capture only: play the demo N times (1..20) in one launch, back\n"
"                              through the main menu each time; later runs write capture-rK.csv, demo-rK-tSSS.png\n"
"  --capture-tour N            Attract capture only: instead of the demo drive, take N pictures (1..200) spread\n"
"                              evenly along the route of the --capture-stage, from 1.8 m above the road looking\n"
"                              along it, then quit. Works on every stage. tour-NNN.png + tour.csv in DIR\n"
"  --prepare-only              Prepare/validate selections, then exit\n"
"  --export-packs DIR          Prepare the selected trees, spectators and textures (--asset-upgrades = all), write them as\n"
"                              the folder DIR/Packs to be copied to an iPad or Android phone, then exit\n"
"  --export-packs-size light|full  light (default): tree pictures at most 512 pixels; full: as on this computer\n"
"  --packs-dir PATH            Use such a folder here (an iPad or phone finds it beside the game data)\n"
"  --prepared-packs 0|1        Use the Packs folder that was found (default 1; Options > Graphics > Screen)\n"
"  --help, --help-enhancements  Show this list without starting the game\n"
"Car alternatives (slot replacement, NOT native-tested):\n"
"  205-dakar-1987 OR 205-finland-1986\n"
"  subaru-spain-1996 OR subaru-corsica-1998 OR subaru-xgames-2006\n"
"  xsara-turkey-2006, fabia-redbull, focus-norway-2007,\n"
"  focus-montecarlo-2006, 307-montecarlo-2006, lancer-finland-2001\n"
"HQ Cars/CMR2.5/V6 automatic import not supported; assets not bundled.\n"
"Scenery preparation requires supported original archives plus Python3.10+\n"
"with Pillow/numpy, or uv. Existing converter .venv is reused. Without the\n"
"explicit install flag no dependency or Python download is allowed. Generated\n"
"packs are private, hash-checked, versioned and never overwrite old packs.\n"
"Unspecified scenery kind stays original when generating a new pack.\n"
"No flags: existing settings/sidecars unchanged. Original means this launch\n"
"only. Explicit mode flags override settings without rewriting the INI.\n";}
#endif
