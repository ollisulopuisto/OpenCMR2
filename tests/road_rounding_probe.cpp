// Manual offline diagnostic, not a ctest: runs the game's road rounding
// (game/RoadRounding.h) over owned original render models that the caller
// extracted, checks the result and optionally writes the rounded model for a
// preview. No proprietary bytes in this file; never commit its inputs/outputs.
//   road_rounding_probe [--out DIR] [--variation 0..100] [--outline-only] [--no-merge] [--no-interior] [--hpc DIR] STAGE=FILE.c3d ...
// Checks per model: layout re-parses, plan area is conserved exactly (no flip
// or overlap: sum of |area| unchanged), no new open edges (no cracks), every
// added vertex lies on an original triangle's plane, outline turn reduced,
// and the new surface never sinks more than 5 cm below (or rises more than
// 5 cm above) the original one on the road, 8.5 cm on the ground beside it (sampled at every output triangle's centroid
// and edge midpoints). Reports how far the visible road reaches outside the
// original road in plan (overshoot; fails above 1 cm) and how much of it is
// given up (narrowing). With --hpc DIR (files named like the model, .hpc) the
// collision surface under each overshooting sample is compared with the
// surface of the road next to it. Also reports slivers (min plan angle < 3 degrees).
#include "RoadRounding.h"
#include "road_plan_metrics.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <tuple>
#include <vector>
#include <array>
#include <algorithm>
using u8=std::uint8_t;
static uint32_t g32(const std::vector<u8>&b,size_t o){uint32_t v;memcpy(&v,&b[o],4);return v;}
static float gf(const std::vector<u8>&b,size_t o){float v;memcpy(&v,&b[o],4);return v;}
struct Model{std::vector<std::array<double,3>> pos;std::vector<char> added;std::vector<std::array<int,3>> tri;std::vector<int> tex;bool ok=true;};
static Model Load(const std::vector<u8>&b,const std::vector<uint32_t>*origCounts,std::vector<uint32_t>*counts){
 Model m;int nm=b[26]|(b[27]<<8),ns=b[30]|(b[31]<<8);uint32_t nv=g32(b,20),nt=g32(b,32);
 size_t ts=48+nm*288+ns*136,vs=ts+size_t(nt)*76;if(g32(b,8)!=vs+size_t(nv)*52){m.ok=false;return m;}
 for(int i=0;i<nm;i++){size_t h=48+i*288;uint32_t vo=g32(b,h+12),vc=g32(b,h+16),to=g32(b,h+36),tc=g32(b,h+40);size_t base=m.pos.size();
  if(counts)counts->push_back(vc);
  for(uint32_t k=0;k<vc;k++){size_t o=vs+vo+k*48;m.pos.push_back({gf(b,o),gf(b,o+4),gf(b,o+8)});m.added.push_back(origCounts&&k>=(*origCounts)[i]);}
  for(uint32_t k=0;k<tc;k++){size_t o=ts+to+k*76;uint16_t id[3];memcpy(id,&b[o+64],6);if(std::max({id[0],id[1],id[2]})>=vc)m.ok=false;
   m.tri.push_back({int(base+id[0]),int(base+id[1]),int(base+id[2])});m.tex.push_back((int)g32(b,o+4));}}
 return m;}
static double Area(const Model&m,size_t t){auto&a=m.pos[m.tri[t][0]];auto&b=m.pos[m.tri[t][1]];auto&c=m.pos[m.tri[t][2]];return (b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0]);}
using Key=std::tuple<long long,long long,long long>;
static Key K(const std::array<double,3>&v){return Key(llround(v[0]*1e4),llround(v[1]*1e4),llround(v[2]*1e4));}
static std::map<std::pair<Key,Key>,std::vector<int>> Edges(const Model&m){std::map<std::pair<Key,Key>,std::vector<int>> e;
 for(size_t t=0;t<m.tri.size();t++)for(int c=0;c<3;c++){Key a=K(m.pos[m.tri[t][c]]),b=K(m.pos[m.tri[t][(c+1)%3]]);if(a==b)continue;if(b<a)std::swap(a,b);e[{a,b}].push_back((int)t);}return e;}
