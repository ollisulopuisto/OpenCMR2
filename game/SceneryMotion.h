#ifndef OPENCMR2_SCENERY_MOTION_H
#define OPENCMR2_SCENERY_MOTION_H
#include <cmath>
#include <cstddef>
#include <cstdint>
// Stage simulation clock only. Source geometry remains immutable; base fixed.
namespace SceneryMotion {
inline float Offset(float y,float bottom,float height,uint64_t ticks,uint32_t phase,bool tree){
 if(!std::isfinite(y)||!std::isfinite(bottom)||!std::isfinite(height)||height<=0)return 0;
 float weight=(y-bottom)/height;if(weight<0)weight=0;if(weight>1)weight=1;
 float time=float((ticks%(65536ull*25*3600))/65536.0/25.0);
 return std::sin(time*(tree?1.2f:2.4f)+(phase%6283)*.001f)*height*(tree?.045f:.025f)*weight*weight;
}

// Reactive spectators: excitement 0..1 from the player car's distance (world
// units) and speed. Constants are untuned guesses; no native Mac check yet.
inline float Excitement(float dx,float dz,float speed){
 if(!std::isfinite(dx)||!std::isfinite(dz)||!std::isfinite(speed))return 0;
 const float radius=35.f;
 float d=std::sqrt(dx*dx+dz*dz);if(d>=radius)return 0;
 float near=1.f-d/radius;
 float fast=std::fabs(speed)/30.f;if(fast<.25f)fast=.25f;if(fast>1.f)fast=1.f;
 return near*near*fast;
}
// Same feet-fixed weighting as Offset: larger sway plus a head bob, scaled by excitement.
inline float ReactiveOffset(float y,float bottom,float height,uint64_t ticks,uint32_t phase,float excitement){
 float base=Offset(y,bottom,height,ticks,phase,false);
 if(!std::isfinite(excitement)||excitement<=0||height<=0||!std::isfinite(y)||!std::isfinite(bottom))return base;
 if(excitement>1.f)excitement=1.f;
 float weight=(y-bottom)/height;if(weight<0)weight=0;if(weight>1)weight=1;
 float time=float((ticks%(65536ull*25*3600))/65536.0/25.0);
 return base*(1.f+2.f*excitement)+std::sin(time*9.f+(phase%6283)*.001f)*height*.03f*excitement*weight*weight;
}

// Irregular crowd sway. One card holds many people, so the sway varies smoothly across the card
// (u = 0..1 along its width): two waves with different tempos and wave numbers give neighbours different
// phases and speeds. Vertices at the same u move the same, so the card never tears. Feet stay fixed.
// Same 2.5 percent bound as Offset(). tempo varies per placement as well (0.75 to 1.3 times).
inline float PersonTempo(uint32_t phase){return 0.75f+0.55f*float((phase*2654435761u)>>8&0xffff)/65535.f;}
inline float PersonOffset(float y,float bottom,float height,float u,uint64_t ticks,uint32_t phase){
 if(!std::isfinite(y)||!std::isfinite(bottom)||!std::isfinite(height)||height<=0||!std::isfinite(u))return 0;
 float weight=(y-bottom)/height;if(weight<0)weight=0;if(weight>1)weight=1;
 float time=float((ticks%(65536ull*25*3600))/65536.0/25.0),p=(phase%6283)*.001f,tempo=PersonTempo(phase);
 float a=std::sin(time*2.4f*tempo+p+u*19.f),b=std::sin(time*3.7f*tempo+p*1.7f+u*31.f+1.3f);
 return (0.6f*a+0.4f*b)*height*.025f*weight*weight;
}
inline float ReactivePersonOffset(float y,float bottom,float height,float u,uint64_t ticks,uint32_t phase,float excitement){
 float base=PersonOffset(y,bottom,height,u,ticks,phase);
 if(!std::isfinite(excitement)||excitement<=0||height<=0||!std::isfinite(y)||!std::isfinite(bottom)||!std::isfinite(u))return base;
 if(excitement>1.f)excitement=1.f;
 float weight=(y-bottom)/height;if(weight<0)weight=0;if(weight>1)weight=1;
 float time=float((ticks%(65536ull*25*3600))/65536.0/25.0);
 return base*(1.f+2.f*excitement)+std::sin(time*9.f*PersonTempo(phase)+(phase%6283)*.001f+u*23.f)*height*.03f*excitement*weight*weight;
}

// The sway of one tree in one frame. The crown leans as Offset() says, and its leaves rustle: the texture shifts by up to
// .8 percent (strength 1) in gusts, not the geometry. The trunk and the texture's edges, where other texels would show, do
// not. The vertex shader does this per vertex (Gfx_SetWind, common.glsl Wind), so a swaying tree stays in its vertex
// buffer; ApplyWind is the same in C++, for the tests. scale: WindScale() of the tree's distance.
struct WindFrame{float offset=0,rustle=0,phase[4]={0,0,0,0};};
inline WindFrame MakeWindFrame(float height,uint64_t ticks,uint32_t phase,float strength,float scale){
 WindFrame f;float time=float((ticks%(65536ull*25*3600))/65536.0/25.0),p=(phase%6283)*.001f;
 f.offset=std::sin(time*1.2f+p)*height*.045f*scale;
 float gust=.35f+.65f*(.5f+.5f*std::sin(time*.45f+p)*std::sin(time*.19f+p*.6f+1.f));
 f.rustle=(std::isfinite(strength)&&strength>0)?.008f*strength*gust*scale:0.f;
 const float wave[4]={time*5.3f+p,time*8.9f+p*1.3f,time*4.7f+p*.7f,time*7.7f+p*1.9f};
 for(int k=0;k<4;k++)f.phase[k]=std::fmod(wave[k],6.28318530718f); // small numbers: the shader's sine is exact enough
 return f;
}
// Scale of a tree's sway this far from the eye: full to 60% of video.tree_wind_radius, fading to 0 at it. A
// radius of 0 or less is no limit.
inline float WindScale(float distance,int radius){
 if(radius<=0)return 1.f;
 float full=radius*0.6f;
 if(distance>=radius)return 0.f;
 return distance>full?(radius-distance)/(radius-full):1.f;
}
// What the shader does with one vertex, for the tests.
inline void ApplyWind(const WindFrame &f,float bottom,float height,float *x,float y,float *u,float *v){
 if(!(height>0))return;
 auto unit=[](float a){return a<0?0.f:a>1?1.f:a;};
 const float h=(y-bottom)/height,lean=unit(h),a=*u,b=*v;
 *x+=f.offset*lean*lean;
 const float amp=f.rustle*unit((h-.35f)/.3f)*unit(std::fmin(std::fmin(a,1.f-a),std::fmin(b,1.f-b))/.06f);
 *u+=amp*(.6f*std::sin(f.phase[0]+a*37.f+b*23.f)+.4f*std::sin(f.phase[1]-a*53.f+b*41.f));
 *v+=amp*(.6f*std::sin(f.phase[2]+a*29.f-b*43.f)+.4f*std::sin(f.phase[3]+a*47.f+b*31.f));
}
}
#endif
