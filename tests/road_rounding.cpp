// Generic road corner rounding (game/RoadRounding.h) on a synthetic stage
// render model: a 90-degree road bend of long straight segments with ground
// on both sides, split across two meshes. No game data.
#include "RoadRounding.h"
#include "road_plan_metrics.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include <string>
#include <array>
#include <algorithm>
#include <regex>
#include <cstdlib>
#include <new>

// Count actual heap requests in Apply without a machine-dependent time limit.
static bool measuring;
static size_t allocations;
void* operator new(size_t size)
{
    if (void* p = std::malloc(size ? size : 1)) {
        if (measuring) ++allocations;
        return p;
    }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
static const double M_PI_=3.14159265358979323846;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
using u8=std::uint8_t;
static void put32(std::vector<u8>&b,size_t o,uint32_t v){memcpy(&b[o],&v,4);}
static void putf(std::vector<u8>&b,size_t o,float v){memcpy(&b[o],&v,4);}
static uint32_t get32(const std::vector<u8>&b,size_t o){uint32_t v;memcpy(&v,&b[o],4);return v;}
static float getf(const std::vector<u8>&b,size_t o){float v;memcpy(&v,&b[o],4);return v;}
static double g_bank=0; // slope of the ground beside the 8 m wide road (radius 36..44)
static double ground(double x,double z){return 0.05*x+0.02*z+1+g_bank*std::max(0.0,std::fabs(std::hypot(x,z)-40)-4);} // sloped plane, optional banks

struct Mesh{std::vector<float> v;std::vector<int> t;std::vector<int> tex;};
// Road centreline: 7 points on a quarter circle of radius 40 (15-degree turns).
// shoulder > 0: a shoulder strip ("Gr_G1a", texture 2) of that width between
// road and grass on both sides, so the corridor has two boundaries per side.
// lanes: the road is two columns of the same texture with a centre row.
static std::vector<u8> Build(const char*roadName,int meshes=2,double shoulder=0,bool lanes=false){
 const int N=7;const double R=40,half=4,verge=8;std::vector<double> cx,cz;
 for(int i=0;i<N;i++){double a=i*(M_PI_/2)/(N-1);cx.push_back(R*std::cos(a));cz.push_back(R*std::sin(a));}
 // Cross-section rows: ground-left, road-left, road-right, ground-right.
 std::vector<std::vector<std::pair<double,double>>> rows;
 for(int i=0;i<N;i++){double a=i*(M_PI_/2)/(N-1),nx=std::cos(a),nz=std::sin(a);std::vector<std::pair<double,double>> r;
  std::vector<double> offs=shoulder>0?std::vector<double>{-half-shoulder-verge,-half-shoulder,-half,half,half+shoulder,half+shoulder+verge}:std::vector<double>{-half-verge,-half,half,half+verge};
  if(lanes)offs.insert(offs.begin()+offs.size()/2,0.0);
  for(double off:offs)r.push_back({cx[i]+nx*off,cz[i]+nz*off});rows.push_back(r);}
 const int cols=(shoulder>0?5:3)+(lanes?1:0),roadCol=lanes?-1:cols/2;
 auto isRoad=[&](int c){return lanes?(c==cols/2-1||c==cols/2):c==roadCol;};
 auto isShoulder=[&](int c){return shoulder>0&&!isRoad(c)&&c>0&&c<cols-1;};
 Mesh m[2];
 auto vid=[&](Mesh&me,int i,int c){double x=rows[i][c].first,z=rows[i][c].second;
  for(size_t k=0;k<me.v.size()/3;k++)if(me.v[k*3]==(float)x&&me.v[k*3+2]==(float)z)return (int)k;
  me.v.push_back((float)x);me.v.push_back((float)ground(x,z));me.v.push_back((float)z);return (int)me.v.size()/3-1;};
 for(int i=0;i+1<N;i++)for(int c=0;c<cols;c++){
  Mesh&me=m[(meshes==2&&!isRoad(c))?1:0];int tex=isRoad(c)?0:isShoulder(c)?2:1;
  int a=vid(me,i,c),b=vid(me,i,c+1),d=vid(me,i+1,c),e=vid(me,i+1,c+1);
  // consistent winding for every quad
  me.t.insert(me.t.end(),{a,d,b});me.tex.push_back(tex);me.t.insert(me.t.end(),{b,d,e});me.tex.push_back(tex);}
 int nm=meshes;uint32_t nv=0,nt=0;for(int i=0;i<nm;i++){nv+=m[i].v.size()/3;nt+=m[i].t.size()/3;}
 const int ns=1;size_t ms=48,ss=ms+nm*288,ts=ss+ns*136,vs=ts+nt*76,ls=vs+nv*48,end=ls+nv*4;
 std::vector<u8> b(end+3*260+260,0);memcpy(&b[0],"PP_F",4);
 put32(b,8,(uint32_t)end);put32(b,12,(uint32_t)(end+260));put32(b,20,nv);put32(b,32,nt);
 b[26]=(u8)nm;b[30]=(u8)ns;
 const char*names[3]={roadName,"Gr_1a","Gr_G1a"};for(int i=0;i<(shoulder>0?3:2);i++)strcpy((char*)&b[end+260+i*260],names[i]);
 uint32_t vo=0,to=0;
 for(int i=0;i<nm;i++){size_t h=ms+i*288;uint32_t vc=m[i].v.size()/3,tc=m[i].t.size()/3;
  put32(b,h+12,vo*48);put32(b,h+16,vc);put32(b,h+36,to*76);put32(b,h+40,tc);put32(b,h+52,vo*4);
  for(uint32_t k=0;k<vc;k++){size_t o=vs+(vo+k)*48;putf(b,o,m[i].v[k*3]);putf(b,o+4,m[i].v[k*3+1]);putf(b,o+8,m[i].v[k*3+2]);putf(b,o+16,1);
   b[o+24]=200;b[o+25]=(u8)(k*7);b[o+26]=10;b[o+27]=255;putf(b,o+32,m[i].v[k*3]*.1f);putf(b,o+36,m[i].v[k*3+2]*.1f);put32(b,ls+(vo+k)*4,100+k);}
  for(uint32_t k=0;k<tc;k++){size_t o=ts+(to+k)*76;put32(b,o+4,m[i].tex[k]);for(int c=0;c<3;c++){b[o+52+c*4]=(u8)(m[i].t[k*3+c]*5);b[o+53+c*4]=255;b[o+54+c*4]=(u8)(10+m[i].t[k*3+c]);b[o+55+c*4]=255;
   uint16_t id=(uint16_t)m[i].t[k*3+c];memcpy(&b[o+64+c*2],&id,2);}}
  vo+=vc;to+=tc;}
 return b;
}

struct Parsed{std::vector<std::array<double,3>> pos;std::vector<std::array<int,3>> tri;std::vector<int> tex;bool ok=true;};
static Parsed Parse(const std::vector<u8>&b){
 Parsed p;int nm=b[26]|(b[27]<<8),ns=b[30]|(b[31]<<8);uint32_t nv=get32(b,20),nt=get32(b,32);
 size_t ms=48,ss=ms+nm*288,ts=ss+ns*136,vs=ts+nt*76,ls=vs+nv*48,end=ls+nv*4;if(get32(b,8)!=end){p.ok=false;return p;}
 uint32_t vt=0,tt=0;
 for(int i=0;i<nm;i++){size_t h=ms+i*288;uint32_t vo=get32(b,h+12),vc=get32(b,h+16),to=get32(b,h+36),tc=get32(b,h+40),lo=get32(b,h+52);
  if(vo!=vt*48||to!=tt*76||lo!=vt*4){p.ok=false;return p;}
  size_t base=p.pos.size();for(uint32_t k=0;k<vc;k++){size_t o=vs+vo+k*48;p.pos.push_back({getf(b,o),getf(b,o+4),getf(b,o+8)});}
  for(uint32_t k=0;k<tc;k++){size_t o=ts+to+k*76;uint16_t id[3];memcpy(id,&b[o+64],6);for(int c=0;c<3;c++)if(id[c]>=vc)p.ok=false;
   p.tri.push_back({int(base+id[0]),int(base+id[1]),int(base+id[2])});p.tex.push_back((int)get32(b,o+4));}
  vt+=vc;tt+=tc;}
 if(vt!=nv||tt!=nt)p.ok=false;return p;
}
static double Area(const Parsed&p,int t){auto&a=p.pos[p.tri[t][0]];auto&b=p.pos[p.tri[t][1]];auto&c=p.pos[p.tri[t][2]];
 return (b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0]);}
