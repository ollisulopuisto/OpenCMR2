#ifndef OPENCMR2_ROAD_CREST_H
#define OPENCMR2_ROAD_CREST_H
// Rounded road crests and dips (--road-crest-rounding). Visual only.
//
// The road's height profile is a chain of flat facets. `Field` holds one
// vertical offset field for a stage: along the route the road surface is
// smoothed over a few metres (per lane, so camber and cross slope stay), and
// offset = smoothed - original. The offset is full across the road, fades to
// zero over the verge, and is capped. Collision, route, AI and replay data
// never see it: `Displace` moves only the render model's vertices (cutting
// long facets so the curve shows), and everything standing on the road adds
// the same field at draw time (RoadCrestDraw.h).
//
// Pure byte-buffer/geometry code, no game state: tests and the offline probe
// run exactly the code the game runs.
#include <cmath>
#include "RoadRounding.h"

namespace RoadCrest {
using RoadRounding::detail::V2;
struct Options{
 double halfWindow=5.0; // smoothing half window along the road (metres)
 double balance=1.0;    // 0 = cut inside every corner, 1 = part of the cut is given back beside it (smaller offsets)
 double maxOffset=0.10; // hard cap on the vertical offset (metres)
 double verge=3.0;      // fade to zero over this much verge beside the road
 double tolerance=0.01; // the drawn facets follow the smooth surface this closely (metres)
 double bankTolerance=0.04; // banks likewise; loosened first, up to bankGiveUp, when a model would get too large
 double bankGiveUp=0.35;
 size_t maxTriangles=100000; // of the whole model; the file counts them in 32 bits, the cap is for draw cost and memory
};
struct Stats{int trianglesBefore=0,trianglesAfter=0,addedVertices=0,movedVertices=0,coarseMeshes=0;double maxOffset=0,length=0,active=0;};

namespace detail{
using namespace RoadRounding::detail;
struct Model{ // plain stage layout, checked
 uint32_t nv=0,nt=0;int nm=0;size_t ms=48,ss=0,ts=0,vs=0,ls=0,end=0;struct Mesh{uint32_t v0,vc,t0,tc;};std::vector<Mesh> mesh;
 bool Parse(const uint8_t*in,size_t n){
  if(!in||n<48||n>64u*1024*1024||memcmp(in,"PP_F",4))return false;nv=U32(in+20);nt=U32(in+32);nm=U16(in+26);const int ns=U16(in+30);
  if(U16(in+24)||U16(in+28)||U32(in+16)||U16(in+38)||U16(in+40)||!nm||nv>200000||nt>200000)return false;
  ss=ms+size_t(nm)*288;ts=ss+size_t(ns)*136;vs=ts+size_t(nt)*76;ls=vs+size_t(nv)*48;end=ls+size_t(nv)*4;
  if(end>n||U32(in+8)!=end||U32(in+12)<end||U32(in+12)>n)return false;
  uint64_t v=0,t=0;mesh.resize(nm);for(int i=0;i<nm;i++){const uint8_t*m=in+ms+size_t(i)*288;Mesh M{(uint32_t)v,U32(m+16),(uint32_t)t,U32(m+40)};
   if(U32(m+12)!=v*48||U32(m+36)!=t*76||U32(m+52)!=v*4||M.vc>=2000)return false;v+=M.vc;t+=M.tc;mesh[i]=M;}
  return v==nv&&t==nt;}
};
inline double Smooth01(double t){t=std::max(0.0,std::min(1.0,t));return t*t*(3-2*t);}
}

// x,z metre pairs of a stage's .cat route file (0x2c-byte nodes, 16.16; the
// route ends at the last node with flag bit 0, as in the game's loader).
inline std::vector<double> RoutePoints(const uint8_t*b,size_t n){std::vector<double> r;size_t count=b?n/44:0,last=count;
 for(size_t i=count;i-->1;)if(b[i*44+0x18]&1){last=i+1;break;}
 for(size_t i=0;i<last;i++){r.push_back((int32_t)detail::U32(b+i*44)/65536.0);r.push_back((int32_t)detail::U32(b+i*44+8)/65536.0);}return r;}

class Field{
 static constexpr double DS=0.5,DL=0.5;static constexpr int LN=16; // lanes -8..8 m
 struct Station{V2 c,t,n;double wl,wr,fl,fr,amp;}; // half widths of the road left/right, fade ends, strength
 std::vector<Station> st;std::vector<float> off,ground; // (2*LN+1) lanes per station
 std::unordered_map<uint64_t,std::vector<int>> grid;static constexpr double CELL=8;double worst=0;
 static uint64_t Key(long long x,long long z){return (uint64_t(x)<<32)^uint64_t(uint32_t(z));}
 static long long Cell(double v){return (long long)std::floor(v/CELL);}
 template<class F> static void Window(std::vector<double>&v,int r,F f){std::vector<double> o(v.size());for(size_t i=0;i<v.size();i++){double a=v[i];for(int k=std::max(0,(int)i-r);k<=std::min((int)v.size()-1,(int)i+r);k++)a=f(a,v[k]);o[i]=a;}v.swap(o);}
 static void Box(std::vector<double>&v,int r){if(v.empty())return;std::vector<double> p(v.size()+1,0);for(size_t i=0;i<v.size();i++)p[i+1]=p[i]+v[i];const int n=(int)v.size();for(int i=0;i<n;i++){int a=std::max(0,i-r),b=std::min(n-1,i+r);v[i]=(p[b+1]-p[a])/(b-a+1);}}
 double Lane(const std::vector<float>&v,size_t i,double l)const{double f=std::max(0.0,std::min(2.0*LN,l/DL+LN));int k=std::min(2*LN-1,(int)f);f-=k;const float*p=&v[i*(2*LN+1)+k];return p[0]*(1-f)+p[1]*f;}
public:
 bool Ready()const{return !st.empty();}
 void Clear(){st.clear();off.clear();ground.clear();grid.clear();}
 double MaxOffset()const{return worst;}
 size_t Stations()const{return st.size();}
 double Strength(size_t i)const{return st[i].amp;}
 // Offset on the road at station i, lane l (metres from the route line).
 double StationOffset(size_t i,double l)const{return Lane(off,i,l)*st[i].amp;}
 V2 StationPoint(size_t i,double l)const{return {st[i].c.x+st[i].n.x*l,st[i].c.z+st[i].n.z*l};}
 double StationGround(size_t i,double l)const{return Lane(ground,i,l);}
 double HalfWidth(size_t i,bool right)const{return right?st[i].wr:st[i].wl;}