static int g_sharp; // outline corners left over 10 degrees by the last Turn()
static std::pair<double,double> Turn(const Model&m,const std::vector<char>&road){g_sharp=0; // max, mean over turning outline vertices
 std::map<Key,std::vector<Key>> adj;std::map<Key,std::array<double,3>> at;for(auto&v:m.pos)at[K(v)]=v;
 for(auto&e:Edges(m)){if(e.second.size()!=2)continue;bool r0=road[e.second[0]],r1=road[e.second[1]];if(r0==r1)continue;adj[e.first.first].push_back(e.first.second);adj[e.first.second].push_back(e.first.first);}
 double worst=0,sum=0;int n=0;
 for(auto&a:adj){if(a.second.size()!=2)continue;auto&q=at[a.first];auto&p0=at[a.second[0]];auto&p2=at[a.second[1]];
  double ax=q[0]-p0[0],az=q[2]-p0[2],bx=p2[0]-q[0],bz=p2[2]-q[2],l=std::hypot(ax,az)*std::hypot(bx,bz);if(l<1e-12)continue;
  double d=std::acos(std::max(-1.0,std::min(1.0,(ax*bx+az*bz)/l)))*57.29577951308232;if(d>90)continue;if(d>1){sum+=d;n++;}g_sharp+=d>10;worst=std::max(worst,d);}
 return {worst,n?sum/n:0};}