using Key=std::tuple<long,long,long>;
static Key K(const std::array<double,3>&v){return Key(std::lround(v[0]*1e4),std::lround(v[1]*1e4),std::lround(v[2]*1e4));}
static std::map<std::pair<Key,Key>,std::vector<int>> Edges(const Parsed&p){
 std::map<std::pair<Key,Key>,std::vector<int>> e;
 for(size_t t=0;t<p.tri.size();t++)for(int c=0;c<3;c++){Key a=K(p.pos[p.tri[t][c]]),b=K(p.pos[p.tri[t][(c+1)%3]]);if(b<a)std::swap(a,b);e[{a,b}].push_back((int)t);}
 return e;}
static int OpenEdges(const Parsed&p){int n=0;for(auto&e:Edges(p))n+=e.second.size()==1;return n;}
// Largest turn (degrees) along the boundary between textures ta and tb
// (default: the road outline, road texture 0 against anything else).
static double MaxOutlineTurn(const Parsed&p,int ta=0,int tb=-1){
 std::map<Key,std::vector<Key>> adj;std::map<Key,std::array<double,3>> at;
 for(auto&e:Edges(p)){if(e.second.size()!=2)continue;int x=p.tex[e.second[0]],y=p.tex[e.second[1]];
  if(tb<0){if((x==ta)==(y==ta))continue;}else if(!((x==ta&&y==tb)||(x==tb&&y==ta)))continue;adj[e.first.first].push_back(e.first.second);adj[e.first.second].push_back(e.first.first);}
 for(auto&v:p.pos)at[K(v)]=v;double worst=0;
 for(auto&a:adj){if(a.second.size()!=2)continue;auto&q=at[a.first];auto&p0=at[a.second[0]];auto&p2=at[a.second[1]];
  double ax=q[0]-p0[0],az=q[2]-p0[2],bx=p2[0]-q[0],bz=p2[2]-q[2];double c=(ax*bx+az*bz)/(std::hypot(ax,az)*std::hypot(bx,bz));
  worst=std::max(worst,std::acos(std::max(-1.0,std::min(1.0,c)))*180/M_PI_);}
 return worst;}