 // `route`: x,z pairs of the stage route in metres (any spacing).
 bool Build(const uint8_t*in,size_t n,const char*stage,const std::vector<double>&route,const Options&opt={}){
  using namespace detail;Clear();worst=0;for(const char*c=stage;c&&*c;c++)if(*c=='\\'||*c=='/')stage=c+1;
  const char*pattern=RoadRounding::RoadPattern(stage);Model m;if(!pattern||route.size()<4||!m.Parse(in,n))return false;
  // Triangles by plan cell; road by texture name.
  std::vector<std::string> names=RoadRounding::TextureNames(in,n);std::vector<char> slot(names.size());{std::regex rx(pattern,std::regex::icase|std::regex::optimize);for(size_t i=0;i<names.size();i++)slot[i]=std::regex_search(names[i],rx);}
  struct Tri{double x[3],y[3],z[3],d;};std::vector<Tri> tris;std::unordered_map<uint64_t,std::vector<int>> cells;
  for(auto&M:m.mesh)for(uint32_t t=0;t<M.tc;t++){const uint8_t*r=in+m.ts+size_t(M.t0+t)*76;int32_t s;memcpy(&s,r+4,4);if(s<0||size_t(s)>=slot.size()||!slot[s])continue;Tri T;
   for(int k=0;k<3;k++){uint32_t id=U16(r+64+k*2);if(id>=M.vc)return false;const uint8_t*v=in+m.vs+size_t(M.v0+id)*48;T.x[k]=F32(v);T.y[k]=F32(v+4);T.z[k]=F32(v+8);if(!std::isfinite(T.x[k]+T.y[k]+T.z[k])||std::fabs(T.x[k])>1e6||std::fabs(T.z[k])>1e6)return false;}
   T.d=(T.x[1]-T.x[0])*(T.z[2]-T.z[0])-(T.z[1]-T.z[0])*(T.x[2]-T.x[0]);if(std::fabs(T.d)<1e-6)continue;
   auto mn=[](const double*v){return std::min({v[0],v[1],v[2]});};auto mx=[](const double*v){return std::max({v[0],v[1],v[2]});};
   for(long long x=Cell(mn(T.x));x<=Cell(mx(T.x));x++)for(long long z=Cell(mn(T.z));z<=Cell(mx(T.z));z++)cells[Key(x,z)].push_back((int)tris.size());tris.push_back(T);}
  if(tris.empty())return false;
  // Road height under a point, the level nearest to `near` (the highest when near is NaN).
  auto height=[&](double x,double z,double near,double&y){auto it=cells.find(Key(Cell(x),Cell(z)));if(it==cells.end())return false;bool any=false;
   for(int i:it->second){const Tri&T=tris[i];double w=((T.x[1]-T.x[0])*(z-T.z[0])-(T.z[1]-T.z[0])*(x-T.x[0]))/T.d,u=((T.x[2]-T.x[1])*(z-T.z[1])-(T.z[2]-T.z[1])*(x-T.x[1]))/T.d,v=1-u-w;
    if(u<-1e-4||v<-1e-4||w<-1e-4)continue;double q=u*T.y[0]+v*T.y[1]+w*T.y[2];if(!any||(std::isnan(near)?q>y:std::fabs(q-near)<std::fabs(y-near))){y=q;any=true;}}
   return any;};
  // Route line at even spacing, smoothed so that the cross directions turn evenly.
  std::vector<double> px,pz;auto resample=[&](const std::vector<double>&x,const std::vector<double>&z){px.clear();pz.clear();double carry=0;for(size_t i=0;i+1<x.size();i++){double l=std::hypot(x[i+1]-x[i],z[i+1]-z[i]);if(!(l>1e-9))continue;if(l>200)return false;double d=carry;for(;d<l;d+=DS){px.push_back(x[i]+(x[i+1]-x[i])*d/l);pz.push_back(z[i]+(z[i+1]-z[i])*d/l);if(px.size()>60000)return false;}carry=d-l;}return px.size()>40;};
  {std::vector<double> x,z;for(size_t i=0;i+1<route.size();i+=2){if(!std::isfinite(route[i]+route[i+1]))return false;x.push_back(route[i]);z.push_back(route[i+1]);}if(!resample(x,z))return false;for(int k=0;k<2;k++){Box(px,6);Box(pz,6);}x=px;z=pz;if(!resample(x,z))return false;}
  const int N=(int)px.size(),W=2*LN+1;st.resize(N);
  for(int i=0;i<N;i++){int a=std::max(0,i-1),b=std::min(N-1,i+1);double x=px[b]-px[a],z=pz[b]-pz[a],l=std::hypot(x,z);if(l<1e-9){Clear();return false;}st[i].c={px[i],pz[i]};st[i].t={x/l,z/l};st[i].n={-z/l,x/l};}
  // Road heights per lane. A lane off the road repeats the nearest road lane.
  std::vector<double> h(size_t(N)*W),wl(N,0),wr(N,0),valid(N,0);double prev=std::nan("");int gap=0;
  for(int i=0;i<N;i++){double y;bool ok=height(px[i],pz[i],prev,y)&&(std::isnan(prev)||std::fabs(y-prev)<1.0+gap*0.5);
   if(!ok){if(++gap>20)prev=std::nan("");for(int k=0;k<W;k++)h[size_t(i)*W+k]=i?h[size_t(i-1)*W+k]:0;continue;}
   gap=0;prev=y;valid[i]=1;h[size_t(i)*W+LN]=y;for(int side:{-1,1}){double last=y,&w=side<0?wl[i]:wr[i];bool on=true;for(int k=1;k<=LN;k++){double q;if(on&&height(px[i]+st[i].n.x*k*DL*side,pz[i]+st[i].n.z*k*DL*side,last,q)&&std::fabs(q-last)<0.5){last=q;w=k*DL;}else on=false;h[size_t(i)*W+LN+side*k]=last;}}}
  // Smoothed minus original, per lane.
  const int r=std::max(1,(int)std::lround(opt.halfWindow/DS));off.assign(size_t(N)*W,0);ground.resize(size_t(N)*W);
  for(int k=0;k<W;k++){std::vector<double> f(N),d(N),e;for(int i=0;i<N;i++){f[i]=h[size_t(i)*W+k];ground[size_t(i)*W+k]=(float)f[i];}
   d=f;Box(d,r);for(int i=0;i<N;i++)d[i]-=f[i];e=d;Box(e,r);
   for(int i=0;i<N;i++){double v=d[i]-opt.balance*e[i];off[size_t(i)*W+k]=(float)v;}}
  // Cap: a crest that would move further is scaled down as a whole (a clipped
  // curve would show the old corner again), easing in and out along the road.
  {std::vector<double> scale(N,1);for(int i=0;i<N;i++){double top=0;for(int k=0;k<W;k++)top=std::max(top,(double)std::fabs(off[size_t(i)*W+k]));if(top>opt.maxOffset)scale[i]=opt.maxOffset/top;}
   Window(scale,2*r,[](double a,double b){return std::min(a,b);});Box(scale,2*r);for(int i=0;i<N;i++)for(int k=0;k<W;k++)off[size_t(i)*W+k]*=(float)scale[i];}
  // Strength: zero at gaps, steps in the surface and the ends of the route, and where the field has no room.
  std::vector<double> amp(N),fl(N),fr(N);
  for(int i=0;i<N;i++){amp[i]=valid[i]&&(i==0||std::fabs(h[size_t(i)*W+LN]-h[size_t(i-1)*W+LN])<0.3)?1:0;if(i<2*r+2||i>=N-2*r-2)amp[i]=0;}
  auto lo=[](double a,double b){return std::min(a,b);};auto hi=[](double a,double b){return std::max(a,b);};
  Window(amp,2*r+1,lo);
  Window(wl,8,hi);Window(wr,8,hi);Box(wl,8);Box(wr,8);
  {std::unordered_map<uint64_t,std::vector<int>> g;for(int i=0;i<N;i++)g[Key(Cell(px[i]),Cell(pz[i]))].push_back(i);
   for(int i=0;i<N;i++){double room=1e9; // half the distance to another leg of the route
    for(long long x=Cell(px[i])-3;x<=Cell(px[i])+3;x++)for(long long z=Cell(pz[i])-3;z<=Cell(pz[i])+3;z++){auto it=g.find(Key(x,z));if(it==g.end())continue;for(int j:it->second){double d=std::hypot(px[j]-px[i],pz[j]-pz[i]);if(std::abs(j-i)*DS>2*d+6)room=std::min(room,d/2);}}
    int a=std::max(0,i-6),b=std::min(N-1,i+6);double turn=st[a].t.x*st[b].t.z-st[a].t.z*st[b].t.x,rad=std::fabs(turn)>1e-6?(b-a)*DS/std::fabs(turn):1e9; // inside of a bend: 0.8 of the radius
    fl[i]=std::min(wl[i]+opt.verge,std::min(room,turn<0?0.8*rad:1e9));fr[i]=std::min(wr[i]+opt.verge,std::min(room,turn>0?0.8*rad:1e9));}}
  Window(fl,8,lo);Window(fr,8,lo);Box(fl,8);Box(fr,8);
  for(int i=0;i<N;i++){amp[i]=std::min(amp[i],std::min(std::max(0.0,std::min(1.0,fl[i]-wl[i])),std::max(0.0,std::min(1.0,fr[i]-wr[i]))));}
  Window(amp,6,lo);Box(amp,6);
  for(int i=0;i<N;i++){Station&s=st[i];s.wl=wl[i];s.wr=wr[i];s.fl=std::max(fl[i],wl[i]);s.fr=std::max(fr[i],wr[i]);s.amp=amp[i];
   double reach=std::max(s.fl,s.fr)+1;if(amp[i]>0)for(long long x=Cell(px[i]-reach);x<=Cell(px[i]+reach);x++)for(long long z=Cell(pz[i]-reach);z<=Cell(pz[i]+reach);z++)grid[Key(x,z)].push_back(i);
   for(int k=0;k<W;k++)worst=std::max(worst,(double)std::fabs(off[size_t(i)*W+k]*amp[i]));}
  return true;}

