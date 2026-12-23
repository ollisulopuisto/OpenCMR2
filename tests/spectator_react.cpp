// Spectator reactions (video.spectator_react): heads follow the passing car, hands up
// and hops on fast close passes. Pure model only; the draw wiring is checked by
// spectator_react_wiring.py. Card geometry stays 2D: every offset is in the card plane.
#include "SpectatorReact.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static int failures;
static void Check(bool ok,const char *what){if(!ok){printf("FAIL: %s\n",what);failures++;}}

using namespace SpectatorReact;
static const uint64_t S=65536ull*25; // one second of authored stage time

// Tiny software raster harness: deform a 1x1 card (8x8 vertex grid) and report its
// silhouette rows/columns. Proves the model moves a card the way the eye should see it.
struct Box{float minX,maxX,minY,maxY;};
static Box Deform(const Card &c,uint64_t t,uint32_t phase,float u0,float u1){
 Box b={1e9f,-1e9f,1e9f,-1e9f};
 for(int i=0;i<=8;i++)for(int j=0;j<=8;j++){
  float u=u0+(u1-u0)*i/8.f,y=j/8.f,dx,dy;Offset(y,0,1,u,t,phase,c,&dx,&dy);
  float x=u+dx,yy=y+dy;b.minX=std::fmin(b.minX,x);b.maxX=std::fmax(b.maxX,x);b.minY=std::fmin(b.minY,yy);b.maxY=std::fmax(b.maxY,yy);
 }
 return b;
}