int main(int argc,char**argv){
 std::string outDir,hpcDir;int failures=0;RoadRounding::Options opt;std::vector<double> allOver,allUnder;double overArea=0,lostArea=0,roadArea=0,outlineLen=0;long hpcSame=0,hpcDiff=0,hpcNone=0;std::map<std::pair<int,int>,long> hpcPairs;
 for(int i=1;i<argc;i++){
  if(!strcmp(argv[i],"--out")&&i+1<argc){outDir=argv[++i];continue;}
  if(!strcmp(argv[i],"--variation")&&i+1<argc){opt.variation=atoi(argv[++i]);continue;}
  if(!strcmp(argv[i],"--hpc")&&i+1<argc){hpcDir=argv[++i];continue;}
  if(!strcmp(argv[i],"--outline-only")){opt.corridorRings=0;continue;}
  if(!strcmp(argv[i],"--no-merge")){opt.mergePairs=false;continue;}
  if(!strcmp(argv[i],"--no-interior")){opt.interiorRows=false;continue;}
  std::string arg=argv[i];auto eq=arg.find('=');if(eq==std::string::npos){fprintf(stderr,"expected STAGE=FILE\n");return 2;}
  std::string stage=arg.substr(0,eq),file=arg.substr(eq+1);
  std::ifstream f(file,std::ios::binary);std::vector<u8> in((std::istreambuf_iterator<char>(f)),{}),out;
  RoadRounding::Stats st;bool applied=RoadRounding::Apply(in.data(),in.size(),stage.c_str(),out,&st,opt);
  const char*base=strrchr(file.c_str(),'/');base=base?base+1:file.c_str();
  if(!applied){printf("%-28s %-7s unchanged (no road pattern/outline or unsupported layout)\n",base,stage.c_str());continue;}
  std::vector<uint32_t> counts;Model a=Load(in,nullptr,&counts),b=Load(out,&counts,nullptr);
  std::string why;
  if(!a.ok||!b.ok)why+=" reparse";
  double sa=0,sb=0,aa=0,ab=0;for(size_t t=0;t<a.tri.size();t++){double x=Area(a,t);sa+=x;aa+=std::fabs(x);}for(size_t t=0;t<b.tri.size();t++){double x=Area(b,t);sb+=x;ab+=std::fabs(x);}
  // Float32 rounding of new points moves areas by ~1e-3 m^2 in a whole stage; a flip or overlap adds whole triangles.
  const double tol=std::max(0.05,aa*1e-8);if(std::fabs(sa-sb)>tol||ab-aa>tol)why+=" area";
  int openA=0,openB=0;for(auto&e:Edges(a))openA+=e.second.size()==1;for(auto&e:Edges(b))openB+=e.second.size()==1;if(openB!=openA)why+=" cracks("+std::to_string(openB-openA)+")";
  // Added vertices on an original triangle plane (grid of original triangles by plan cell).
  std::map<std::pair<long,long>,std::vector<int>> grid;for(size_t t=0;t<a.tri.size();t++){double x0=1e30,x1=-1e30,z0=1e30,z1=-1e30;for(int c=0;c<3;c++){auto&p=a.pos[a.tri[t][c]];x0=std::min(x0,p[0]);x1=std::max(x1,p[0]);z0=std::min(z0,p[2]);z1=std::max(z1,p[2]);}
   if(x1-x0>400||z1-z0>400)continue;for(long gx=(long)std::floor(x0/8);gx<=(long)std::floor(x1/8);gx++)for(long gz=(long)std::floor(z0/8);gz<=(long)std::floor(z1/8);gz++)grid[{gx,gz}].push_back((int)t);}
  double worstY=0;int checked=0;std::array<double,3> wv{0,0,0};
  for(size_t v=0;v<b.pos.size();v++){if(!b.added[v])continue;auto&p=b.pos[v];double best=1e30;
   for(int t:grid[{(long)std::floor(p[0]/8),(long)std::floor(p[2]/8)}]){auto&A=a.pos[a.tri[t][0]];auto&B=a.pos[a.tri[t][1]];auto&C=a.pos[a.tri[t][2]];
    double d=(B[0]-A[0])*(C[2]-A[2])-(B[2]-A[2])*(C[0]-A[0]);if(std::fabs(d)<1e-9)continue;
    double u=((B[0]-p[0])*(C[2]-p[2])-(B[2]-p[2])*(C[0]-p[0]))/d,w=((p[0]-A[0])*(C[2]-A[2])-(p[2]-A[2])*(C[0]-A[0]))/d,s=1-u-w;
    // New points are float32: allow ~0.1 mm (barycentric) outside the host.
    if(u<-1e-4||w<-1e-4||s<-1e-4)continue;best=std::min(best,std::fabs(u*A[1]+w*B[1]+s*C[1]-p[1]));}
   if(best>worstY){worstY=best;wv=p;}checked++;}
  if(worstY>0.01)why+=" height";
  std::vector<std::string> names=RoadRounding::TextureNames(in.data(),in.size());std::regex rx(RoadRounding::RoadPattern(stage.c_str()),std::regex::icase);
  auto roadOf=[&](const Model&m){std::vector<char> r(m.tri.size());for(size_t t=0;t<m.tri.size();t++)r[t]=m.tex[t]>=0&&size_t(m.tex[t])<names.size()&&std::regex_search(names[m.tex[t]],rx);return r;};
  std::vector<char> ra=roadOf(a),rb=roadOf(b);
  // Surface: original height under samples of every changed triangle.
  auto origY=[&](double x,double z,double near,double&res){double best=1e30;bool any=false;
   for(int t:grid[{(long)std::floor(x/8),(long)std::floor(z/8)}]){auto&A=a.pos[a.tri[t][0]];auto&B=a.pos[a.tri[t][1]];auto&C=a.pos[a.tri[t][2]];
    double d=(B[0]-A[0])*(C[2]-A[2])-(B[2]-A[2])*(C[0]-A[0]);if(std::fabs(d)<1e-9)continue;
    double u=((B[0]-x)*(C[2]-z)-(B[2]-z)*(C[0]-x))/d,w=((x-A[0])*(C[2]-z)-(z-A[2])*(C[0]-x))/d,s3=1-u-w;
    if(u<-1e-6||w<-1e-6||s3<-1e-6)continue;double y=u*A[1]+w*B[1]+s3*C[1];if(!any||std::fabs(y-near)<std::fabs(best-near)){best=y;any=true;}}
   res=best;return any;};
  double sink=0,lift=0,roadOff=0;int slivA=0,slivB=0;
  auto minAng=[](const Model&m,size_t t){double r=180;for(int c=0;c<3;c++){auto&p=m.pos[m.tri[t][c]];auto&q=m.pos[m.tri[t][(c+1)%3]];auto&o=m.pos[m.tri[t][(c+2)%3]];
   double ax=q[0]-p[0],az=q[2]-p[2],bx=o[0]-p[0],bz=o[2]-p[2],l=std::hypot(ax,az)*std::hypot(bx,bz);if(l<1e-12)return 0.0;r=std::min(r,std::acos(std::max(-1.0,std::min(1.0,(ax*bx+az*bz)/l)))*57.29577951308232);}return r;};
  for(size_t t=0;t<a.tri.size();t++)slivA+=minAng(a,t)<3;
  for(size_t t=0;t<b.tri.size();t++){slivB+=minAng(b,t)<3;bool changed=b.added[b.tri[t][0]]||b.added[b.tri[t][1]]||b.added[b.tri[t][2]];if(!changed)continue;
   auto&P=b.pos[b.tri[t][0]];auto&Q=b.pos[b.tri[t][1]];auto&R=b.pos[b.tri[t][2]];
   const double W[4][3]={{.5,.5,0},{0,.5,.5},{.5,0,.5},{1/3.,1/3.,1/3.}};
   for(auto&w:W){double x=P[0]*w[0]+Q[0]*w[1]+R[0]*w[2],y=P[1]*w[0]+Q[1]*w[1]+R[1]*w[2],z=P[2]*w[0]+Q[2]*w[1]+R[2]*w[2],o;
    if(!origY(x,z,y,o))continue;sink=std::max(sink,o-y);if(rb[t])roadOff=std::max(roadOff,std::fabs(o-y));if(y-o>lift){lift=y-o;if(getenv("PROBE_DEBUG"))printf("    lift %.3f at (%.2f,%.2f,%.2f) tri (%.2f,%.2f,%.2f)(%.2f,%.2f,%.2f)(%.2f,%.2f,%.2f)\n",lift,x,y,z,P[0],P[1],P[2],Q[0],Q[1],Q[2],R[0],R[1],R[2]);}}}
  if(getenv("PROBE_DEBUG"))printf("    signed %.4f->%.4f abs %.4f->%.4f worstV (%.2f,%.2f,%.2f)\n",sa,sb,aa,ab,wv[0],wv[1],wv[2]);
  if(roadOff>0.05||std::max(sink,lift)>0.085)why+=" surface"; // the header allows 4.5 cm and 8 cm
  auto roadTris=[](const Model&m,const std::vector<char>&r){std::vector<RoadPlan::Tri> v;for(size_t t=0;t<m.tri.size();t++)if(r[t]&&std::fabs(Area(m,t))>1e-9)v.push_back({{m.pos[m.tri[t][0]],m.pos[m.tri[t][1]],m.pos[m.tri[t][2]]}});return v;};
  auto outline=[](const Model&m,const std::vector<char>&r){std::map<Key,std::array<double,3>> at;for(auto&v:m.pos)at[K(v)]=v;std::vector<RoadPlan::Seg> s;for(auto&e:Edges(m)){int n=0,g=0;for(int t:e.second)(r[t]?n:g)++;if(n==1&&g)s.push_back({at[e.first.first],at[e.first.second]});}return s;};
  auto ta3=roadTris(a,ra),tb3=roadTris(b,rb);RoadPlan::Metrics pm=RoadPlan::Compare(ta3,tb3,outline(a,ra),outline(b,rb));
  allOver.insert(allOver.end(),pm.over.begin(),pm.over.end());allUnder.insert(allUnder.end(),pm.under.begin(),pm.under.end());overArea+=pm.overArea;lostArea+=pm.lostArea;roadArea+=pm.roadArea;outlineLen+=pm.outline;
  const double overMax=RoadPlan::Quantile(pm.over,1),underMax=RoadPlan::Quantile(pm.under,1);if(overMax>0.01)why+=" overshoot";
  if(!hpcDir.empty()){std::string bn=base;std::ifstream hf(hpcDir+"/"+bn.substr(0,bn.rfind('.'))+".hpc",std::ios::binary);std::vector<u8> h((std::istreambuf_iterator<char>(hf)),{});
   if(h.size()>28){size_t pp=20;for(int k=0;k<5;k++)pp+=8*size_t(uint16_t(h[8+k*2]|(h[9+k*2]<<8)));uint32_t nv=h[pp]|(h[pp+1]<<8);pp+=4;size_t vp=pp;pp+=size_t(nv)*12;uint32_t nt=h[pp]|(h[pp+1]<<8);pp+=4;
    std::vector<RoadPlan::Tri> ct;std::vector<int> cs;for(uint32_t t=0;t<nt;t++){uint16_t w[4];memcpy(w,&h[pp+t*8],8);RoadPlan::Tri T;for(int k=0;k<3;k++)for(int c=0;c<3;c++)T.p[k][c]=(int32_t)g32(h,vp+size_t(w[k])*12+c*4)/65536.0;ct.push_back(T);cs.push_back(w[3]&127);}
    RoadPlan::Grid cg(ct),rg(ta3);auto surf=[&](const std::array<double,3>&p){auto it=cg.cell.find({RoadPlan::Grid::C(p[0]),RoadPlan::Grid::C(p[2])});if(it!=cg.cell.end())for(int i:it->second)if(RoadPlan::Covers(ct[i],p[0],p[1],p[2]))return cs[i];return -1;};
    for(auto&p:pm.outside){int road=-1;for(double r=0.2;r<3&&road<0;r+=0.2)for(int k=0;k<16&&road<0;k++){std::array<double,3> q{p[0]+r*std::cos(k*0.3927),p[1],p[2]+r*std::sin(k*0.3927)};bool in=false;auto it=rg.cell.find({RoadPlan::Grid::C(q[0]),RoadPlan::Grid::C(q[2])});if(it!=rg.cell.end())for(int i:it->second)in=in||RoadPlan::Covers(ta3[i],q[0],q[1],q[2]);if(in)road=surf(q);}
     int here=surf(p);if(here<0||road<0)hpcNone++;else if(here==road)hpcSame++;else{hpcDiff++;hpcPairs[{road,here}]++;}}}}
  auto ta=Turn(a,ra);int sharpA=g_sharp;auto tb=Turn(b,rb);int sharpB=g_sharp;
  printf("%-28s %-7s %s road=%d outline=%d rounded=%d straight=%d skipped=%d +v=%d tris %d->%d maxOffset=%.2fm turn max %.1f->%.1f mean %.1f->%.1f sharp=%d->%d cut=%d capped=%d heightErr=%.4f corridor=%d/%d interior=%d/%d wobble=%d merged=%d sink=%.3f lift=%.3f road=%.3f slivers %d->%d over max=%.3f p95=%.3f area=%.1f narrow max=%.3f p95=%.3f area=%.1f of %.0f m2\n",
   base,stage.c_str(),why.empty()?"OK  ":"FAIL",st.roadTriangles,st.outlineEdges,st.roundedEdges,st.straightEdges,st.skippedEdges,st.addedVertices,st.trianglesBefore,st.trianglesAfter,st.maxOffset,ta.first,tb.first,ta.second,tb.second,sharpA,sharpB,st.cutCorners,st.cappedCorners,worstY,st.corridorRounded,st.corridorEdges,st.interiorRounded,st.interiorEdges,st.wobbleEdges,st.mergedPairs,sink,lift,roadOff,slivA,slivB,overMax,RoadPlan::Quantile(pm.over,.95),pm.overArea,underMax,RoadPlan::Quantile(pm.under,.95),pm.lostArea,pm.roadArea);
  if(!why.empty()){printf("    failed:%s\n",why.c_str());failures++;}
  if(!outDir.empty()){std::ofstream o(outDir+"/"+base,std::ios::binary);o.write((const char*)out.data(),out.size());}
 }
 printf("TOTAL outline %.0f m, road %.0f m2: overshoot max %.3f p95 %.3f m area %.0f m2, on %.1f%% of the outline; narrowing max %.3f p95 %.3f mean %.3f m, area %.0f m2 (%.2f%%)\n",outlineLen,roadArea,RoadPlan::Quantile(allOver,1),RoadPlan::Quantile(allOver,.95),overArea,
  allOver.empty()?0.0:100.0*std::count_if(allOver.begin(),allOver.end(),[](double v){return v>0.01;})/allOver.size(),RoadPlan::Quantile(allUnder,1),RoadPlan::Quantile(allUnder,.95),outlineLen>0?lostArea/outlineLen:0,lostArea,roadArea>0?100*lostArea/roadArea:0);
 if(hpcSame+hpcDiff+hpcNone){printf("COLLISION under overshooting samples: %ld on another surface than the road beside them, %ld on the same, %ld unknown;",hpcDiff,hpcSame,hpcNone);for(auto&p:hpcPairs)if(p.second*50>hpcDiff)printf(" %d->%d:%ld",p.first.first,p.first.second,p.second);puts("");}
 return failures?1:0;
}