 // Offset at a plan position; `road`: height of the original road there (extended over the verge).
 double Raw(double x,double z,double*road=nullptr)const{
  auto it=grid.find(Key(Cell(x),Cell(z)));if(it==grid.end())return 0;double best=1e30,out=0;const int N=(int)st.size();
  for(int i:it->second){if(i+1>=N)continue;const Station&a=st[i],&b=st[i+1];double g0=(x-a.c.x)*a.t.x+(z-a.c.z)*a.t.z,g1=(x-b.c.x)*b.t.x+(z-b.c.z)*b.t.z;if(g0<0||g1>=0)continue;
   const double t=g0/(g0-g1);const double l=((x-a.c.x)*a.n.x+(z-a.c.z)*a.n.z)*(1-t)+((x-b.c.x)*b.n.x+(z-b.c.z)*b.n.z)*t;if(std::fabs(l)>=best)continue;
   auto mix=[&](double p,double q){return p*(1-t)+q*t;};const double w=l<0?mix(a.wl,b.wl):mix(a.wr,b.wr),f=l<0?mix(a.fl,b.fl):mix(a.fr,b.fr),d=std::fabs(l);if(d>=std::max(f,w))continue;best=d;
   const double lane=l<0?-std::min(d,w):std::min(d,w),fade=d<=w?1:1-detail::Smooth01((d-w)/std::max(1e-6,f-w));
   out=mix(Lane(off,i,lane),Lane(off,i+1,lane))*mix(a.amp,b.amp)*fade;if(road)*road=mix(Lane(ground,i,lane),Lane(ground,i+1,lane));}
  return best<1e29?out:0;}
 // The whole field at road level, nothing on another level (bridges).
 double Fixed(double x,double y,double z)const{double h=0,d=Raw(x,z,&h);return d==0?0:d*(1-detail::Smooth01((std::fabs(y-h)-2)/3));}
 // The offset in two shares the cuts follow to a tolerance each: the road's own, and the banks' (BankRounding::Ground).
 struct Shares{double road,bank;};Shares Split(double x,double y,double z)const{return {Fixed(x,y,z),0};}bool Banks()const{return false;}
};

// The offsets the drawn ground really has: its moved triangles with the offset
// of each corner. Everything drawn on the road samples this, not the smooth
// field, so tyres and marks meet the facets on screen exactly.
class Surface{
public:
 struct Tri{float x[3],y[3],z[3],d[3];}; // y: height before the offset
private:
 std::vector<Tri> tris;std::unordered_map<uint64_t,std::vector<int>> grid;static constexpr double CELL=4;
 static long long Cell(double v){return (long long)std::floor(v/CELL);}static uint64_t Key(long long x,long long z){return (uint64_t(x)<<32)^uint64_t(uint32_t(z));}
public:
 bool Ready()const{return !tris.empty();}
 void Clear(){tris.clear();grid.clear();}
 size_t Size()const{return tris.size();}
 const Tri&At(size_t i)const{return tris[i];}
 void Add(const Tri&t){double x0=std::min({t.x[0],t.x[1],t.x[2]}),x1=std::max({t.x[0],t.x[1],t.x[2]}),z0=std::min({t.z[0],t.z[1],t.z[2]}),z1=std::max({t.z[0],t.z[1],t.z[2]});if(x1-x0>400||z1-z0>400)return;
  for(long long x=Cell(x0);x<=Cell(x1);x++)for(long long z=Cell(z0);z<=Cell(z1);z++)grid[Key(x,z)].push_back((int)tris.size());tris.push_back(t);}
 // Triangles whose cells touch a plan box.
 std::vector<int> Near(double x0,double z0,double x1,double z1)const{std::vector<int> r;for(long long x=Cell(x0);x<=Cell(x1);x++)for(long long z=Cell(z0);z<=Cell(z1);z++){auto it=grid.find(Key(x,z));if(it!=grid.end())r.insert(r.end(),it->second.begin(),it->second.end());}std::sort(r.begin(),r.end());r.erase(std::unique(r.begin(),r.end()),r.end());return r;}
 // Offset and undisplaced ground height under a point, on the level nearest to y.
 bool Under(double x,double y,double z,double&offset,double&ground)const{auto it=grid.find(Key(Cell(x),Cell(z)));if(it==grid.end())return false;bool any=false;
  for(int i:it->second){const Tri&t=tris[i];const double ax=t.x[1]-t.x[0],az=t.z[1]-t.z[0],bx=t.x[2]-t.x[0],bz=t.z[2]-t.z[0],d=ax*bz-az*bx;if(std::fabs(d)<1e-9)continue;const double px=x-t.x[0],pz=z-t.z[0],v=(px*bz-pz*bx)/d,w=(ax*pz-az*px)/d,u=1-v-w;
   if(u<-1e-5||v<-1e-5||w<-1e-5)continue;const double h=u*t.y[0]+v*t.y[1]+w*t.y[2];if(!any||std::fabs(h-y)<std::fabs(ground-y)){ground=h;offset=u*t.d[0]+v*t.d[1]+w*t.d[2];any=true;}}
  return any;}
 // Fixed scenery: the whole offset on its own level, nothing on another level (bridges).
 double Fixed(double x,double y,double z)const{double d=0,h=0;return Under(x,y,z,d,h)?d*(1-detail::Smooth01((std::fabs(y-h)-2)/3)):0;}
 // Share of the offset something at `up` metres above the ground gets: all of it
 // up to 0.25 m, none from 1.5 m, so nothing jumps on take-off or landing.
 static double LooseShare(double up){return up>=0?1-detail::Smooth01((up-0.25)/1.25):1-detail::Smooth01((-up-1)/2);}
 double Loose(double x,double y,double z)const{double d=0,h=0;return Under(x,y,z,d,h)?d*LooseShare(y-h):0;}
};

// World-space scenery (fences, walls, banners, forest strips) stands on long
// straight cards, and between a card's corners the moved ground may curve away
// below. `Footing` lowers such corners just enough that no foot hangs in the
// air. It works per plan position over all scenery of a stage, so panels that
// share a post stay joined, and a card's top moves with its foot.
class Footing{
 std::unordered_map<uint64_t,float> low;
 static uint64_t Key(double x,double z){return (uint64_t((long long)std::llround(x*100))<<32)^uint64_t(uint32_t(std::llround(z*100)));}
public:
 void Clear(){low.clear();}
 double Lower(double x,double z)const{auto it=low.find(Key(x,z));return it==low.end()?0:it->second;}
 // Offset of a scenery vertex: with the ground, minus what its cards need.
 double Offset(const Surface&s,double x,double y,double z)const{return s.Fixed(x,y,z)-Lower(x,z);}
 // One edge of a card, both ends on the ground (within 0.5 m).
 void Edge(const Surface&s,const double a[3],const double b[3]){double d,h;if(!s.Under(a[0],a[1],a[2],d,h)||a[1]-h>0.5||!s.Under(b[0],b[1],b[2],d,h)||b[1]-h>0.5)return;
  const double oa=s.Fixed(a[0],a[1],a[2]),ob=s.Fixed(b[0],b[1],b[2]),len=std::hypot(b[0]-a[0],b[2]-a[2]);if(len<0.5||len>200)return;double need=0;const int n=std::max(4,(int)std::ceil(len/0.5));
  for(int i=1;i<n;i++){const double u=double(i)/n,x=a[0]+(b[0]-a[0])*u,y=a[1]+(b[1]-a[1])*u,z=a[2]+(b[2]-a[2])*u;if(!s.Under(x,y,z,d,h)||std::fabs(y-h)>2)continue;const double lift=oa*(1-u)+ob*u-d;need=std::max(need,std::min(lift,y-h+lift));} // what was buried may stay so
  if(need<0.003)return;for(const double*p:{a,b}){float&v=low.emplace(Key(p[0],p[2]),0.f).first->second;v=std::max(v,(float)need);}}
 // Every world-space part of a stage object file (temp.obj, temp.sht).
 void Add(const Surface&s,const uint8_t*b,size_t n){using namespace detail;if(!b||n<48||memcmp(b,"PP_F",4)||U16(b+24))return;const size_t nm=U16(b+26),no=U16(b+28),ns=U16(b+30),os=48+(nm+no)*288,ts=os+no*160+ns*136+size_t(U16(b+40))*28,vs=ts+size_t(U32(b+32))*76;if(vs>n)return;
  for(size_t k=0;k<no;k++){const uint32_t mo=U32(b+os+k*160+12);if(mo>=no*288)continue;const uint8_t*m=b+48+nm*288+mo;if(U32(m+0x30)&2)continue;const size_t vo=U32(m+12),vc=U32(m+16),to=U32(m+36),tc=U32(m+40);if(vs+vo+vc*48>n||ts+to+tc*76>vs)continue;
   for(size_t t=0;t<tc;t++){const uint8_t*r=b+ts+to+t*76+64;for(int c=0;c<3;c++){const size_t i=U16(r+c*2),j=U16(r+(c+1)%3*2);if(i>=vc||j>=vc||i==j)continue;double p[2][3];for(int q=0;q<3;q++){p[0][q]=F32(b+vs+vo+i*48+q*4);p[1][q]=F32(b+vs+vo+j*48+q*4);}Edge(s,p[0],p[1]);}}}}
};

// Draw offsets of one car. Every tyre gets the offset of the ground under it;
// the body gets the average over a car length, so the drawn suspension takes up
// the difference, at most `travel` metres of it. Heights are world metres.
struct CarPose{double x,z,fx,fz;double wheel[4][3];double radius;}; // body position, forward direction (plan), hub centres
struct CarOffsets{double body=0,wheel[4]={0,0,0,0};}; // wheel: relative to the body
inline CarOffsets PlaceCar(const Surface&s,const CarPose&p,double travel=0.07){
 CarOffsets o;double low=0,d,h;for(auto&w:p.wheel)low+=(w[1]-p.radius)/4;
 double sum=0,weight=0;for(int k=-4;k<=4;k++){const double r=k*0.6,q=1-std::abs(k)/5.0;weight+=q;if(s.Under(p.x+p.fx*r,low,p.z+p.fz*r,d,h))sum+=q*d*Surface::LooseShare(low-h);}
 o.body=sum/weight;
 for(int i=0;i<4;i++){const auto&w=p.wheel[i];const double foot=w[1]-p.radius,want=s.Loose(w[0],foot,w[2]);o.wheel[i]=std::max(-travel,std::min(travel,want-o.body));}
 return o;}

// Moves the ground of a render model by the field. Facets are cut (longest
// edge first, both sides of an edge alike, so no cracks) until they follow the
// smooth surface. False (out untouched) for other layouts or when nothing moves.
template<class Offsets> bool Displace(const uint8_t*in,size_t n,const Offsets&field,std::vector<uint8_t>&out,Stats*stats=nullptr,Options opt={},Surface*surface=nullptr){
 using namespace detail;Model m;if(!field.Ready()||!m.Parse(in,n))return false;Stats sst;
 struct Vtx{double x,y,z;};struct Corner{int weld;uint32_t local;uint8_t col[4];};struct Tri{Corner c[3];uint32_t rec;int mesh;};
 std::vector<double> tol(m.nm,opt.tolerance),bankTol(m.nm,field.Banks()?opt.bankTolerance:1e9);
 std::vector<Tri> tris;std::vector<Vtx> weld;std::vector<std::vector<uint8_t>> mv(m.nm),ml(m.nm);std::vector<std::vector<int>> localWeld(m.nm);
 bool fits=false;
 for(int attempt=0;attempt<20&&!fits;attempt++){
  tris.clear();weld.clear();std::map<std::tuple<long long,long long,long long>,int> index;
  for(int mi=0;mi<m.nm;mi++){auto&M=m.mesh[mi];mv[mi].assign(in+m.vs+size_t(M.v0)*48,in+m.vs+size_t(M.v0+M.vc)*48);ml[mi].assign(in+m.ls+size_t(M.v0)*4,in+m.ls+size_t(M.v0+M.vc)*4);localWeld[mi].assign(M.vc,-1);
   for(uint32_t i=0;i<M.vc;i++){const uint8_t*v=&mv[mi][size_t(i)*48];float x=F32(v),y=F32(v+4),z=F32(v+8);if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return false;
    auto it=index.emplace(std::make_tuple(llround(x*1e4),llround(y*1e4),llround(z*1e4)),(int)weld.size());if(it.second)weld.push_back({x,y,z});localWeld[mi][i]=it.first->second;}
   for(uint32_t t=0;t<M.tc;t++){Tri T;T.rec=M.t0+t;T.mesh=mi;const uint8_t*r=in+m.ts+size_t(T.rec)*76;for(int k=0;k<3;k++){uint32_t id=U16(r+64+k*2);if(id>=M.vc)return false;T.c[k].local=id;T.c[k].weld=localWeld[mi][id];memcpy(T.c[k].col,r+52+k*4,4);}tris.push_back(T);}}
  auto ekey=[](int a,int b){return a<b?(uint64_t(a)<<32)|uint32_t(b):(uint64_t(b)<<32)|uint32_t(a);};
  std::vector<double> offs;auto offsetOf=[&](int w){while(offs.size()<weld.size()){auto&v=weld[offs.size()];offs.push_back(field.Fixed(v.x,v.y,v.z));}return offs[w];};
  struct Err{double road=0,bank=0;};std::unordered_map<uint64_t,Err> err; // how far the smooth surface leaves the straight edge
  auto edgeError=[&](int a,int b){auto it=err.emplace(ekey(a,b),Err());if(!it.second)return it.first->second;const Vtx A=weld[std::min(a,b)],B=weld[std::max(a,b)];double len=std::hypot(B.x-A.x,B.z-A.z);if(len<1.0||len>400)return Err();
   const auto da=field.Split(A.x,A.y,A.z),db=field.Split(B.x,B.y,B.z);Err e;int k=std::max(2,(int)std::ceil(len/0.5));for(int i=1;i<k;i++){double s=double(i)/k;const auto o=field.Split(A.x+(B.x-A.x)*s,A.y+(B.y-A.y)*s,A.z+(B.z-A.z)*s);e.road=std::max(e.road,std::fabs(o.road-da.road*(1-s)-db.road*s));e.bank=std::max(e.bank,std::fabs(o.bank-da.bank*(1-s)-db.bank*s));}
   return err[ekey(a,b)]=e;};
  auto longest=[&](const Tri&T){int best=0;double bl=-1;uint64_t bk=0;for(int k=0;k<3;k++){auto&A=weld[T.c[k].weld],&B=weld[T.c[(k+1)%3].weld];double l=(B.x-A.x)*(B.x-A.x)+(B.y-A.y)*(B.y-A.y)+(B.z-A.z)*(B.z-A.z);uint64_t key=ekey(T.c[k].weld,T.c[(k+1)%3].weld);if(l>bl||(l==bl&&key<bk)){bl=l;bk=key;best=k;}}return best;};
  std::unordered_map<uint64_t,int> mid;std::map<std::tuple<int,uint32_t,uint32_t>,uint32_t> midLocal;
  fits=true;
  for(int round=0;round<8;round++){
   std::unordered_map<uint64_t,char> mark;
   {std::unordered_map<uint64_t,Err> need;for(auto&T:tris)for(int k=0;k<3;k++){Err&v=need[ekey(T.c[k].weld,T.c[(k+1)%3].weld)];v.road=std::max(v.road,tol[T.mesh]);v.bank=std::max(v.bank,bankTol[T.mesh]);}
    for(auto&e:need){const Err o=edgeError(int(e.first>>32),int(uint32_t(e.first)));if(o.road>e.second.road||o.bank>e.second.bank)mark[e.first]=1;}}
   if(mark.empty())break;
   for(bool again=true;again;){again=false;for(auto&T:tris){bool any=false;for(int k=0;k<3;k++)any=any||mark.count(ekey(T.c[k].weld,T.c[(k+1)%3].weld));if(!any)continue;int l=longest(T);if(mark.emplace(ekey(T.c[l].weld,T.c[(l+1)%3].weld),1).second)again=true;}}
   auto middle=[&](const Tri&T,const Corner&a,const Corner&b){Corner c;auto it=mid.emplace(ekey(a.weld,b.weld),(int)weld.size());if(it.second){Vtx A=weld[a.weld],B=weld[b.weld];weld.push_back({(double)(float)((A.x+B.x)/2),(double)(float)((A.y+B.y)/2),(double)(float)((A.z+B.z)/2)});}
    c.weld=it.first->second;for(int k=0;k<4;k++)c.col[k]=(uint8_t)((a.col[k]+b.col[k]+1)/2);
    const uint32_t lo=std::min(a.local,b.local),hi=std::max(a.local,b.local);auto&vv=mv[T.mesh];auto&ll=ml[T.mesh];auto jt=midLocal.emplace(std::make_tuple(T.mesh,lo,hi),uint32_t(vv.size()/48));
    if(jt.second){uint8_t o[48];const uint8_t*va=&vv[size_t(lo)*48],*vb=&vv[size_t(hi)*48];memcpy(o,va,48);const Vtx&p=weld[c.weld];PutF32(o,(float)p.x);PutF32(o+4,(float)p.y);PutF32(o+8,(float)p.z);
     double q[3],l=0;for(int k=0;k<3;k++){q[k]=F32(va+12+k*4)+F32(vb+12+k*4);l+=q[k]*q[k];}l=std::sqrt(l);if(l>1e-9)for(int k=0;k<3;k++)PutF32(o+12+k*4,(float)(q[k]/l));
     for(int k=24;k<32;k++)o[k]=(uint8_t)((va[k]+vb[k]+1)/2);for(int k=32;k<48;k+=4)PutF32(o+k,(F32(va+k)+F32(vb+k))/2);
     int32_t la,lb;memcpy(&la,&ll[size_t(lo)*4],4);memcpy(&lb,&ll[size_t(hi)*4],4);int32_t lv=(int32_t)((int64_t(la)+lb)/2);vv.insert(vv.end(),o,o+48);ll.insert(ll.end(),(uint8_t*)&lv,(uint8_t*)&lv+4);localWeld[T.mesh].push_back(c.weld);}
    c.local=jt.first->second;return c;};
   std::vector<Tri> next;next.reserve(tris.size()*2);
   for(auto&T:tris){int l=longest(T);if(!mark.count(ekey(T.c[l].weld,T.c[(l+1)%3].weld))){next.push_back(T);continue;}
    const Corner A=T.c[l],B=T.c[(l+1)%3],C=T.c[(l+2)%3],M=middle(T,A,B);
    auto half=[&](const Corner&p,const Corner&q,const Corner&o){Tri U=T;if(mark.count(ekey(p.weld,q.weld))){const Corner h=middle(T,p,q);U.c[0]=p;U.c[1]=h;U.c[2]=o;next.push_back(U);U.c[0]=h;U.c[1]=q;U.c[2]=o;next.push_back(U);}else{U.c[0]=p;U.c[1]=q;U.c[2]=o;next.push_back(U);}};
    half(B,C,M);half(C,A,M);}
   tris.swap(next);
   if(tris.size()>opt.maxTriangles*2)break;}
  // Points along an edge go with the square root of its tolerance: aim for the size that fits instead of creeping up to it
  // (half as boldly for the road, whose curves are worth the extra tries).
  auto looser=[](double over){return std::max(1.3,std::min(6.0,over*over*1.1));};
  for(int mi=0;mi<m.nm;mi++)if(mv[mi].size()/48>=1995){fits=false;const double by=looser(double(mv[mi].size()/48-m.mesh[mi].vc)/std::max(100.0,1995.0-m.mesh[mi].vc));if(bankTol[mi]<opt.bankGiveUp){bankTol[mi]*=by;continue;}tol[mi]*=std::max(1.2,std::sqrt(by));if(tol[mi]>opt.tolerance*200)return false;}
  if(tris.size()>opt.maxTriangles){fits=false;const double by=looser(double(tris.size()-m.nt)/std::max(1000.0,double(opt.maxTriangles)-m.nt));bool banks=false;for(auto&t:bankTol)if(t<opt.bankGiveUp){t*=by;banks=true;}if(!banks)for(auto&t:tol)t*=std::max(1.2,std::sqrt(by));}
  if(!fits)continue;
  // Move every vertex; copies of one position move alike.
  for(int mi=0;mi<m.nm;mi++)for(size_t i=0;i<localWeld[mi].size();i++){double d=offsetOf(localWeld[mi][i]);if(d==0)continue;uint8_t*v=&mv[mi][i*48];PutF32(v+4,(float)(weld[localWeld[mi][i]].y+d));sst.movedVertices++;sst.maxOffset=std::max(sst.maxOffset,std::fabs(d));}
  if(surface){ // moved triangles, and the still ones close by (a baked shadow can lie across both)
   surface->Clear();std::vector<char> any(tris.size(),0);std::unordered_map<uint64_t,char> close;auto cell=[](double v){return (long long)std::floor(v/8);};auto key=[](long long x,long long z){return (uint64_t(x)<<32)^uint64_t(uint32_t(z));};
   auto cells=[&](const Tri&T,int grow,auto visit){double x0=1e30,x1=-1e30,z0=1e30,z1=-1e30;for(auto&c:T.c){auto&p=weld[c.weld];x0=std::min(x0,p.x);x1=std::max(x1,p.x);z0=std::min(z0,p.z);z1=std::max(z1,p.z);}if(x1-x0>400||z1-z0>400)return;for(long long x=cell(x0)-grow;x<=cell(x1)+grow;x++)for(long long z=cell(z0)-grow;z<=cell(z1)+grow;z++)visit(key(x,z));};
   for(size_t i=0;i<tris.size();i++){for(auto&c:tris[i].c)if(offsetOf(c.weld)!=0)any[i]=1;if(any[i])cells(tris[i],1,[&](uint64_t k){close[k]=1;});}
   for(size_t i=0;i<tris.size();i++){bool in=any[i];if(!in)cells(tris[i],0,[&](uint64_t k){in=in||close.count(k);});if(!in)continue;Surface::Tri q;for(int k=0;k<3;k++){const Vtx&p=weld[tris[i].c[k].weld];const double d=offsetOf(tris[i].c[k].weld);q.x[k]=(float)p.x;q.y[k]=(float)p.y;q.z[k]=(float)p.z;q.d[k]=d==0?0:(float)((double)(float)(p.y+d)-p.y);}surface->Add(q);}}}
 if(!fits||!sst.movedVertices)return false;
 std::vector<uint8_t> headers(in+m.ms,in+m.ss),t,v,l;std::vector<std::vector<int>> of(m.nm);for(size_t i=0;i<tris.size();i++)of[tris[i].mesh].push_back((int)i);
 for(int mi=0;mi<m.nm;mi++){uint8_t*h=&headers[size_t(mi)*288];PutU32(h+12,(uint32_t)v.size());PutU32(h+16,uint32_t(mv[mi].size()/48));PutU32(h+36,(uint32_t)t.size());PutU32(h+40,(uint32_t)of[mi].size());PutU32(h+52,(uint32_t)l.size());PutU32(h+256,0);
  sst.addedVertices+=int(mv[mi].size()/48-m.mesh[mi].vc);sst.coarseMeshes+=tol[mi]>opt.tolerance*1.01;
  for(int i:of[mi]){const Tri&T=tris[i];uint8_t o[76];memcpy(o,in+m.ts+size_t(T.rec)*76,76);for(int k=0;k<3;k++){PutU16(o+64+k*2,(uint16_t)T.c[k].local);memcpy(o+52+k*4,T.c[k].col,4);}t.insert(t.end(),o,o+76);}
  v.insert(v.end(),mv[mi].begin(),mv[mi].end());l.insert(l.end(),ml[mi].begin(),ml[mi].end());}
 const size_t shift=t.size()+v.size()+l.size()-(size_t(m.nt)*76+size_t(m.nv)*52);out.clear();out.reserve(n+shift);out.insert(out.end(),in,in+48);out.insert(out.end(),headers.begin(),headers.end());out.insert(out.end(),in+m.ss,in+m.ts);
 out.insert(out.end(),t.begin(),t.end());out.insert(out.end(),v.begin(),v.end());out.insert(out.end(),l.begin(),l.end());out.insert(out.end(),in+m.end,in+n);
 PutU32(&out[8],U32(in+8)+uint32_t(shift));PutU32(&out[12],U32(in+12)+uint32_t(shift));PutU32(&out[20],uint32_t(v.size()/48));PutU32(&out[32],uint32_t(t.size()/76));
 sst.trianglesBefore=(int)m.nt;sst.trianglesAfter=int(t.size()/76);if(stats)*stats=sst;return true;}

// A stage's baked tree shadows lie 1 cm above the ground facets, cut along
// them. `Drape` cuts them again along the moved ground's facets and moves them
// with it, so they keep that distance. Vertices are grouped by owner
// (`counts` per owner, texture field 0 of a triangle = owner), as the light
// zones need them. False (nothing changed) when nothing moves or it won't fit.
inline bool DrapeWithin(double slack,const Surface&s,std::vector<uint8_t>&verts,std::vector<uint8_t>&tris,std::vector<int32_t>&levels,std::vector<int>&counts,size_t limit=1990){
 using namespace detail;const size_t nv=verts.size()/48,nt=tris.size()/76;if(levels.size()!=nv)return false;
 struct P{double w[3];};std::vector<std::vector<int>> byOwner(counts.size());
 for(size_t t=0;t<nt;t++){int32_t o;memcpy(&o,&tris[t*76+4],4);if(o<0||size_t(o)>=counts.size())return false;for(int k=0;k<3;k++)if(U16(&tris[t*76+64+k*2])>=nv)return false;byOwner[o].push_back((int)t);}
 std::vector<uint8_t> ov,ot;std::vector<int32_t> ol;std::vector<int> oc(counts.size(),0);bool any=false;
 for(size_t o=0;o<counts.size();o++){const size_t first=ov.size()/48;std::unordered_map<int,uint16_t> kept;
  for(int t:byOwner[o]){const uint8_t*r=&tris[size_t(t)*76];const uint8_t*v[3];int id[3];double x[3],y[3],z[3];for(int k=0;k<3;k++){id[k]=U16(r+64+k*2);v[k]=&verts[size_t(id[k])*48];x[k]=F32(v[k]);y[k]=F32(v[k]+4);z[k]=F32(v[k]+8);}
   const double det=(x[1]-x[0])*(z[2]-z[0])-(z[1]-z[0])*(x[2]-x[0]);
   auto near=s.Near(std::min({x[0],x[1],x[2]}),std::min({z[0],z[1],z[2]}),std::max({x[0],x[1],x[2]}),std::max({z[0],z[1],z[2]}));
   struct Piece{std::vector<P> p;std::vector<double> d;};std::vector<Piece> pieces;double covered=0;
   if(std::fabs(det)>1e-9)for(int i:near){const Surface::Tri&g=s.At(i);const double gd=(double(g.x[1])-g.x[0])*(double(g.z[2])-g.z[0])-(double(g.z[1])-g.z[0])*(double(g.x[2])-g.x[0]);if(std::fabs(gd)<1e-9)continue;
    std::vector<P> poly{{{1,0,0}},{{0,1,0}},{{0,0,1}}};auto X=[&](const P&p){return p.w[0]*x[0]+p.w[1]*x[1]+p.w[2]*x[2];};auto Z=[&](const P&p){return p.w[0]*z[0]+p.w[1]*z[1]+p.w[2]*z[2];};
    for(int k=0;k<3&&poly.size()>=3;k++){const int k1=(k+1)%3;auto side=[&](const P&p){return ((double(g.x[k1])-g.x[k])*(Z(p)-g.z[k])-(double(g.z[k1])-g.z[k])*(X(p)-g.x[k]))/gd;};std::vector<P> q;
     for(size_t j=0;j<poly.size();j++){const P&a=poly[j],&b=poly[(j+1)%poly.size()];double sa=side(a),sb=side(b);if(sa>=0)q.push_back(a);if((sa>=0)!=(sb>=0)){double u=sa/(sa-sb);P m;for(int c=0;c<3;c++)m.w[c]=a.w[c]+(b.w[c]-a.w[c])*u;q.push_back(m);}}
     poly.swap(q);}
    if(poly.size()<3)continue;double area=0;for(size_t j=1;j+1<poly.size();j++)area+=std::fabs((poly[j].w[1]-poly[0].w[1])*(poly[j+1].w[2]-poly[0].w[2])-(poly[j].w[2]-poly[0].w[2])*(poly[j+1].w[1]-poly[0].w[1]));if(area<1e-6)continue;
    Piece pc;bool level=true;for(auto&p:poly){double px=X(p),pz=Z(p),w=((double(g.x[1])-g.x[0])*(pz-g.z[0])-(double(g.z[1])-g.z[0])*(px-g.x[0]))/gd,u=((double(g.x[2])-g.x[1])*(pz-g.z[1])-(double(g.z[2])-g.z[1])*(px-g.x[1]))/gd,q=1-u-w;
     double ground=u*g.y[0]+q*g.y[1]+w*g.y[2],h=p.w[0]*y[0]+p.w[1]*y[1]+p.w[2]*y[2];level=level&&std::fabs(ground-h)<0.5;pc.d.push_back(u*g.d[0]+q*g.d[1]+w*g.d[2]);}
    if(!level)continue;pc.p=poly;covered+=area;pieces.push_back(pc);}
   // Whole when the ground under it moved evenly (within `slack`); so most shadows need no cut.
   if(!pieces.empty()&&covered>=0.98){double c[3];for(int k=0;k<3;k++)c[k]=s.Fixed(x[k],y[k],z[k]);double off=0;for(auto&pc:pieces)for(size_t j=0;j<pc.p.size();j++)off=std::max(off,std::fabs(pc.d[j]-pc.p[j].w[0]*c[0]-pc.p[j].w[1]*c[1]-pc.p[j].w[2]*c[2]));if(off<=slack)pieces.clear();}
   if(pieces.empty()||covered<0.98){ // off the moved ground (or partly): move the corners only
    uint8_t rec[76];memcpy(rec,r,76);for(int k=0;k<3;k++){auto it=kept.find(id[k]);if(it==kept.end()){uint8_t c[48];memcpy(c,v[k],48);const double d=s.Fixed(x[k],y[k],z[k]);if(d!=0){any=true;PutF32(c+4,(float)(y[k]+d));}it=kept.emplace(id[k],(uint16_t)(ov.size()/48)).first;ov.insert(ov.end(),c,c+48);ol.push_back(levels[id[k]]);}PutU16(rec+64+k*2,it->second);}
    ot.insert(ot.end(),rec,rec+76);continue;}
   any=true;std::map<std::tuple<long,long,long>,uint16_t> cut;std::map<uint16_t,std::array<uint8_t,4>> colour;for(auto&pc:pieces){std::vector<uint16_t> ids;std::vector<std::array<uint8_t,4>> col;for(size_t j=0;j<pc.p.size();j++){const P&p=pc.p[j];
      auto at=cut.emplace(std::make_tuple(std::lround(p.w[0]*1e5),std::lround(p.w[1]*1e5),std::lround(pc.d[j]*1e4)),0);if(!at.second){ids.push_back(at.first->second);col.push_back(colour[at.first->second]);continue;}
      uint8_t c[48];memcpy(c,v[0],48);for(int b=0;b<48;b+=4)if(b<24||b>=32)PutF32(c+b,(float)(p.w[0]*F32(v[0]+b)+p.w[1]*F32(v[1]+b)+p.w[2]*F32(v[2]+b)));PutF32(c+4,(float)(p.w[0]*y[0]+p.w[1]*y[1]+p.w[2]*y[2]+pc.d[j]));
      auto mix=[&](double a,double b,double q){return std::max(0.0,std::min(255.0,p.w[0]*a+p.w[1]*b+p.w[2]*q));};for(int b=24;b<32;b++)c[b]=(uint8_t)std::lround(mix(v[0][b],v[1][b],v[2][b]));std::array<uint8_t,4> k4;for(int b=0;b<4;b++)k4[b]=(uint8_t)std::lround(mix(r[52+b],r[56+b],r[60+b]));
      at.first->second=(uint16_t)(ov.size()/48);colour[at.first->second]=k4;ids.push_back(at.first->second);col.push_back(k4);ov.insert(ov.end(),c,c+48);ol.push_back((int32_t)std::llround(p.w[0]*levels[id[0]]+p.w[1]*levels[id[1]]+p.w[2]*levels[id[2]]));}
     for(size_t j=1;j+1<ids.size();j++){uint8_t rec[76];memcpy(rec,r,76);const size_t c[3]={0,j,j+1};for(int k=0;k<3;k++){PutU16(rec+64+k*2,ids[c[k]]);memcpy(rec+52+k*4,col[c[k]].data(),4);}ot.insert(ot.end(),rec,rec+76);}}
   if(ov.size()/48>limit)return false;}
  oc[o]=int(ov.size()/48-first);}
 if(!any||ov.size()/48>limit)return false;verts.swap(ov);tris.swap(ot);levels.swap(ol);counts.swap(oc);return true;}
// As fine as the vertex limit of a mesh allows (the shadows lie 1 cm above the ground).
inline bool Drape(const Surface&s,std::vector<uint8_t>&verts,std::vector<uint8_t>&tris,std::vector<int32_t>&levels,std::vector<int>&counts,size_t limit=1990){
 for(double slack:{0.001,0.003,0.006,0.012,0.03,1.0})if(DrapeWithin(slack,s,verts,tris,levels,counts,limit))return true;
 return false;}
}
#endif