// The visible road (texture 0) against the original one, in plan.
static RoadPlan::Metrics Plan(const Parsed&a,const Parsed&b){
 auto road=[](const Parsed&p){std::vector<RoadPlan::Tri> t;for(size_t i=0;i<p.tri.size();i++)if(p.tex[i]==0)t.push_back({{p.pos[p.tri[i][0]],p.pos[p.tri[i][1]],p.pos[p.tri[i][2]]}});return t;};
 auto line=[](const Parsed&p){std::map<Key,std::array<double,3>> at;for(auto&v:p.pos)at[K(v)]=v;std::vector<RoadPlan::Seg> s;
  for(auto&e:Edges(p)){int r=0,g=0;for(int t:e.second)(p.tex[t]==0?r:g)++;if(r==1&&g)s.push_back({at[e.first.first],at[e.first.second]});}return s;};
 return RoadPlan::Compare(road(a),road(b),line(a),line(b));}

int main(){
 // Never wider than the real road: the outside of the bend is cut inside the
 // original corners, for every variation; the narrowing stays bounded.
 for(int meshes:{1,2})for(double shoulder:{0.0,2.0})for(bool lanes:{false,true})for(int var:{0,60,100})for(const char*stage:{"fra03","gre01","ken05"}){
  if(shoulder>0&&lanes)continue;
  std::vector<u8> in=Build(stage[0]=='f'?"T_1a":stage[0]=='g'?"G1_1a":"Rd_1a",meshes,shoulder,lanes),out;RoadRounding::Stats st;RoadRounding::Options o;o.variation=var;
  CHECK(RoadRounding::Apply(in.data(),in.size(),stage,out,&st,o));Parsed a=Parse(in),b=Parse(out);CHECK(a.ok&&b.ok);
  RoadPlan::Metrics m=Plan(a,b);
  CHECK(RoadPlan::Quantile(m.over,1)<=0.002&&m.overArea<0.02);
  const double cap=std::min(o.maxNarrow,o.maxNarrowShare*8.0)+0.08*var/100.0;
  CHECK(RoadPlan::Quantile(m.under,1)<=cap+1e-3&&m.lostArea>0&&m.lostArea<0.08*m.roadArea);
  CHECK(st.cutCorners==5&&st.maxCut>0.05&&st.maxCut<=cap+1e-3); // the five bends of the outside edge
  CHECK(MaxOutlineTurn(b,0,shoulder>0?2:1)<MaxOutlineTurn(a,0,shoulder>0?2:1)*0.5);CHECK(OpenEdges(a)==OpenEdges(b));
 }
 for(int meshes:{1,2}){
  std::vector<u8> in=Build("T_1a",meshes),out;RoadRounding::Stats st;
  CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",out,&st));
  Parsed a=Parse(in),b=Parse(out);CHECK(a.ok&&b.ok);
  CHECK(st.outlineEdges==12&&st.roundedEdges>0&&st.addedVertices>0&&b.tri.size()>a.tri.size());
  // Original vertices and lights of every mesh stay byte-identical, in place.
  int nm=in[26];uint32_t nvIn=get32(in,20),ntIn=get32(in,32),nvOut=get32(out,20),ntOut=get32(out,32);
  size_t vsIn=48+nm*288+136+ntIn*76,vsOut=48+nm*288+136+ntOut*76;
  for(int i=0;i<nm;i++){size_t h=48+i*288;uint32_t vc=get32(in,h+16);
   CHECK(!memcmp(&in[vsIn+get32(in,h+12)],&out[vsOut+get32(out,h+12)],vc*48));
   CHECK(!memcmp(&in[vsIn+nvIn*48+get32(in,h+52)],&out[vsOut+nvOut*48+get32(out,h+52)],vc*4));}
  // Texture/name tail is carried over and its offset moved with the geometry.
  CHECK(!strcmp((char*)&out[get32(out,12)],"T_1a")&&!strcmp((char*)&out[get32(out,12)+260],"Gr_1a"));
  // No triangle flips or collapses in plan; textures only from the source set.
  const double sign=Area(a,0)>0?1:-1;for(size_t t=0;t<a.tri.size();t++)CHECK(Area(a,(int)t)*sign>1e-6);
  for(size_t t=0;t<b.tri.size();t++){CHECK(Area(b,(int)t)*sign>1e-6);CHECK(b.tex[t]==0||b.tex[t]==1);}
  // Stitched: no new open edges (a T-junction crack would add some).
  CHECK(OpenEdges(b)==OpenEdges(a));
  // Every vertex lies on the original sloped ground: nothing floats or sinks.
  for(auto&v:b.pos)CHECK(std::fabs(v[1]-ground(v[0],v[2]))<2e-3);
  // Corners are visibly rounder: the outline turns much less at each vertex.
  double before=MaxOutlineTurn(a),after=MaxOutlineTurn(b);
  CHECK(before>14&&after<before*0.5);
  CHECK(st.maxOffset>0.05&&st.maxOffset<10.5*0.25);
  // Deterministic.
  std::vector<u8> again;CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",again)&&again==out);
 }
 // Corridor: road, shoulder strips and grass. Every boundary (road/shoulder and
 // shoulder/grass) is rounded with the same points on both sides, with and
 // without natural variation; the cover of the ground stays exact.
 for(int meshes:{1,2})for(int var:{0,60}){
  std::vector<u8> in=Build("T_1a",meshes,2.0),out;RoadRounding::Stats st;RoadRounding::Options o;o.variation=var;
  CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",out,&st,o));
  Parsed a=Parse(in),b=Parse(out);CHECK(a.ok&&b.ok);
  CHECK(st.outlineEdges==12&&st.corridorEdges==12&&st.roundedEdges==12&&st.corridorRounded==12);
  const double sign=Area(a,0)>0?1:-1;double absA=0,absB=0;
  for(size_t t=0;t<a.tri.size();t++)absA+=std::fabs(Area(a,(int)t));
  for(size_t t=0;t<b.tri.size();t++){CHECK(Area(b,(int)t)*sign>1e-6);absB+=std::fabs(Area(b,(int)t));CHECK(b.tex[t]>=0&&b.tex[t]<=2);}
  CHECK(std::fabs(absA-absB)<1e-3*absA*1e-3+0.05); // no overlap, no gap
  CHECK(OpenEdges(b)==OpenEdges(a));
  for(auto&v:b.pos)CHECK(std::fabs(v[1]-ground(v[0],v[2]))<2e-3);
  // Both boundaries visibly rounder.
  CHECK(MaxOutlineTurn(b,0,2)<MaxOutlineTurn(a,0,2)*0.5);
  // Wobble adds small kinks of its own on the shoulder/grass edge.
  CHECK(MaxOutlineTurn(a,1,2)>14&&MaxOutlineTurn(b,1,2)<MaxOutlineTurn(a,1,2)*(var?0.6:0.5));
  if(var){CHECK(st.wobbleEdges>0&&st.maxWobble>0.01&&st.maxWobble<=0.3*0.6+1e-9);}
  else CHECK(st.wobbleEdges==0&&st.maxWobble==0);
  std::vector<u8> again;CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",again,nullptr,o)&&again==out);
 }
 // Variation: deterministic per stage id (case-insensitive), different per
 // stage, and not the plain curve; the outline wobbles less than the shoulder.
 {std::vector<u8> in=Build("T_1a",2,2.0),plain,v60,v60b,v60up,other;RoadRounding::Options o;
  CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",plain,nullptr,o));o.variation=60;
  CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",v60,nullptr,o)&&RoadRounding::Apply(in.data(),in.size(),"fra03",v60b,nullptr,o)&&v60==v60b);
  CHECK(RoadRounding::Apply(in.data(),in.size(),"FRA03",v60up,nullptr,o)&&v60up==v60);
  // The attract demo passes the stage path, not the bare id: only the last component counts.
  {std::vector<u8> demo,slash;
   CHECK(RoadRounding::Apply(in.data(),in.size(),".\\Game\\Tracks\\FRANCE\\FRA03",demo,nullptr,o)&&demo==v60);
   CHECK(RoadRounding::Apply(in.data(),in.size(),"Game/Tracks/FRANCE/fra03",slash,nullptr,o)&&slash==v60);}
  CHECK(RoadRounding::Apply(in.data(),in.size(),"fra04",other,nullptr,o)&&other!=v60&&v60!=plain);
  o.variation=0;o.corridorRings=0;RoadRounding::Stats so;std::vector<u8> outline;
  CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",outline,&so,o)&&so.corridorEdges==0&&so.corridorRounded==0&&so.roundedEdges==12);}
 // Strips: cutting split face pairs together never leaves thinner triangles
 // than cutting each face on its own.
 {std::vector<u8> in=Build("T_1a",1,2.0),merged,single;RoadRounding::Options o;RoadRounding::Stats sm;
  CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",merged,&sm,o));o.mergePairs=false;CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",single,nullptr,o));
  // Ledges beside the curve are thin by nature and never merged: average over all triangles.
  auto shape=[](const Parsed&p){double sum=0;for(size_t t=0;t<p.tri.size();t++){double lo=180;for(int c=0;c<3;c++){auto&q=p.pos[p.tri[t][c]];auto&r=p.pos[p.tri[t][(c+1)%3]];auto&w=p.pos[p.tri[t][(c+2)%3]];
   double ax=r[0]-q[0],az=r[2]-q[2],bx=w[0]-q[0],bz=w[2]-q[2];lo=std::min(lo,std::acos(std::max(-1.0,std::min(1.0,(ax*bx+az*bz)/(std::hypot(ax,az)*std::hypot(bx,bz)))))*180/M_PI_);}sum+=lo;}return sum/p.tri.size();};
  CHECK(sm.mergedPairs>0&&shape(Parse(merged))>shape(Parse(single)));}
 // Banks right beside the road (60 percent) do not keep corners sharp, and the
 // ground beside the road stays exactly where it was: only road is re-cut.
 for(int meshes:{1,2})for(int var:{0,60}){g_bank=0.6;std::vector<u8> in=Build("T_1a",meshes),out;RoadRounding::Stats st;RoadRounding::Options o;o.variation=var;
  const bool done=RoadRounding::Apply(in.data(),in.size(),"fra03",out,&st,o);g_bank=0;CHECK(done);Parsed a=Parse(in),b=Parse(out);CHECK(a.ok&&b.ok&&OpenEdges(a)==OpenEdges(b));
  RoadPlan::Metrics m=Plan(a,b);CHECK(RoadPlan::Quantile(m.over,1)<=0.002&&st.cutCorners==5&&st.maxCut>0.2&&MaxOutlineTurn(b,0,1)<MaxOutlineTurn(a,0,1)*0.5);
  auto tri=[](const Parsed&p,int t){std::array<Key,3> k{K(p.pos[p.tri[t][0]]),K(p.pos[p.tri[t][1]]),K(p.pos[p.tri[t][2]])};std::sort(k.begin(),k.end());return k;};std::set<std::array<Key,3>> kept;for(size_t t=0;t<b.tri.size();t++)if(b.tex[t]==1)kept.insert(tri(b,(int)t));
  const double sign=Area(a,0)>0?1:-1;for(size_t t=0;t<b.tri.size();t++)CHECK(Area(b,(int)t)*sign>0);
  for(size_t t=0;t<a.tri.size();t++)if(a.tex[t]==1)CHECK(kept.count(tri(a,(int)t)));
  // The new ground-textured ledges lie on the original road surface.
  int ledge=0;std::set<std::array<Key,3>> old;for(size_t t=0;t<a.tri.size();t++)old.insert(tri(a,(int)t));
  for(size_t t=0;t<b.tri.size();t++)if(b.tex[t]==1&&!old.count(tri(b,(int)t))){ledge++;for(int c=0;c<3;c++){auto&v=b.pos[b.tri[t][c]];CHECK(std::fabs(v[1]-(0.05*v[0]+0.02*v[2]+1))<2e-3);}}
  CHECK(ledge>0&&st.ledges==12);}
 // Interior rows: a two-lane road (one texture) bends its centre row with
 // the outline; no wobble there, cover stays exact; off = centre row straight.
 {std::vector<u8> in=Build("T_1a",2,0,true),out,flat;RoadRounding::Stats st,sf;RoadRounding::Options o;o.variation=60;
  CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",out,&st,o));Parsed a=Parse(in),b=Parse(out);CHECK(a.ok&&b.ok);
  CHECK(st.interiorEdges>=6&&st.interiorRounded>=4&&st.roundedEdges==12);
  const double sign=Area(a,0)>0?1:-1;double absA=0,absB=0;for(size_t t=0;t<a.tri.size();t++)absA+=std::fabs(Area(a,(int)t));
  for(size_t t=0;t<b.tri.size();t++){CHECK(Area(b,(int)t)*sign>1e-6);absB+=std::fabs(Area(b,(int)t));}
  CHECK(std::fabs(absA-absB)<0.05&&OpenEdges(b)==OpenEdges(a));for(auto&v:b.pos)CHECK(std::fabs(v[1]-ground(v[0],v[2]))<2e-3);
  // The centre row: vertices strictly inside the road (not on the outline) that are new lie off the original straight rows.
  int centreNew=0;for(size_t v=a.pos.size();v<b.pos.size();v++){double r=std::hypot(b.pos[v][0],b.pos[v][2]);if(std::fabs(r-40)<1.0)centreNew++;}
  CHECK(centreNew>0);
  o.interiorRows=false;CHECK(RoadRounding::Apply(in.data(),in.size(),"fra03",flat,&sf,o)&&sf.interiorEdges==0&&sf.interiorRounded==0);
  Parsed c=Parse(flat);int centreFlat=0;for(auto&v:c.pos){double r=std::hypot(v[0],v[2]);if(std::fabs(r-40)<1.0)centreFlat++;}CHECK(centreFlat<=7*2);}
 // If no pair is eligible there is nothing to triangulate during the strip
 // pass. The already validated individual faces should not be cut a second time.
 {auto in=Build("T_1a",1,2.0),off=std::vector<u8>{},on=off;
  const size_t ts=48+288+136;
  for(uint32_t t=0;t<get32(in,32);++t) put32(in,ts+size_t(t)*76+20,t); // unique source metadata precludes every pair
  RoadRounding::Options o;RoadRounding::Stats st;
  auto apply=[&](bool merge,std::vector<u8>&out){o.mergePairs=merge;allocations=0;measuring=true;
   const bool done=RoadRounding::Apply(in.data(),in.size(),"fra03",out,&st,o);measuring=false;return done;};
  CHECK(apply(false,off));const size_t withoutPairs=allocations;
  CHECK(apply(true,on)&&st.mergedPairs==0&&st.roundedEdges>0&&on==off);
  CHECK(allocations<=withoutPairs+1); // the optional score array is the only extra allocation
 }
 // Refusals leave the output untouched.
 std::vector<u8> in=Build("T_1a"),out={1,2,3};
 CHECK(!RoadRounding::Apply(in.data(),in.size(),"xyz01",out)&&out.size()==3);          // no road pattern
 CHECK(!RoadRounding::Apply(in.data(),in.size(),nullptr,out)&&out.size()==3);
 std::vector<u8> noRoad=Build("Gr_2a");CHECK(!RoadRounding::Apply(noRoad.data(),noRoad.size(),"fra01",out)&&out.size()==3);
 std::vector<u8> bad=in;bad[0]='X';CHECK(!RoadRounding::Apply(bad.data(),bad.size(),"fra01",out)&&out.size()==3);
 bad=in;bad[24]=1;CHECK(!RoadRounding::Apply(bad.data(),bad.size(),"fra01",out)&&out.size()==3); // nodes: unsupported layout
 bad=in;put32(bad,8,get32(bad,8)+4);CHECK(!RoadRounding::Apply(bad.data(),bad.size(),"fra01",out)&&out.size()==3);
 CHECK(!RoadRounding::Apply(in.data(),40,"fra01",out)&&out.size()==3);
 // Country patterns: road names per country, ground names never.
 CHECK(RoadRounding::RoadPattern("fin01")&&RoadRounding::RoadPattern("ITA-ch")&&!RoadRounding::RoadPattern("cha01")&&!RoadRounding::RoadPattern("fi"));
 // UK: uk01..uk11 and challenge cha08 ("uki-ch"): tarmac (T_, TL_, TLJ_, TJ_,
 // T32T, T_M, G2T_, tc_, tsr_), gravel (G_) and mud road (M_<digit>, M_so)
 // match, and so do the dirt roads of uk01/uk04 (M_Gr4, M_GrT4) and uk06/uk08
 // (Dt_, joints M3_Gr3 and G2M): 9.5 m wide between grass, collision surface
 // 19. The grass verges (Gr_G, Gr_M, tw_) and lakes (Lk_) never do (21-24).
 for(const char*stage:{"uk01","UK11","uki-ch"}){const char*p=RoadRounding::RoadPattern(stage);CHECK(p);
  std::regex rx(p,std::regex::icase);
  for(const char*n:{"T_1a","T_3b","TL_1b","TLJ_1a","TJ_1a","T32T1b","T_M1b","G2T_M1a","g2t_m3a","tc_1c","tsr_1a","TL_slo1a","G_1a","G_1ajcn","G_GM1c","g_gr1c","G_LM1a","M_1a","M_1b","M_so1a","M_Gr4a","M_Gr4d","M_GrT4c","Dt_1b","M3_Gr3mg","G2M4amg"})CHECK(std::regex_search(std::string(n),rx));
  for(const char*n:{"Gr_G1a","Gr_M1a","Gr_1a","Gr_4a","Gr3_LM1b","Gr_MP4d","Lk_1b","Lk_e1c","tw_gr1a","Stn_1b","Rnd_bt1a","K_1b","Wal_si2t","GL_1a"})CHECK(!std::regex_search(std::string(n),rx));}
 // Kenya: ken03 also runs on mud (MR_) and tarmac (T_); its grass (mrg_) is not road.
 {std::regex rx(RoadRounding::RoadPattern("ken03"),std::regex::icase);for(const char*n:{"rd_ga","rdkn_t1","mr_1a","t_1b"})CHECK(std::regex_search(std::string(n),rx));for(const char*n:{"mrg_kn1","mrg_egB","tre_1a"})CHECK(!std::regex_search(std::string(n),rx));}
 CHECK(!RoadRounding::RoadPattern("u")&&!RoadRounding::RoadPattern("")&&!RoadRounding::RoadPattern("k01"));
 puts("road rounding: bend rounded, inside the real road, stitched, on original ground, originals kept, refusals untouched");
 return 0;
}