int main(){
 // Evaluate: no cars, far cars and stale (invalid) cars leave the crowd idle.
 Car none[2]={};
 Card idle=Evaluate(0,0,1,0,none,2);
 Check(idle.attend==0&&idle.cheer==0&&idle.look==0,"no valid car: idle");
 Car far[1]={{500,0,40,true}};
 Card farCard=Evaluate(0,0,1,0,far,1);
 Check(farCard.attend==0&&farCard.cheer==0,"far car ignored");
 Car stale[1]={{3,0,40,false}};
 Check(Evaluate(0,0,1,0,stale,1).cheer==0,"invalid car ignored");

 // Proximity and speed: a slow car is watched but not cheered; a fast close pass is cheered.
 Car slow[1]={{6,0,2,true}},fast[1]={{6,0,40,true}};
 Card slowCard=Evaluate(0,0,1,0,slow,1),fastCard=Evaluate(0,0,1,0,fast,1);
 Check(slowCard.attend>.5f,"slow nearby car is watched");
 Check(slowCard.cheer==0,"slow car does not make people jump");
 Check(fastCard.cheer>.5f,"fast close pass makes people cheer");
 // Native scale: the France 2:0 demo car does 0.85..1.4 units per 25 Hz tick (20..31 units a second).
 Car demo[1]={{6,0,1.2f*25,true}},crawl[1]={{6,0,.3f*25,true}};
 Check(Evaluate(0,0,1,0,demo,1).cheer>.5f,"native demo speed (1.2 units per tick, as units per second) cheers");
 Check(Evaluate(0,0,1,0,crawl,1).cheer==0,"native crawl (0.3 units per tick) does not cheer");
 Car fastFar[1]={{28,0,40,true}};
 Check(Evaluate(0,0,1,0,fastFar,1).cheer<fastCard.cheer,"closer pass cheers more");

 // Look direction follows the car along the card's right axis, both orientations.
 Car right[1]={{10,0,10,true}},left[1]={{-10,0,10,true}};
 Check(Evaluate(0,0,1,0,right,1).look>.5f,"car on the card's right: heads turn right");
 Check(Evaluate(0,0,1,0,left,1).look<-.5f,"car on the card's left: heads turn left");
 Check(Evaluate(0,0,-1,0,right,1).look<-.5f,"flipped card axis flips the look");
 Car ahead[1]={{0,10,10,true}};
 Check(std::fabs(Evaluate(0,0,1,0,ahead,1).look)<.05f,"car straight ahead: heads centred");
 Check(Evaluate(0,0,2,0,right,1).look==Evaluate(0,0,1,0,right,1).look,"card scale does not change the look");

 // Split screen: both cars count. A second car excites the crowd even if the first is far.
 Car two[2]={{500,0,40,true},{5,0,40,true}};
 Check(Evaluate(0,0,1,0,two,2).cheer==Evaluate(0,0,1,0,two+1,1).cheer,"second car alone drives the reaction");
 Car both[2]={{8,0,10,true},{-8,0,10,true}};
 Check(std::fabs(Evaluate(0,0,1,0,both,2).look)<.05f,"two equal cars on both sides: heads centred");
 // Look is continuous as two cars trade places (weighted, never a hard switch).
 float prev=Evaluate(0,0,1,0,both,2).look;bool smooth=true;
 for(int k=1;k<=100;k++){Car m[2]={{8,0,10,true},{-8+k*.05f,0,10,true}};float l=Evaluate(0,0,1,0,m,2).look;if(std::fabs(l-prev)>.05f)smooth=false;prev=l;}
 Check(smooth,"look moves smoothly as cars move");

 // Non-finite input refused.
 Car bad[1]={{NAN,0,40,true}};
 Card badCard=Evaluate(0,0,1,0,bad,1);
 Check(badCard.attend==0&&badCard.cheer==0&&badCard.look==0,"non-finite car refused");
 Check(Evaluate(0,0,0,0,right,1).look==0,"degenerate card axis: no look");

 // Offset: an idle crowd is untouched (flag on with no car == flag off).
 for(uint64_t t=0;t<20*S;t+=S/7)for(float u=0;u<=1;u+=.125f)for(float y=0;y<=1;y+=.25f){
  float dx,dy;Offset(y,0,1,u,t,1234,idle,&dx,&dy);if(dx!=0||dy!=0){Check(false,"idle crowd unchanged");t=20*S;break;}
 }

 // Head tracking moves only the top of the card toward the car; feet never slide.
 Card look{1,0,1};
 float dx,dy;
 Offset(0,0,1,.5f,3*S,7,look,&dx,&dy);Check(dx==0&&dy==0,"watching: feet fixed");
 Offset(.4f,0,1,.5f,3*S,7,look,&dx,&dy);Check(dx==0,"watching: body below the shoulders fixed");
 Offset(1,0,1,.5f,3*S,7,look,&dx,&dy);Check(dx>0&&dy==0,"watching: heads lean toward the car");
 Card lookLeft{1,0,-1};
 Offset(1,0,1,.5f,3*S,7,lookLeft,&dx,&dy);Check(dx<0,"watching left: heads lean left");

 // Cheering: hands up (upper body reaches up) and hops (whole person lifts, feet included).
 Card cheer{1,1,0};
 int lifted=0,grounded=0,stretched=0;float maxLift=0;
 for(uint64_t t=0;t<4*S;t+=S/25)for(float u=0;u<=1;u+=1/16.f){
  float fx,fy,hx,hy;Offset(0,0,1,u,t,99,cheer,&fx,&fy);Offset(1,0,1,u,t,99,cheer,&hx,&hy);
  if(fy>.01f)lifted++;if(fy<.002f)grounded++;if(hy-fy>.03f)stretched++;maxLift=std::fmax(maxLift,fy);
  Check(fy>=0,"hops never push feet below the ground");
  Check(std::fabs(hx)<=.08f&&hy<=.2f,"cheer bounded (8 percent sideways, 20 percent up)");
 }
 Check(lifted>0,"some people leave the ground");
 Check(grounded>0,"some people stay down at any moment (not lockstep)");
 Check(stretched>0,"hands up: the top of the card reaches upward");
 Check(maxLift<=.09f,"hop height bounded");

 // Per-person variety: at one instant different places on the card hop to different heights.
 {
  float lo=1,hi=0;for(float u=0;u<=1;u+=1/32.f){float a,b;Offset(0,0,1,u,2*S+S/3,99,cheer,&a,&b);lo=std::fmin(lo,b);hi=std::fmax(hi,b);}
  Check(hi-lo>.02f,"neighbours hop differently");
  float a1,b1,a2,b2;Offset(1,0,1,.3f,2*S,99,cheer,&a1,&b1);Offset(1,0,1,.3f,2*S,4242,cheer,&a2,&b2);
  Check(a1!=a2&&b1!=b2,"placements differ from each other");
 }

 // Continuity across the card (no tears) and across time (no pops at 25 Hz sim steps).
 {
  bool ok=true;
  for(float u=0;u<1;u+=1/256.f){float a,b,c,d;Offset(1,0,1,u,5*S,3,cheer,&a,&b);Offset(1,0,1,u+1/256.f,5*S,3,cheer,&c,&d);if(std::fabs(a-c)>.015f||std::fabs(b-d)>.015f)ok=false;}
  Check(ok,"offsets continuous along the card");
  ok=true;
  for(uint64_t t=0;t<4*S;t+=65536){float a,b,c,d;Offset(1,0,1,.4f,t,3,cheer,&a,&b);Offset(1,0,1,.4f,t+65536,3,cheer,&c,&d);if(std::fabs(a-c)>.06f||std::fabs(b-d)>.06f)ok=false;}
  Check(ok,"offsets continuous per sim step (under 6 percent of the card per 1/25 s)");
 }

 // Determinism: pure function of (state, time); identical calls give identical bits.
 {
  float a,b,c,d;Offset(.8f,0,1,.6f,123456789,77,cheer,&a,&b);Offset(.8f,0,1,.6f,123456789,77,cheer,&c,&d);
  Check(a==c&&b==d,"same inputs, same offsets");
 }

 // Scale: offsets scale with card height (cards come in many sizes).
 {
  float a,b,c,d;Offset(1,0,1,.4f,S,9,cheer,&a,&b);Offset(10,0,10,.4f,S,9,cheer,&c,&d);
  Check(std::fabs(c-10*a)<1e-3f&&std::fabs(d-10*b)<1e-3f,"offsets scale with card height");
  Offset(1,0,0,.4f,S,9,cheer,&a,&b);Check(a==0&&b==0,"zero-height card refused");
  Offset(NAN,0,1,.4f,S,9,cheer,&a,&b);Check(a==0&&b==0,"non-finite vertex refused");
 }

 // Render harness: the card silhouette behaves as intended at a hop peak.
 {
  Box rest=Deform(idle,S,5,0,1);
  Check(rest.minY==0&&rest.maxY==1&&rest.minX==0&&rest.maxX==1,"idle card silhouette unchanged");
  float best=0;for(uint64_t t=0;t<2*S;t+=S/25){Box b=Deform(cheer,t,5,0,1);best=std::fmax(best,b.maxY);}
  Check(best>1.05f,"cheering card silhouette rises above its rest top");
  Box watch=Deform(look,S,5,0,1);
  Check(watch.maxX>1.f&&watch.minX>=0,"watching right: silhouette leans right only");
  if(const char *dump=getenv("SPECTATOR_REACT_DUMP")){
   // Optional ASCII contact sheet of a 1x1 card over one second (for a human look).
   FILE *f=fopen(dump,"w");
   if(f){for(int k=0;k<25;k+=3){Box b=Deform(cheer,(uint64_t)k*S/25,5,0,1);fprintf(f,"t=%02d/25 x=[%.3f %.3f] y=[%.3f %.3f]\n",k,b.minX,b.maxX,b.minY,b.maxY);}fclose(f);}
  }
 }

 if(failures)printf("%d failure(s)\n",failures);else printf("spectator_react ok\n");
 // Raised-arm frame: per placement threshold, no one at rest, everyone at full cheer, a spread in between.
 {
  int held=0,total=0;bool monotone=true,quiet=true,full=true;
  for(uint32_t ph=0;ph<4000;ph+=7){
   total++;held+=HoldRaised(.42f,ph);
   quiet&=!HoldRaised(0,ph)&&!HoldRaised(.19f,ph)&&!HoldRaised(NAN,ph);full&=HoldRaised(1,ph)&&HoldRaised(.66f,ph);
   bool was=false;for(float c=0;c<=1;c+=1/64.f){bool now=HoldRaised(c,ph);if(was&&!now)monotone=false;was=now;}
  }
  Check(quiet,"raised arms: nobody at rest or below the lowest threshold");
  Check(full,"raised arms: everybody at a full cheer");
  Check(held>total/5&&held<total*4/5,"raised arms: a mid cheer raises some placements, not all");
  Check(monotone,"raised arms: once up, a stronger cheer keeps them up");
  Check(RaiseThreshold(1234)==RaiseThreshold(1234)&&RaiseThreshold(1)!=RaiseThreshold(2),"raised arms: threshold per placement, deterministic");
 }
 // reach 0 (card shows raised-arm art): no upper-body stretch, hops and look unchanged.
 {
  Card cheer{1,1,.5f};bool same=true,lower=true,neutral=true;
  for(uint64_t t=0;t<2*S;t+=S/25)for(float y=0;y<=1;y+=.125f){
   float a,b,c,d,e,f;Offset(y,0,1,.3f,t,11,cheer,&a,&b);Offset(y,0,1,.3f,t,11,cheer,&c,&d,0.f);Offset(y,0,1,.3f,t,11,cheer,&e,&f,1.f);
   same&=a==c&&a==e&&b==f;lower&=d<=b&&d>=0;
   if(y<.5f)neutral&=b==d; // below the shoulders the reach never applied
  }
  Check(same,"reach: default 1 is the old behaviour; sideways motion unchanged");
  Check(lower,"reach 0: card rises less, never below the ground");
  Check(neutral,"reach 0: lower body unchanged");
  float a,b,c,d;Offset(1,0,1,.3f,S/7,11,cheer,&a,&b,0.f);Offset(1,0,1,.3f,S/7,11,cheer,&c,&d,1.f);
  Check(d-b>.04f,"reach 0: the head no longer stretches up");
  Offset(1,0,1,.3f,S/7,11,cheer,&a,&b,NAN);Check(std::isfinite(b),"reach: non-finite refused");
 }
 return failures?1:0;
}
