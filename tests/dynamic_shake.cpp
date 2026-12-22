// Opt-in dynamic chase-camera shake: still on smooth ground, rougher ground
// shakes more, a hit gives one damped kick, bounded and finite.
#include "DynamicShake.h"
#include <cmath>
#include <cstdio>
static int failures;
static void Check(bool ok, const char *what){ if(!ok){ printf("FAIL: %s\n", what); failures++; } }
static float PeakUp(float speed, float rough, int level, int pct, int frames=240){
    DynamicShakeState s; float peak=0;
    for(int i=0;i<frames;i++){ DynamicShake::Step(s,1.f/60.f,speed,rough,i==10?level:0,pct); peak=std::fmax(peak,std::fabs(s.outUp)); }
    return peak;
}
int main(){
    Check(PeakUp(1.f,0.f,0,100)==0.f, "smooth ground is perfectly still");
    Check(PeakUp(0.f,1.f,0,100)==0.f, "standing still does not shake");
    float low=PeakUp(1.f,.3f,0,100), high=PeakUp(1.f,1.f,0,100);
    Check(low>0.f && high>low, "rougher ground shakes more");
    Check(high<=DynamicShake::kTremorPeak*1.001f, "tremor stays under its cap");
    Check(PeakUp(1.f,1.f,0,0)==0.f, "amount 0 is off");
    Check(PeakUp(1.f,1.f,0,200)>high*1.9f, "amount scales the shake");
    // A hit: kick appears, then settles back near zero.
    DynamicShakeState s; float peak=0,late=0;
    for(int i=0;i<180;i++){ DynamicShake::Step(s,1.f/60.f,0.f,0.f,i==5?8:0,100); float a=std::fabs(s.outUp); if(i<60)peak=std::fmax(peak,a); if(i>=120)late=std::fmax(late,a); }
    Check(peak>DynamicShake::kKickPeak*.5f, "a hard hit gives a visible kick");
    Check(peak<=DynamicShake::kKickPeak*1.5f+1e-6f, "kick is bounded");
    Check(late<0.002f, "kick settles within two seconds");
    Check(PeakUp(0.f,0.f,8,100)>PeakUp(0.f,0.f,2,100), "harder hit kicks harder");
    // One held level is one kick, not a continuous wobble.
    DynamicShakeState h; float tail=0;
    for(int i=0;i<240;i++){ DynamicShake::Step(h,1.f/60.f,0.f,0.f,8,100); if(i>=150)tail=std::fmax(tail,std::fabs(h.outUp)); }
    Check(tail<0.002f, "a held shake level does not retrigger");
    // Bad input and long frames stay finite and bounded.
    DynamicShakeState b; DynamicShake::Step(b,NAN,1.f,1.f,8,100); Check(b.outUp==0.f,"NaN dt is ignored");
    DynamicShake::Step(b,5.f,INFINITY,1.f,8,100); Check(b.outUp==0.f,"infinite speed is ignored");
    DynamicShake::Step(b,5.f,1.f,1.f,8,100); Check(std::isfinite(b.outUp)&&std::fabs(b.outUp)<1.f,"huge dt stays bounded");
    // Starting or restarting a chase record must drop its active kick without touching
    // another view's state (for example, player two in split screen).
    auto &a = DynamicShake::RecordState(0);
    auto &other = DynamicShake::RecordState(2);
    DynamicShake::Step(a,1.f/60.f,1.f,1.f,8,100);
    DynamicShake::Step(other,1.f/60.f,1.f,1.f,8,100);
    Check(a.kickVel != 0.f && other.kickVel != 0.f, "both records are shaking before restart");
    DynamicShake::ResetRecord(0);
    DynamicShake::Step(a,1.f/60.f,0.f,0.f,0,100);
    Check(a.outUp == 0.f && a.outRight == 0.f, "a restarted record has no old kick");
    Check(other.kickVel != 0.f, "restart does not touch a different record");
    if(failures==0){ puts("dynamic shake: still, rough, kick and bounds hold"); return 0; }
    return 1;
}
