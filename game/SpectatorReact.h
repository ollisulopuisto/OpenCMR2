#ifndef OPENCMR2_SPECTATOR_REACT_H
#define OPENCMR2_SPECTATOR_REACT_H
#include <cmath>
#include <cstdint>
// Spectator reactions (video.spectator_react, default off): heads follow the passing car,
// hands go up and people hop on fast close passes. Spectators stay 2D: every offset is in
// the card plane, applied to the already tessellated crowd card (CrowdMesh::Tessellate16).
//
// Pure functions of (car state, card placement, stage clock): replays and split screen give
// the same picture for the same replayed car state, render rate never changes the result,
// and nothing here reads the physics RNG or wall-clock time.
//
// Per-person variety without per-person art or state: one card carries several people, so
// variety is a smooth function of u (0..1 across the card width) plus the placement phase.
// Neighbouring vertices at the same u move together, so the card never tears.
// Constants are untuned first guesses; not yet checked on a native Mac.
namespace SpectatorReact {
struct Car{float x,z,speed;bool valid;};            // world units; speed in world units per second (Car::speed/65536 is per 25 Hz tick)
struct Card{float attend,cheer,look;};              // attend 0..1 (watching), cheer 0..1 (fast close pass), look -1..1 along the card's right axis

inline float Clamp01(float x){return x<0?0:x>1?1:x;}
inline float Smooth(float e0,float e1,float x){float t=Clamp01((x-e0)/(e1-e0));return t*t*(3-2*t);}

const float kWatchRadius=45.f;   // heads follow any car this close
const float kCheerRadius=30.f;   // fast passes this close make people cheer
const float kCheerSlow=12.f,kCheerFast=24.f; // speed gate for cheering, world units per second

// One card against every live car. rightX/rightZ: the card's local +x axis in world space
// (first row of its world matrix); its length does not matter.
inline Card Evaluate(float cardX,float cardZ,float rightX,float rightZ,const Car *cars,int count){
 Card out{0,0,0};
 float rlen=std::sqrt(rightX*rightX+rightZ*rightZ);bool axis=std::isfinite(rlen)&&rlen>1e-6f;
 float weight=0,lookSum=0;
 for(int i=0;i<count;i++){
  const Car &c=cars[i];
  if(!c.valid||!std::isfinite(c.x)||!std::isfinite(c.z)||!std::isfinite(c.speed)||!std::isfinite(cardX)||!std::isfinite(cardZ))continue;
  float dx=c.x-cardX,dz=c.z-cardZ,d=std::sqrt(dx*dx+dz*dz);
  if(!std::isfinite(d)||d>=kWatchRadius)continue;
  float attend=1.f-d/kWatchRadius;
  float near=d<kCheerRadius?1.f-d/kCheerRadius:0.f;
  float cheer=near*near*Smooth(kCheerSlow,kCheerFast,std::fabs(c.speed));
  if(attend>out.attend)out.attend=attend;
  if(cheer>out.cheer)out.cheer=cheer;
  if(axis){
   // Weighted, never a hard switch: two cars trading places turn heads smoothly.
   float lateral=(dx*rightX+dz*rightZ)/rlen,look=lateral/(d>4.f?d:4.f);
   if(look>1)look=1;if(look<-1)look=-1;
   weight+=attend;lookSum+=attend*look;
  }
 }
 out.look=weight>0?lookSum/weight:0;
 return out;
}

// Placement tempo, 1.4..1.9 hops per second. Per placement only: a tempo that varied along u
// would shear the phase apart across the card as the stage clock grows.
inline float HopTempo(uint32_t phase){return 1.4f+.5f*float((phase*2654435761u)>>8&0xffff)/65535.f;}

// Raised-arm frame (an atlas with a raised-arm cheer frame, or the authored peak forearm pose):
// a placement holds it while cheer >= its own threshold, 0.2..0.65 by placement, so a fast pass
// raises hands across the crowd in a spread, not all at once, and the closest cards go first.
// Per placement only: one atlas frame covers the whole card.
inline float RaiseThreshold(uint32_t phase){return .2f+.45f*float((phase*2246822519u)>>8&0xffff)/65535.f;}
inline bool HoldRaised(float cheer,uint32_t phase){return std::isfinite(cheer)&&cheer>0&&cheer>=RaiseThreshold(phase);}

// Card-plane offset for one vertex. y/bottom/height: card vertical extent; u: 0..1 across the card.
// Head look: top of the card leans toward the car, below the shoulders fixed, feet never slide.
// Cheer: hands up (upper card reaches upward), arm wave, and hops (whole person lifts, never below the ground).
// reach 0..1 scales the upper-card reach: 0 while the card shows a real raised-arm frame, so the arm
// art replaces the stretch; 1 otherwise.
inline void Offset(float y,float bottom,float height,float u,uint64_t ticks,uint32_t phase,const Card &card,float *dx,float *dy,float reach=1.f){
 *dx=0;*dy=0;
 if(!std::isfinite(y)||!std::isfinite(bottom)||!std::isfinite(height)||height<=0||!std::isfinite(u))return;
 if(!std::isfinite(card.attend)||!std::isfinite(card.cheer)||!std::isfinite(card.look))return;
 float attend=Clamp01(card.attend),cheer=Clamp01(card.cheer),look=card.look<-1?-1:card.look>1?1:card.look;
 if(attend<=0&&cheer<=0)return;
 float w=Clamp01((y-bottom)/height);
 float time=float((ticks%(65536ull*25*3600))/65536.0/25.0),p=(phase%6283)*.001f;
 float v1=.5f+.5f*std::sin(u*11.f+p*1.3f+.7f),v2=.5f+.5f*std::sin(u*29.f+p*.7f+2.1f);
 float head=Smooth(.6f,1.f,w),upper=Smooth(.55f,1.f,w);
 float x=look*attend*head*height*.05f*(.6f+.4f*v2);
 float yy=0;
 if(cheer>0){
  const float tau=6.2831853f;float tempo=HopTempo(phase);
  float join=Smooth(.3f,.7f,v1); // some people stay down and only wave
  float hop=std::sin(time*tau*tempo+p+u*11.f);if(hop<0)hop=0;
  yy+=cheer*join*hop*height*.08f;
  if(std::isfinite(reach))yy+=Clamp01(reach)*cheer*upper*height*.08f*(.6f+.4f*v2);
  x+=cheer*upper*std::sin(time*tau*tempo*1.25f+u*19.f+p*1.7f)*height*.03f;
 }
 *dx=x;*dy=yy;
}
}
#endif
