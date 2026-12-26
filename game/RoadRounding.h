#ifndef OPENCMR2_ROAD_ROUNDING_H
#define OPENCMR2_ROAD_ROUNDING_H
// Generic load-time road corner rounding (--roads round). Visual only.
//
// Works on any stage's original render model (temp.c3d) with no per-stage
// data: road triangles are found by their texture names (one game-wide
// pattern per country prefix), the road outline is the chain of welded edges
// between a road and a non-road triangle, and each chain is bent into one smooth
// curve (see "Fair curves" below), as is the outer edge of the verge. Everything
// on an edge gets the same points, so road and ground stay stitched (no
// T-junction cracks). Every new point takes its height from the
// original triangle it lies in, so the visible surface stays on the original
// ground: nothing that stands on it floats. Contact (HPC), FIN barriers, AI
// route and physics are never touched; only the render copy changes.
//
// The visible road is never wider than the real one. Grip comes from the
// collision triangle under the wheel, so road drawn past the original outline
// would look like tarmac and grip like grass. Road/ground outline points
// therefore only move toward the road: outside corners of a bend are cut (the
// road's corner moves in), inside corners keep their vertex unless they are
// sharp and the curve bulges into the road, and wobble only eats into the road. The ground beside
// the road is not touched: the strip between the curve and the old outline
// becomes a ledge, drawn with the verge's texture but lying on the original
// road surface, so even a steep bank next to the road stays where it is. Boundaries
// between two road surfaces keep a curve through their corners: either side is
// road, so neither direction is safer, and the two errors stay equal.
//
// Pure byte-buffer transform, no game state: tests and the offline preview
// tool run exactly the code the game runs.
// port/msvcrt.h (force-included) defines rand -> Crt_Rand, which breaks libstdc++'s
// <regex>/<algorithm> (std::rand). Same guard as SceneryMip.h.
#pragma push_macro("rand")
#undef rand
#include <cstdint>
#include <cstring>
#include <cmath>
#include <map>
#include <regex>
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <cctype>
#include <array>
#include <tuple>
#pragma pop_macro("rand")

namespace RoadRounding {

struct Stats{
 int roadTriangles=0,outlineEdges=0,roundedEdges=0,straightEdges=0,skippedEdges=0;
 int addedVertices=0,addedTriangles=0;double maxOffset=0;
 int trianglesBefore=0,trianglesAfter=0;
 // Corridor boundaries beyond the road outline (shoulder/verge/grass texture
 // edges near the road), and how many of all rounded edges carry wobble.
 int corridorEdges=0,corridorRounded=0,wobbleEdges=0,mergedPairs=0;double maxWobble=0;
 // Longitudinal rows inside one road texture (lane/rut lines of the road surface).
 int interiorEdges=0,interiorRounded=0;
 // Outside corners of the outline cut toward the road, and the largest cut (metres).
 int cutCorners=0,cappedCorners=0,ledges=0;double maxCut=0; // capped: arc shorter than 70% of its half edge
};
struct Options{
 double degreesPerPoint=3.0; // one extra point per this much turn at the edge's ends
 int maxPoints=10;           // extra points per outline edge
 double minEdge=0.75;        // shorter outline edges stay straight (metres)
 // 0..100: natural variation (how far a turn spreads varies slowly along the
 // stage, plus low-frequency wobble along boundaries). 0 = the same rule
 // everywhere. Deterministic per stage id and position.
 int variation=0;
 int corridorRings=3;        // also round texture boundaries this many triangle rings from the road (0 = outline only)
 bool mergePairs=true;       // retriangulate split face pairs as strips (fewer slivers) when the surface stays put
 double maxNarrow=0.5;       // the outline curve gives up at most this much road per side (metres)...
 double maxNarrowShare=0.08; // ...and at most this share of the local road width (wobble adds up to 0.08 m * variation)
 double maxHairpinCut=1.0;       // the two limits grow to these from a 15 to a 35 degree corner, so
 double maxHairpinShare=0.12;    // hairpins with long straight edges get a wide arc, not flats with small corners
 double maxCorner=100;           // sharper corners of the outline and the verge stay (road ends, texture blocks)
 double stiffness=5.0;           // length over which a corner's turn is spread, where the limits allow it (metres)
 bool interiorRows=true;     // also bend the road surface's own longitudinal rows (same texture on both sides)
};

// Game-wide road texture name patterns, keyed by the stage id's country
// prefix (the first three letters, also for challenge stages "ita-ch"; the UK
// stages are "uk01".."uk11" and the UK challenge "uki-ch", so its key is "uk").
inline const char*RoadPattern(const char*stage){
 static const std::pair<const char*,const char*>patterns[]={
  {"fin","^(gj?_[0-9]|g12g2)|_g[0-9]"},
  {"fra","^t(c|tm|l|p|cm)?_[0-9]"},
  {"gre","^g[0-9]*_"},
  {"swe","^(s|sl|sd|i)_[0-9]|^(sl2s|sl2l|s2sd|s2i)[0-9]|^layby|^drive[sme]$|^s_lk[0-9]"},
  {"ita","^(t[0-9]|tl[0-9])|^g[0-9]($|_t)|_tc|^gr_tc"},
  {"aus","^(rg_([0-9]|jn|j[a-d]$)|rg[0-9]_rg[0-9]|rd_dst|t_([0-9]|jn|dst))"},
  // Also ken03's mud road MR_ (16) and tarmac T_ (0).
  {"ken","^rd_|^rdkn_|^mr_[0-9]|^t_[0-9]"},
  {"jap","^(j_tm|jl_tm|t_[0-9]|tj_[0-9]|g_1|g_md)"},
  // Tarmac (collision surface 0), gravel G_ (15), mud road M_<digit>/M_so (20),
  // and the dirt roads (19) M_Gr4/M_GrT4 (uk01, uk04) and Dt_ (uk06, uk08) with
  // their joints M3_Gr3 and G2M. M_Gr is a 9.5 m wide road between grass
  // verges, not a field, despite its name.
  {"uk","^(t_[0-9]|tl_|tlj_|tj_|t32t|t_m[0-9]|g2t_|tc_[0-9]|tsr_|g_|m_[0-9]|m_so|m_gr|dt_[0-9]|m3_gr|g2m)"},
 };
 if(!stage)return nullptr;
 for(auto&p:patterns){bool same=true;for(int i=0;p.first[i];i++)if(!stage[i]||std::tolower((unsigned char)stage[i])!=p.first[i]){same=false;break;}if(same)return p.second;}
 return nullptr;
}

namespace detail{
inline uint32_t U32(const uint8_t*p){uint32_t v;memcpy(&v,p,4);return v;}
inline uint16_t U16(const uint8_t*p){uint16_t v;memcpy(&v,p,2);return v;}
inline float F32(const uint8_t*p){float v;memcpy(&v,p,4);return v;}
inline void PutU32(uint8_t*p,uint32_t v){memcpy(p,&v,4);}
inline void PutU16(uint8_t*p,uint16_t v){memcpy(p,&v,2);}
inline void PutF32(uint8_t*p,float v){memcpy(p,&v,4);}
struct V2{double x,z;};
inline double Cross(V2 a,V2 b,V2 c){return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);}
}

// Texture names of a render model (260-byte records from the name offset).
inline std::vector<std::string> TextureNames(const uint8_t*b,size_t n){
 std::vector<std::string> names;if(n<16)return names;
 uint32_t off=detail::U32(b+12);
 for(size_t i=0;off+(i+1)*260<=n;i++){
  const char*s=(const char*)b+off+i*260;size_t len=strnlen(s,260);if(!len)break;
  std::string name(s,len);auto slash=name.find_last_of("\\/");if(slash!=std::string::npos)name=name.substr(slash+1);
  names.push_back(name);
 }
 return names;
}

namespace detail{
inline uint64_t Mix(uint64_t x){x^=x>>33;x*=0xff51afd7ed558ccdULL;x^=x>>33;x*=0xc4ceb9fe1a85ec53ULL;x^=x>>33;return x;}
// Deterministic hash of a stage seed and a lattice/position key, in [0,1).
inline double Hash01(uint64_t seed,long long a,long long b){return double(Mix(seed^Mix(uint64_t(a)*0x9E3779B97F4A7C15ULL^Mix(uint64_t(b)+0x632BE59BD9B4E019ULL)))>>11)*(1.0/9007199254740992.0);}
// Smooth 2D value noise in [-1,1] with the given wavelength (metres).
inline double Noise(uint64_t seed,double x,double z,double wave){
 double fx=x/wave,fz=z/wave,gx=std::floor(fx),gz=std::floor(fz);fx-=gx;fz-=gz;
 auto h=[&](double a,double b){return Hash01(seed,(long long)a,(long long)b)*2-1;};
 auto sm=[](double t){return t*t*(3-2*t);};double u=sm(fx),w=sm(fz);
 double a=h(gx,gz)+(h(gx+1,gz)-h(gx,gz))*u,b=h(gx,gz+1)+(h(gx+1,gz+1)-h(gx,gz+1))*u;return a+(b-a)*w;}
inline uint64_t StageSeed(const char*stage){uint64_t h=1469598103934665603ULL;for(const char*c=stage;c&&*c;c++){h^=(uint8_t)std::tolower((unsigned char)*c);h*=1099511628211ULL;}return Mix(h);}
}

// Rounds the road outline, and the texture boundaries of the corridor next to
// it (shoulder, verge, grass edges), of `in` into `out`. False (out untouched)
// when the layout is not the plain ground-only stage layout, the stage has no
// road pattern or no road outline, or a limit would be exceeded.
//
// Outline and verge edges get points on their chain's fair curve (optionally
// varied, see Options::variation), seams between road and road on a centripetal
// Catmull-Rom curve. Each point lies on an
// original triangle near the edge and takes that triangle's height. Every face
// with split edges is retriangulated as a polygon (quality ear clipping), and
// two faces of the same material may be retriangulated together as a strip;
// every output triangle keeps the original plan orientation and shared edges
// get identical points on both sides, so the mesh stays one gap-free,
// non-overlapping cover of the same ground.
inline bool Apply(const uint8_t*in,size_t n,const char*stage,std::vector<uint8_t>&out,Stats*stats=nullptr,Options opt={}){
 using namespace detail;
 Stats st;
 // The attract demo passes the stage path (".\\Game\\Tracks\\FRANCE\\FRA01"), a race the bare id;
 // only the last component names the stage (pattern and variation seed alike).
 for(const char*c=stage;c&&*c;c++)if(*c=='\\'||*c=='/')stage=c+1;
 if(!in||n<48||n>64u*1024*1024||memcmp(in,"PP_F",4))return false;
 const char*pattern=RoadPattern(stage);if(!pattern)return false;
 const uint32_t nvflag=U32(in+16),nv=U32(in+20),nt=U32(in+32);
 const uint16_t nodes=U16(in+24),nm=U16(in+26),no=U16(in+28),ns=U16(in+30),nr=U16(in+38),np=U16(in+40);
 if(nodes||no||nvflag||nr||np||!nm||nv>200000||nt>200000)return false;
 const size_t ms=48,ss=ms+size_t(nm)*288,ts=ss+size_t(ns)*136,vs=ts+size_t(nt)*76,ls=vs+size_t(nv)*48,end=ls+size_t(nv)*4;
 if(end>n||U32(in+8)!=end||U32(in+12)<end||U32(in+12)>n)return false;
 const double var=std::max(0,std::min(100,opt.variation))/100.0;const uint64_t seed=StageSeed(stage);
 // Road texture slots by name.
 std::vector<std::string> names=TextureNames(in,n);std::vector<char> roadSlot(names.size());
 {std::regex rx(pattern,std::regex::icase|std::regex::optimize);for(size_t i=0;i<names.size();i++)roadSlot[i]=std::regex_search(names[i],rx);}
 // Meshes must be contiguous, in order, inside their tables.
 struct MeshInfo{uint32_t vo,vc,to,tc,lo;};std::vector<MeshInfo> meshes(nm);
 {uint64_t vt=0,tt=0;for(int i=0;i<nm;i++){const uint8_t*m=in+ms+size_t(i)*288;MeshInfo mi{U32(m+12),U32(m+16),U32(m+36),U32(m+40),U32(m+52)};
  if(mi.vo!=vt*48||mi.to!=tt*76||mi.lo!=vt*4||mi.vc>=2000)return false;vt+=mi.vc;tt+=mi.tc;meshes[i]=mi;}
  if(vt!=nv||tt!=nt)return false;}
 // Faces with welded corners (positions quantised to 0.1 mm, like the offline recipe).
 struct Face{int mesh;uint32_t local[3];int weld[3];bool road;int32_t slot;const uint8_t*rec;};
 std::vector<Face> faces;faces.reserve(nt);
 std::map<std::tuple<long long,long long,long long>,int> weldIndex;std::vector<V2> wxz;std::vector<double> wy;
 for(int mi=0;mi<nm;mi++){const MeshInfo&m=meshes[mi];
  for(uint32_t t=0;t<m.tc;t++){const uint8_t*tr=in+ts+m.to+size_t(t)*76;Face f;f.mesh=mi;f.rec=tr;
   memcpy(&f.slot,tr+4,4);f.road=f.slot>=0&&size_t(f.slot)<roadSlot.size()&&roadSlot[f.slot];
   for(int k=0;k<3;k++){uint32_t id=U16(tr+64+k*2);if(id>=m.vc)return false;f.local[k]=id;
    const uint8_t*v=in+vs+m.vo+size_t(id)*48;float x=F32(v),y=F32(v+4),z=F32(v+8);
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return false;
    auto key=std::make_tuple(llround(x*1e4),llround(y*1e4),llround(z*1e4));
    auto it=weldIndex.find(key);if(it==weldIndex.end()){it=weldIndex.emplace(key,(int)wxz.size()).first;wxz.push_back({x,z});wy.push_back(y);}
    f.weld[k]=it->second;}
   st.roadTriangles+=f.road;faces.push_back(f);}}
 st.trianglesBefore=(int)faces.size();
 const int nf=(int)faces.size();
 auto ekey=[](int a,int b){return a<b?(uint64_t(a)<<32)|uint32_t(b):(uint64_t(b)<<32)|uint32_t(a);};
 std::unordered_map<uint64_t,std::vector<int>> edgeFaces;
 std::vector<std::vector<int>> vertFaces(wxz.size());
 auto area=[&](const Face&f){return Cross(wxz[f.weld[0]],wxz[f.weld[1]],wxz[f.weld[2]]);};
 for(int i=0;i<nf;i++)for(int k=0;k<3;k++){edgeFaces[ekey(faces[i].weld[k],faces[i].weld[(k+1)%3])].push_back(i);vertFaces[faces[i].weld[k]].push_back(i);}
 for(auto&v:vertFaces){std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());}
 // Corridor: triangle rings around the road (through welded shared edges).
 std::vector<int> ring(nf,1<<20);{std::vector<int> q;for(int i=0;i<nf;i++)if(faces[i].road){ring[i]=0;q.push_back(i);}
  for(size_t h=0;h<q.size();h++){int f=q[h];if(ring[f]>=opt.corridorRings)continue;
   for(int k=0;k<3;k++){auto it=edgeFaces.find(ekey(faces[f].weld[k],faces[f].weld[(k+1)%3]));if(it==edgeFaces.end())continue;
    for(int g:it->second)if(ring[g]>ring[f]+1){ring[g]=ring[f]+1;q.push_back(g);}}}}
 // Boundary edges: exactly two triangles with different textures, inside the
 // corridor, both proper in plan with the same winding. `near` is the side
 // nearer the road (the road side of the outline).
 struct Edge{int a,z,near,far;int kind;}; // kind 0 road outline, 1 corridor (no road side), 2 between two road textures, 3 inside one road texture
 std::vector<Edge> edges;
 for(auto&e:edgeFaces){if(e.second.size()!=2)continue;int f0=e.second[0],f1=e.second[1];
  const bool same=faces[f0].slot==faces[f1].slot;
  if(same&&!(faces[f0].road&&faces[f1].road&&opt.interiorRows))continue;
  if(faces[f0].road!=faces[f1].road){}else if(ring[f0]>opt.corridorRings||ring[f1]>opt.corridorRings)continue;
  if(std::fabs(area(faces[f0]))<1e-6||std::fabs(area(faces[f1]))<1e-6)continue;
  if((area(faces[f0])>0)!=(area(faces[f1])>0))continue; // folded over each other
  {// ...or both on the same side of the edge (they run it the same way)
   int a=int(e.first>>32),z=int(uint32_t(e.first));auto dir=[&](const Face&f){for(int k=0;k<3;k++)if(f.weld[k]==a&&f.weld[(k+1)%3]==z)return 1;return -1;};
   if(dir(faces[f0])==dir(faces[f1]))continue;}
  if(ring[f1]<ring[f0]||(ring[f1]==ring[f0]&&f1<f0))std::swap(f0,f1);
  int kind=faces[f0].road!=faces[f1].road?0:faces[f0].road?(same?3:2):1;
  if(kind==1&&opt.corridorRings<=0)continue;
  if(kind==2&&opt.corridorRings<=0)continue;
  int a=int(e.first>>32),z=int(uint32_t(e.first));edges.push_back({a,z,f0,f1,kind});}
 std::sort(edges.begin(),edges.end(),[](const Edge&p,const Edge&q){return p.a!=q.a?p.a<q.a:p.z<q.z;});
 std::unordered_map<uint64_t,int> edgeOf;
 // Chains run along boundaries of one kind (the outline continues across road
 // texture changes; corridor boundaries continue across their own, never into a cross seam).
 auto ckey=[](int v,int kind){return (uint64_t(uint32_t(v))<<2)|uint64_t(kind);};
 std::unordered_map<uint64_t,std::vector<int>> chainK;
 for(size_t i=0;i<edges.size();i++){edgeOf[ekey(edges[i].a,edges[i].z)]=(int)i;
  if(edges[i].kind==0)st.outlineEdges++;else if(edges[i].kind==3)st.interiorEdges++;else st.corridorEdges++;}
 if(!st.outlineEdges)return false;
 // Geometry helpers.
 auto inside=[&](const Face&f,V2 p){double s0=Cross(wxz[f.weld[0]],wxz[f.weld[1]],p),s1=Cross(wxz[f.weld[1]],wxz[f.weld[2]],p),s2=Cross(wxz[f.weld[2]],wxz[f.weld[0]],p);
  const double e=-1e-9;return area(f)>0?(s0>=e&&s1>=e&&s2>=e):(s0<=-e&&s1<=-e&&s2<=-e);};
 auto planeY=[&](const Face&f,V2 p){V2 A=wxz[f.weld[0]],B=wxz[f.weld[1]],C=wxz[f.weld[2]];double d=Cross(A,B,C);
  double u=Cross(p,B,C)/d,v=Cross(A,p,C)/d,w=1-u-v;return u*wy[f.weld[0]]+v*wy[f.weld[1]]+w*wy[f.weld[2]];};
 auto flat=[&](const Face&f){double ax=wxz[f.weld[1]].x-wxz[f.weld[0]].x,ay=wy[f.weld[1]]-wy[f.weld[0]],az=wxz[f.weld[1]].z-wxz[f.weld[0]].z;
  double bx=wxz[f.weld[2]].x-wxz[f.weld[0]].x,by=wy[f.weld[2]]-wy[f.weld[0]],bz=wxz[f.weld[2]].z-wxz[f.weld[0]].z;
  double cx=ay*bz-az*by,cy=az*bx-ax*bz,cz=ax*by-ay*bx,full=std::sqrt(cx*cx+cy*cy+cz*cz);return full>0&&std::fabs(cy)>=0.3*full;};
 // Continuation of the chain at `at` coming from `from`: the same-kind
 // neighbour with the smallest turn (under the kind's limit), else none.
 auto other=[&](int at,int from,int kind){auto it=chainK.find(ckey(at,kind));if(it==chainK.end())return -1;int best=-1;double bt=kind==3?25:kind==2?60:opt.maxCorner;
  V2 p=wxz[from],q=wxz[at];for(int w:it->second){if(w==from)continue;V2 r=wxz[w];double ax=q.x-p.x,az=q.z-p.z,bx=r.x-q.x,bz=r.z-q.z,la=std::hypot(ax,az),lb=std::hypot(bx,bz);if(la<1e-9||lb<1e-9)continue;
   double t=std::acos(std::max(-1.0,std::min(1.0,(ax*bx+az*bz)/(la*lb))))*57.29577951308232;if(t<bt-1e-9||(std::fabs(t-bt)<=1e-9&&w<best)){bt=t;best=w;}}
  return best;};
 auto turn=[&](V2 p,V2 q,V2 r){double ax=q.x-p.x,az=q.z-p.z,bx=r.x-q.x,bz=r.z-q.z;double la=std::hypot(ax,az),lb=std::hypot(bx,bz);if(la<1e-9||lb<1e-9)return 0.0;
  double c=(ax*bx+az*bz)/(la*lb);return std::acos(std::max(-1.0,std::min(1.0,c)))*57.29577951308232;};
 auto edgeCorner=[&](const Face&f,int a,int z,bool&forward){for(int k=0;k<3;k++){if(f.weld[k]==a&&f.weld[(k+1)%3]==z){forward=true;return k;}if(f.weld[k]==z&&f.weld[(k+1)%3]==a){forward=false;return k;}}return -1;};
 // Longitudinal: runs within 35 degrees of the nearest road outline edge (within
 // 40 m). Only those wobble, and only those inside one road texture bend;
 // tile seams across the verge or the road stay as they are.
 // `along` (within 55 degrees) is the looser test for boundaries that get a curve
 // at all: seams across the verge or the road are not bends of the road.
 std::vector<char> longit(edges.size(),0),along(edges.size(),0);std::vector<double> roadAt(edges.size(),0),flank(edges.size(),0); // roadAt: > 0 when the nearest road edge lies left of a->z; flank: cosine to it
 {std::unordered_map<uint64_t,std::vector<int>> grid;auto cell=[](double v){return (long long)std::floor(v/20);};
  auto gk=[](long long x,long long z){return (uint64_t(x)<<32)^uint64_t(uint32_t(z));};
  for(size_t i=0;i<edges.size();i++)if(edges[i].kind==0){V2 m{(wxz[edges[i].a].x+wxz[edges[i].z].x)/2,(wxz[edges[i].a].z+wxz[edges[i].z].z)/2};grid[gk(cell(m.x),cell(m.z))].push_back((int)i);}
  for(size_t i=0;i<edges.size();i++){if(edges[i].kind==0){longit[i]=along[i]=1;continue;}V2 A=wxz[edges[i].a],Z=wxz[edges[i].z];V2 m{(A.x+Z.x)/2,(A.z+Z.z)/2};
   double best=40*40;int bi=-1;for(long long gx=cell(m.x)-2;gx<=cell(m.x)+2;gx++)for(long long gz=cell(m.z)-2;gz<=cell(m.z)+2;gz++){auto it=grid.find(gk(gx,gz));if(it==grid.end())continue;
    for(int o:it->second){V2 B=wxz[edges[o].a],C=wxz[edges[o].z];double d=((B.x+C.x)/2-m.x)*((B.x+C.x)/2-m.x)+((B.z+C.z)/2-m.z)*((B.z+C.z)/2-m.z);if(d<best||(d==best&&o<bi)){best=d;bi=o;}}}
   if(bi<0)continue;V2 B=wxz[edges[bi].a],C=wxz[edges[bi].z];roadAt[i]=Cross(A,Z,V2{(B.x+C.x)/2,(B.z+C.z)/2})>0?1:-1;double ux=Z.x-A.x,uz=Z.z-A.z,vx=C.x-B.x,vz=C.z-B.z,l=std::hypot(ux,uz)*std::hypot(vx,vz);
   if(l>1e-12){const double c=std::fabs(ux*vx+uz*vz)/l;flank[i]=c;longit[i]=c>=std::cos(35*3.14159265358979/180);along[i]=c>=std::cos(55*3.14159265358979/180);}
   // Inside a sharp bend the nearest road edge can be the other leg's: any that is about as near will do.
   const double reach=std::pow(1.3*std::sqrt(best)+3,2);
   if(!along[i])for(long long gx=cell(m.x)-1;gx<=cell(m.x)+1&&!along[i];gx++)for(long long gz=cell(m.z)-1;gz<=cell(m.z)+1&&!along[i];gz++){auto it=grid.find(gk(gx,gz));if(it==grid.end())continue;
    for(int o:it->second){const V2 D=wxz[edges[o].a],F=wxz[edges[o].z];const double dx=(D.x+F.x)/2-m.x,dz=(D.z+F.z)/2-m.z,q=std::hypot(ux,uz)*std::hypot(F.x-D.x,F.z-D.z);
     if(dx*dx+dz*dz<=reach&&q>1e-12&&std::fabs(ux*(F.x-D.x)+uz*(F.z-D.z))>=q*std::cos(35*3.14159265358979/180)){along[i]=1;break;}}}}}
 // A seam between verge tiles starts at the road's edge and heads outward; on the
 // mitre of a sharp corner it can pass the angle test, but the verge does not turn into it.
 {std::vector<char> onRoad(wxz.size(),0);for(auto&e:edges)if(e.kind==0)onRoad[e.a]=onRoad[e.z]=1;
  for(size_t i=0;i<edges.size();i++)if(edges[i].kind==1&&onRoad[edges[i].a]!=onRoad[edges[i].z]&&flank[i]<std::cos(20*3.14159265358979/180))along[i]=0;}
 for(size_t i=0;i<edges.size();i++)if(along[i]){chainK[ckey(edges[i].a,edges[i].kind)].push_back(edges[i].z);chainK[ckey(edges[i].z,edges[i].kind)].push_back(edges[i].a);}
 // Local road width: from p along the inward direction d to the next original
 // road border on the same level (40 m when there is none).
 struct Border{V2 a,z;double y;};std::vector<Border> borders;std::unordered_map<uint64_t,std::vector<int>> borderGrid;
 // Outline degree of a vertex, and vertices next to an open, folded or shared-by-many edge (never moved).
 std::vector<int> outlineDegree(wxz.size(),0);std::vector<char> pinned(wxz.size(),0);
 auto bcell=[](double v){return (long long)std::floor(v/16);};auto bkey=[](long long x,long long z){return (uint64_t(x)<<32)^uint64_t(uint32_t(z));};
 for(auto&e:edgeFaces){int a=int(e.first>>32),z=int(uint32_t(e.first)),road=0,ground=0;for(int f:e.second)(faces[f].road?road:ground)++;
  if(road&&(ground||road==1)){Border b{wxz[a],wxz[z],(wy[a]+wy[z])/2};
   for(long long x=bcell(std::min(b.a.x,b.z.x));x<=bcell(std::max(b.a.x,b.z.x));x++)for(long long y=bcell(std::min(b.a.z,b.z.z));y<=bcell(std::max(b.a.z,b.z.z));y++)borderGrid[bkey(x,y)].push_back((int)borders.size());
   borders.push_back(b);}
  bool regular=e.second.size()==2;if(regular){auto dir=[&](const Face&f){for(int k=0;k<3;k++)if(f.weld[k]==a&&f.weld[(k+1)%3]==z)return 1;return -1;};
   const Face&f=faces[e.second[0]];const Face&g=faces[e.second[1]];regular=std::fabs(area(f))>=1e-6&&std::fabs(area(g))>=1e-6&&(area(f)>0)==(area(g)>0)&&dir(f)!=dir(g);}
  if(!regular)pinned[a]=pinned[z]=1;}
 for(auto&e:edges)if(e.kind==0){outlineDegree[e.a]++;outlineDegree[e.z]++;}
 auto widthFrom=[&](V2 p,V2 d,double y){double best=40;long long x0=bcell(std::min(p.x,p.x+d.x*40)),x1=bcell(std::max(p.x,p.x+d.x*40)),z0=bcell(std::min(p.z,p.z+d.z*40)),z1=bcell(std::max(p.z,p.z+d.z*40));
  for(long long x=x0;x<=x1;x++)for(long long z=z0;z<=z1;z++){auto it=borderGrid.find(bkey(x,z));if(it==borderGrid.end())continue;
   for(int i:it->second){const Border&b=borders[i];if(std::fabs(b.y-y)>4)continue;double ex=b.z.x-b.a.x,ez=b.z.z-b.a.z,den=d.x*ez-d.z*ex;if(std::fabs(den)<1e-9)continue;
    double ax=b.a.x-p.x,az=b.a.z-p.z,t=(ax*ez-az*ex)/den,u=(ax*d.z-az*d.x)/den;if(t>0.05&&u>=-1e-6&&u<=1+1e-6)best=std::min(best,t);}}
  return best;};
 auto roadSideOf=[&](const Edge&e){const Face&f=faces[e.near];for(int k=0;k<3;k++)if(f.weld[k]!=e.a&&f.weld[k]!=e.z)return Cross(wxz[e.a],wxz[e.z],wxz[f.weld[k]])>0?1.0:-1.0;return 0.0;};
 // Fair curves. A chain of outline edges (kind 0) or verge edges (kind 1) is bent
 // as one elastic strip: every sample may move sideways within a band, and the
 // strip takes the shape with the least bending (sum of squared curvature) plus a
 // small pull back to the old line. The turn of a corner so spreads over as much
 // of its edges as the band allows, a run of corners becomes one bend, and tight
 // bends stay tight. Both only move toward the road, by at most the narrowing
 // limits, the verge also by at most 60% of its strip: a verge drawn past its old
 // edge would climb the bank beside it, which looks like a step in the line.
 struct Fair{std::vector<double> o;V2 nA{0,0},nZ{0,0};bool on=false;}; // sideways offsets at even steps a->z, along nA(1-s)+nZ s
 std::vector<Fair> fair(edges.size());std::vector<V2> cut(wxz.size(),V2{0,0});
 std::vector<char> bent(wxz.size(),0),flip(edges.size(),0); // bent: a corner that moves, 1 on the outline, 2 on the verge; flip: the curve bends into the far face
 std::unordered_map<int,std::vector<int>> fan;              // verge corners that move: the faces that move with them
 {auto far_=[&](const Edge&e,int v){return e.a==v?e.z:e.a;};
  auto edgeLen=[&](int ei){return std::hypot(wxz[edges[ei].z].x-wxz[edges[ei].a].x,wxz[edges[ei].z].z-wxz[edges[ei].a].z);};
  // The next edge of the chain past v, when both edges agree that they continue each other.
  auto next=[&](int ei,int v){const Edge&e=edges[ei];const int from=far_(e,v),w=other(v,from,e.kind);if(w<0||other(v,w,e.kind)!=from)return -1;const int n=edgeOf[ekey(v,w)];
   if(!along[n]||(e.kind==0&&roadSideOf(e)*(e.a==v?1:-1)!=roadSideOf(edges[n])*(edges[n].z==v?1:-1)))return -1;return n;};
  std::vector<char> done(edges.size(),0);
  for(size_t first=0;first<edges.size();first++){if(done[first]||edges[first].kind>1||!along[first]||edgeLen((int)first)<1e-6)continue;const int kind=edges[first].kind;
   // Walk back to the chain's start (or once round a closed one), then forward.
   int ei=(int)first,v=edges[first].a;bool closed=false;for(;;){const int p=next(ei,v);if(p<0)break;if(p==(int)first){closed=true;break;}v=far_(edges[p],v);ei=p;}
   if(closed){ei=(int)first;v=edges[first].a;}
   std::vector<int> run,node{v};for(int e=ei,at=v;;){run.push_back(e);done[e]=1;at=far_(edges[e],at);node.push_back(at);const int n=next(e,at);if(n<0||done[n])break;e=n;}
   const int E=(int)run.size();std::vector<V2> normal(E),corner(E+1);std::vector<double> len(E),width(E,40),turned(E+1,0);std::vector<int> steps(E),start(E+1,0);
   // One side for the whole chain: the road, or for the verge the side where the nearest road edge lies along most of it.
   double side=0;for(int i=0;i<E;i++){const Edge&e=edges[run[i]];side+=(kind==0?roadSideOf(e):roadAt[run[i]])*(e.a==node[i]?1:-1)*edgeLen(run[i]);}side=side<0?-1:1;
   for(int i=0;i<E;i++){const V2 A=wxz[node[i]],Z=wxz[node[i+1]];len[i]=std::max(1e-6,edgeLen(run[i]));const Edge&e=edges[run[i]];flip[run[i]]=roadSideOf(e)*(e.a==node[i]?1:-1)*side<0;
    normal[i]={-(Z.z-A.z)/len[i]*side,(Z.x-A.x)/len[i]*side};steps[i]=len[i]<opt.minEdge?2:std::max(8,std::min(24,(int)std::ceil(len[i]/0.8)));start[i+1]=start[i]+steps[i];
    if(kind==0)for(double s:{0.0,0.25,0.5,0.75,1.0})width[i]=std::min(width[i],widthFrom({A.x+(Z.x-A.x)*(0.02+0.96*s),A.z+(Z.z-A.z)*(0.02+0.96*s)},normal[i],wy[node[i]]+(wy[node[i+1]]-wy[node[i]])*s));
    else for(int k=0,f=flip[run[i]]?e.far:e.near;k<3;k++){const int t=faces[f].weld[k];if(t!=e.a&&t!=e.z)width[i]=std::fabs(Cross(A,Z,wxz[t]))/len[i];}} // of the strip
   std::vector<double> give(E+1,0);std::vector<char> loose(E+1,0); // the most a sample at the corner may move, and whether the corner itself may
   for(int i=0;i<=E;i++){const int p=i>0?i-1:closed?E-1:-1,n=i<E?i:closed?0:-1;
    if(p<0||n<0)corner[i]=normal[p<0?n:p];else{V2 b{normal[p].x+normal[n].x,normal[p].z+normal[n].z};const double l=std::hypot(b.x,b.z);corner[i]={b.x/l,b.z/l};
     turned[i]=std::acos(std::max(-1.0,std::min(1.0,normal[p].x*normal[n].x+normal[p].z*normal[n].z)))*57.29577951308232;}
    const double w=std::min(p<0?40:width[p],n<0?40:width[n]),sharp=std::max(0.0,std::min(1.0,(turned[i]-15)/20)),most=opt.maxNarrow+(opt.maxHairpinCut-opt.maxNarrow)*sharp;
    give[i]=std::max(0.0,std::min(most,kind==0?(opt.maxNarrowShare+(opt.maxHairpinShare-opt.maxNarrowShare)*sharp)*w:0.6*w));
    // An outside corner has to move in; an inside one keeps its place unless it is sharp.
    if(p<0||n<0||pinned[node[i]]||turned[i]<=0.5||(closed&&i==E))continue;const V2 back{wxz[node[p]].x-wxz[node[i]].x,wxz[node[p]].z-wxz[node[i]].z};
    if(back.x*corner[i].x+back.z*corner[i].z<=0&&turned[i]<=30)continue;
    if(kind==0)loose[i]=outlineDegree[node[i]]==2;
    else if(!outlineDegree[node[i]]){ // the verge's faces from one edge round the corner to the next; nothing else may end there
     const int v=node[i];auto strip=[&](int ei){return flip[ei]?edges[ei].far:edges[ei].near;};std::vector<int> round{strip(run[p])};uint64_t by=ekey(edges[run[p]].a,edges[run[p]].z);const uint64_t last=ekey(edges[run[n]].a,edges[run[n]].z);
     for(int guard=0;guard<16;guard++){const Face&f=faces[round.back()];uint64_t on=0;for(int k=0;k<3;k++)if(f.weld[k]==v||f.weld[(k+1)%3]==v){const uint64_t e=ekey(f.weld[k],f.weld[(k+1)%3]);if(e!=by)on=e;}
      if(on==last){loose[i]=round.back()==strip(run[n]);break;}
      const auto it=edgeFaces.find(on);const auto known=edgeOf.find(on);if(it==edgeFaces.end()||it->second.size()!=2||(known!=edgeOf.end()&&along[known->second]))break;
      round.push_back(it->second[0]==round.back()?it->second[1]:it->second[0]);by=on;}
     if(loose[i])fan[v]=round;}}
   if(closed)loose[E]=loose[0],give[E]=give[0];
   const int n=closed?start[E]:start[E]+1;if(n<5)continue;
   std::vector<V2> base(n),dir(n);std::vector<double> hi(n,0),gap(n,0),pull(n,0),o(n,0);
   for(int i=0;i<E;i++){const V2 A=wxz[node[i]],Z=wxz[node[i+1]];
    for(int k=0;k<=steps[i];k++){int j=start[i]+k;if(j>=n){if(!closed)break;j=0;}const double s=double(k)/steps[i];base[j]={A.x+(Z.x-A.x)*s,A.z+(Z.z-A.z)*s};dir[j]={corner[i].x*(1-s)+corner[i+1].x*s,corner[i].z*(1-s)+corner[i+1].z*s};
     if(k<steps[i])gap[j]=len[i]/steps[i];
     if(k==0||k==steps[i]){const int c=k?i+1:i;hi[j]=loose[c]?give[c]:0;continue;}
     hi[j]=give[i]*(1-s)+give[i+1]*s;}}
   // The pull varies slowly along the stage, so equal corners do not all get the same curve.
   for(int j=0;j<n;j++)pull[j]=std::pow(opt.stiffness,-4)*std::exp(1.5*var*Noise(seed^0x7e57,base[j].x,base[j].z,45));
   std::vector<double> a0(n,0),a1(n,0),a2(n,0),g(n,0);
   for(int j=closed?0:1;j<(closed?n:n-1);j++){const int p=(j+n-1)%n,q=(j+1)%n;const double h1=gap[p],h2=gap[j],w=(h1+h2)/2,cp=1/(h1*w),cq=1/(h2*w),c=-(cp+cq);
    const V2 b{cp*base[p].x+c*base[j].x+cq*base[q].x,cp*base[p].z+c*base[j].z+cq*base[q].z};auto dot=[](V2 x,V2 y){return x.x*y.x+x.z*y.z;};
    a0[p]+=w*cp*cp*dot(dir[p],dir[p]);a0[j]+=w*c*c*dot(dir[j],dir[j])+pull[j]*w;a0[q]+=w*cq*cq*dot(dir[q],dir[q]);
    a1[p]+=w*cp*c*dot(dir[p],dir[j]);a1[j]+=w*c*cq*dot(dir[j],dir[q]);a2[p]+=w*cp*cq*dot(dir[p],dir[q]);
    g[p]+=w*cp*dot(dir[p],b);g[j]+=w*c*dot(dir[j],b);g[q]+=w*cq*dot(dir[q],b);}
   if(!closed)for(int j:{1,n-2}){const double h=gap[j==1?0:n-2];a0[j]+=(dir[j].x*dir[j].x+dir[j].z*dir[j].z)/(h*h*h);} // open ends leave along the old line
   for(int it=0;it<400;it++){double most=0;for(int k=0;k<n;k++){const int j=it&1?n-1-k:k;if(hi[j]<=0||a0[j]<=0)continue;double r=g[j]+a0[j]*o[j];
     if(closed||j>0)r+=a1[(j+n-1)%n]*o[(j+n-1)%n];if(closed||j>1)r+=a2[(j+n-2)%n]*o[(j+n-2)%n];r+=a1[j]*o[(j+1)%n]+a2[j]*o[(j+2)%n];
     const double t=std::max(0.0,std::min(hi[j],o[j]-1.7*r/a0[j]));most=std::max(most,std::fabs(t-o[j]));o[j]=t;}
    if(most<2e-4)break;}
   for(int i=0;i<=E;i++)if(loose[i]&&!(closed&&i==E)){const int at=node[i],j=start[i];if(o[j]<1e-3)continue;bent[at]=char(1+kind);cut[at]={corner[i].x*o[j],corner[i].z*o[j]};if(kind==0&&turned[i]>10&&o[j]>=hi[j]-1e-4)st.cappedCorners++;}
   for(int i=0;i<E;i++){Fair&f=fair[run[i]];const bool fwd=edges[run[i]].a==node[i];f.on=true;f.nA=corner[fwd?i:i+1];f.nZ=corner[fwd?i+1:i];f.o.resize(steps[i]+1);for(int k=0;k<=steps[i];k++)f.o[fwd?k:steps[i]-k]=o[(start[i]+k)%n];}}}
 // Desired shape per edge: point count and target offsets (curve + variation).
 struct Want{int count=0;bool wobble=false;std::vector<V2> lin,off;std::vector<double> s;};
 std::vector<Want> want(edges.size());std::vector<double> coarse(edges.size(),1.0);std::vector<char> noWobble(edges.size(),0);
 constexpr int kFine=48;struct Shape{std::vector<V2> p;std::vector<double> acc;double total=0;int wobble=-1;};std::vector<Shape> shape(edges.size());
 auto makeWant=[&](size_t ei){const Edge&e=edges[ei];Want&w=want[ei];w=Want{};
  const V2 A=wxz[e.a],Z=wxz[e.z];const double len=std::hypot(Z.x-A.x,Z.z-A.z);if(len<opt.minEdge||coarse[ei]>60)return;
  auto points=[&](double turned,double step){return std::min(opt.maxPoints,(int)(turned/(step*coarse[ei])+0.7));};
  const double side=roadSideOf(e)*(flip[ei]?-1:1);const V2 in{-(Z.z-A.z)/len*side,(Z.x-A.x)/len*side}; // toward the face it bends into
  if(e.kind<=1){const Fair&f=fair[ei];if(!f.on)return;Shape&c=shape[ei];
   // Wobble: low amplitude on the road's own edge, larger on the verge, toward the
   // road only; it starts and ends flat, so it adds no kink at the corners.
   const double amp=noWobble[ei]||!longit[ei]||len<3?0:var*(e.kind==0?0.08:0.3)*std::min(1.0,len*len/196);
   if(c.wobble!=(amp>0)){c.wobble=amp>0;c.p.resize(kFine+1);c.acc.assign(kFine+1,0);const int m=(int)f.o.size()-1;
    for(int i=0;i<=kFine;i++){const double s=double(i)/kFine,x=s*m;const int k=std::min(m-1,(int)x);const double t=x-k;
     auto at=[&](int q){return q<0?3*f.o[0]-3*f.o[1]+f.o[2]:q>m?3*f.o[m]-3*f.o[m-1]+f.o[m-2]:f.o[q];};const double y0=at(k-1),y1=at(k),y2=at(k+1),y3=at(k+2);
     double off=std::max(0.0,y1+0.5*t*(y2-y0+t*(2*y0-5*y1+4*y2-y3+t*(3*(y1-y2)+y3-y0))));
     if(amp>0){const double q=Noise(seed,A.x+(Z.x-A.x)*s,A.z+(Z.z-A.z)*s,14),bell=std::sin(3.14159265358979*s),wob=amp*0.5*(1+q)*bell*bell;off+=wob;st.maxWobble=std::max(st.maxWobble,wob);}
     c.p[i]={A.x+(Z.x-A.x)*s+(f.nA.x*(1-s)+f.nZ.x*s)*off,A.z+(Z.z-A.z)*s+(f.nA.z*(1-s)+f.nZ.z*s)*off};}
    double bend[kFine+1];for(int i=1;i<kFine;i++)bend[i]=turn(c.p[i-1],c.p[i],c.p[i+1]);bend[0]=bend[1];bend[kFine]=bend[kFine-1];c.total=0;for(int i=1;i<=kFine;i++)c.total+=(bend[i]+bend[i-1])/2;
    for(int i=1;i<=kFine;i++)c.acc[i]=c.acc[i-1]+(bend[i]+bend[i-1])/2+std::max(1e-9,0.15*c.total/kFine);}
   // Verge edges get a point per 1.5x the outline's turn step (they are seen from further away).
   w.count=points(c.total,opt.degreesPerPoint*(e.kind==0?1:1.5));if(w.count<=0)return;w.wobble=amp>0;
   for(int j=1;j<=w.count;j++){const double target=c.acc[kFine]*j/(w.count+1);int i=1;while(i<kFine&&c.acc[i]<target)i++;const double t=(target-c.acc[i-1])/(c.acc[i]-c.acc[i-1]);
    const V2 p{c.p[i-1].x+(c.p[i].x-c.p[i-1].x)*t,c.p[i-1].z+(c.p[i].z-c.p[i-1].z)*t};const double s=std::max(0.005,std::min(0.995,((p.x-A.x)*(Z.x-A.x)+(p.z-A.z)*(Z.z-A.z))/(len*len)));
    const double d=std::max(0.01,(p.x-A.x)*in.x+(p.z-A.z)*in.z); // the ledge beside the curve keeps a real width
    w.s.push_back(s);w.lin.push_back({A.x+(Z.x-A.x)*s,A.z+(Z.z-A.z)*s});w.off.push_back({in.x*d,in.z*d});}
   return;}
  // Boundaries and rows between road and road: a centripetal Catmull-Rom curve through the corners.
  const int pa=other(e.a,e.z,e.kind),pz=other(e.z,e.a,e.kind);
  // Inside one road texture only rows that run on smoothly at both ends (the
  // cross-section rows' longitudinal edges) bend; diagonals and cross edges stay.
  if(!along[ei]||(e.kind==3&&(!longit[ei]||pa<0||pz<0||len<3.0)))return;
  const V2 P0=pa>=0?wxz[pa]:V2{2*A.x-Z.x,2*A.z-Z.z},P3=pz>=0?wxz[pz]:V2{2*Z.x-A.x,2*Z.z-A.z};
  w.count=points(std::max(turn(P0,A,Z),turn(A,Z,P3)),opt.degreesPerPoint*1.5);if(w.count<=0)return;
  auto knot=[](V2 p,V2 q,double t){return t+std::max(1e-6,std::sqrt(std::hypot(q.x-p.x,q.z-p.z)));};
  const double t0=0,t1=knot(P0,A,t0),t2=knot(A,Z,t1),t3=knot(Z,P3,t2);
  auto lerp=[](V2 p,V2 q,double a,double b,double t){double r=(t-a)/(b-a);return V2{p.x+(q.x-p.x)*r,p.z+(q.z-p.z)*r};};
  auto curve=[&](double t){V2 a1=lerp(P0,A,t0,t1,t),a2=lerp(A,Z,t1,t2,t),a3=lerp(Z,P3,t2,t3,t);V2 b1=lerp(a1,a2,t0,t2,t),b2=lerp(a2,a3,t1,t3,t);return lerp(b1,b2,t1,t2,t);};
  for(int j=1;j<=w.count;j++){const double s=double(j)/(w.count+1);const V2 lin{A.x+(Z.x-A.x)*s,A.z+(Z.z-A.z)*s},c=curve(t1+(t2-t1)*s);double dx=c.x-lin.x,dz=c.z-lin.z;
   const double d=std::hypot(dx,dz),cp=0.25*len;if(d>cp){dx*=cp/d;dz*=cp/d;}w.lin.push_back(lin);w.off.push_back({dx,dz});w.s.push_back(s);}};
 for(size_t ei=0;ei<edges.size();ei++)makeWant(ei);
 // Outline and verge edges cut just the face they bend into (the host); the other
 // side stays whole and its texture runs on over the cut strip (a ledge), so banks
 // beside the edge cannot hold the curve back. Seams (-1) cut both.
 auto host=[&](int ei){const Edge&e=edges[ei];return e.kind==0?e.near:e.kind>1||!fair[ei].on?-1:flip[ei]?e.far:e.near;};
 auto giver=[&](int ei){const int h=host(ei);return h<0?-1:h==edges[ei].near?edges[ei].far:edges[ei].near;};
 // Local vertex ids of an edge's ends in a face (a->z order).
 auto ends=[&](int fi,const Edge&e,uint32_t&la,uint32_t&lz){bool fwd;const Face&f=faces[fi];int k=edgeCorner(f,e.a,e.z,fwd);int ka=fwd?k:(k+1)%3,kz=fwd?(k+1)%3:k;la=f.local[ka];lz=f.local[kz];};
 // Budgets: fewer than 2000 vertices per mesh (each distinct end pair in a
 // mesh gets its own copy), at most 65535 triangles. What the eye misses least
 // goes first: wobble, then coarser curves from the far verge to the outline
 // (every curve keeps its shape, with fewer points), and only then whole curves.
 for(int pass=0;pass<240;pass++){std::vector<uint32_t> add(nm,0);long long tris=0;std::vector<std::vector<int>> users(nm);
  for(size_t ei=0;ei<edges.size();ei++){if(!want[ei].count)continue;const Edge&e=edges[ei];uint32_t a0,z0,a1,z1;ends(e.near,e,a0,z0);ends(e.far,e,a1,z1);
   const bool strip=e.kind<=1;int m0=faces[e.near].mesh,m1=faces[e.far].mesh;add[m0]+=want[ei].count+(strip?flip[ei]?2:1:0);users[m0].push_back((int)ei);
   if(m1!=m0||a0!=a1||z0!=z1||strip){add[m1]+=want[ei].count+(strip?flip[ei]?1:2:0);if(m1!=m0)users[m1].push_back((int)ei);}tris+=2*want[ei].count+(strip?2:0);}
  // Whole model: at most about 2.5x the original triangles (memory, draw cost), never past the 16-bit limit.
  const long long limit=std::min<long long>(65000,(long long)(nf*2.5)+4000);
  std::vector<int> pool;bool global=nf+tris>limit;
  for(int mi=0;mi<nm;mi++)if(meshes[mi].vc+add[mi]>=1995)pool.insert(pool.end(),users[mi].begin(),users[mi].end());
  if(global)for(size_t ei=0;ei<edges.size();ei++)if(want[ei].count)pool.push_back((int)ei);
  if(pool.empty())break;
  std::sort(pool.begin(),pool.end());pool.erase(std::unique(pool.begin(),pool.end()),pool.end());
  // Tiers, first to last: wobble beyond the verge, curves beyond the verge, wobble
  // next to the road, rows inside a road texture, seams between road textures,
  // the verge, the outline. The second round (+10) drops whole curves. The verge is
 // up to two rings out: the outer triangle of its quads does not touch the road.
  auto rank=[&](int ei){const Edge&e=edges[ei];const bool nearRoad=e.kind==0||ring[e.near]<=2;if(want[ei].wobble)return nearRoad?2:0;
   const int tier=e.kind==0?6:e.kind==3?3:e.kind==2?4:nearRoad?5:1;static const double soft[7]={1,3,1,2.2,2.2,1.6,1.4};return coarse[ei]<soft[tier]?tier:tier+10;};
  int low=99;for(int ei:pool)low=std::min(low,rank(ei));
  for(int ei:pool){if(rank(ei)!=low)continue;if(low==0||low==2)noWobble[ei]=1;else coarse[ei]*=low>=10?1.5:1.2;makeWant(ei);}}
 // Concrete points: shrink toward the straight edge until each lies on a flat
 // original triangle around the edge (its own two first), height from it.
 struct Point{double x,z,y,s;};
 // Current corner positions: outline corners moved toward the road, on the
 // original road surface there; everything else where it was.
 std::vector<V2> cxz=wxz;std::vector<double> cy=wy,cutScale(wxz.size(),1.0),scale(edges.size(),1.0);
 std::vector<std::vector<int>> outlineAt(wxz.size());for(size_t i=0;i<edges.size();i++)if(edges[i].kind<=1&&along[i])for(int v:{edges[i].a,edges[i].z})if(!bent[v]||bent[v]==edges[i].kind+1)outlineAt[v].push_back((int)i);
 // The faces on the side a corner moves to: the road, or the verge's own.
 auto shifts=[&](int fi,int v){if(bent[v]==1)return faces[fi].road;if(bent[v]!=2)return false;const auto&r=fan.at(v);return std::find(r.begin(),r.end(),fi)!=r.end();};
 // A moved corner and the curve on both sides of it give way together, or the corner would stick out again.
 auto cornerScale=[&](int v){double r=cutScale[v];for(int ei:outlineAt[v])r=std::min(r,scale[ei]);return r;};
 auto placeCorner=[&](int v){cxz[v]=wxz[v];cy[v]=wy[v];const double r=bent[v]?cornerScale(v):0;if(r<=0)return;double dx=cut[v].x*r,dz=cut[v].z*r;
  for(int tries=0;tries<8;tries++,dx*=.5,dz*=.5){V2 q{(double)(float)(wxz[v].x+dx),(double)(float)(wxz[v].z+dz)};for(int f:vertFaces[v]){const Face&F=faces[f];if(shifts(f,v)&&flat(F)&&std::fabs(area(F))>1e-6&&inside(F,q)){cxz[v]=q;cy[v]=(double)(float)planeY(F,q);return;}}}};
 for(size_t v=0;v<wxz.size();v++)placeCorner((int)v);
 auto moved=[&](int v){return cxz[v].x!=wxz[v].x||cxz[v].z!=wxz[v].z;};
 std::vector<std::vector<Point>> plan(edges.size());
 auto build=[&](size_t ei){const Edge&e=edges[ei];const Want&w=want[ei];plan[ei].clear();if(!w.count||scale[ei]<=0)return;
  std::vector<int> cand{e.near,e.far};for(int v:{e.a,e.z})for(int f:vertFaces[v])if(f!=e.near&&f!=e.far)cand.push_back(f);
  std::sort(cand.begin()+2,cand.end());cand.erase(std::unique(cand.begin()+2,cand.end()),cand.end());
  const double ra=bent[e.a]==e.kind+1?cornerScale(e.a):scale[ei],rz=bent[e.z]==e.kind+1?cornerScale(e.z):scale[ei];
  for(int j=0;j<w.count;j++){V2 lin=w.lin[j];const double s=w.s[j],r=s<0.5?ra+(scale[ei]-ra)*2*s:scale[ei]+(rz-scale[ei])*(2*s-1);double dx=w.off[j].x*r,dz=w.off[j].z*r;const Face*host=nullptr;V2 p=lin;
   if(e.kind>=2){dx+=(cxz[e.a].x-wxz[e.a].x)*(1-s)+(cxz[e.z].x-wxz[e.z].x)*s;dz+=(cxz[e.a].z-wxz[e.a].z)*(1-s)+(cxz[e.z].z-wxz[e.z].z)*s;} // follow moved ends
   for(int tries=0;tries<8&&!host;tries++){V2 q{lin.x+dx,lin.z+dz};for(int f:cand){const Face&F=faces[f];if(flat(F)&&std::fabs(area(F))>1e-6&&inside(F,q)){p=q;host=&F;break;}}if(!host){dx*=.5;dz*=.5;}}
   double y=host?planeY(*host,p):wy[e.a]+(wy[e.z]-wy[e.a])*w.s[j];
   plan[ei].push_back({(double)(float)p.x,(double)(float)p.z,(double)(float)y,w.s[j]});}};
 for(size_t ei=0;ei<edges.size();ei++)build(ei);
 auto cuts=[&](int fi,int ei){const int h=host(ei);return h<0||h==fi;};
 // Polygon of a face: corners and the split points of its edges, in corner order.
 struct PV{V2 p;double y;int face,corner,edge,j;};
 auto polygon=[&](int fi){std::vector<PV> poly;const Face&f=faces[fi];
  for(int k=0;k<3;k++){{const int v=f.weld[k];const bool m=shifts(fi,v);poly.push_back({m?cxz[v]:wxz[v],m?cy[v]:wy[v],fi,k,-1,-1});}
   auto it=edgeOf.find(ekey(f.weld[k],f.weld[(k+1)%3]));if(it==edgeOf.end()||!cuts(fi,it->second))continue;int ei=it->second;const auto&pts=plan[ei];if(pts.empty())continue;
   bool fwd=edges[ei].a==f.weld[k];for(size_t q=0;q<pts.size();q++){size_t j=fwd?q:pts.size()-1-q;poly.push_back({{pts[j].x,pts[j].z},pts[j].y,fi,-1,ei,(int)j});}}
  return poly;};
 auto minAngle=[](V2 a,V2 b,V2 c){auto ang=[](V2 p,V2 q,V2 r){double ax=q.x-p.x,az=q.z-p.z,bx=r.x-p.x,bz=r.z-p.z;double l=std::hypot(ax,az)*std::hypot(bx,bz);if(l<1e-18)return 0.0;return std::acos(std::max(-1.0,std::min(1.0,(ax*bx+az*bz)/l)));};
  return std::min({ang(a,b,c),ang(b,c,a),ang(c,a,b)});};
 // The cut surface must stay within 4.5 cm of the original surface (sampled at
 // each new triangle's centroid and edge midpoints against the original
 // triangles `cand` around it).
 auto vicinity=[&](std::initializer_list<int> around){std::vector<int> cand;for(int fi:around){cand.push_back(fi);for(int k=0;k<3;k++)for(int g:vertFaces[faces[fi].weld[k]])cand.push_back(g);}
  std::sort(cand.begin(),cand.end());cand.erase(std::unique(cand.begin(),cand.end()),cand.end());return cand;};
 auto lies=[&](const PV&a,const PV&b,const PV&c,const std::vector<int>&cand){static const double W[4][3]={{.5,.5,0},{0,.5,.5},{.5,0,.5},{1/3.,1/3.,1/3.}};
  for(auto&w:W){const V2 p{a.p.x*w[0]+b.p.x*w[1]+c.p.x*w[2],a.p.z*w[0]+b.p.z*w[1]+c.p.z*w[2]};const double y=a.y*w[0]+b.y*w[1]+c.y*w[2];double best=1e30;
   for(int g:cand){const Face&G=faces[g];if(std::fabs(area(G))<1e-6||!inside(G,p))continue;double o=planeY(G,p);if(std::fabs(o-y)<std::fabs(best-y))best=o;}
   if(best>=1e29||std::fabs(best-y)>0.045)return false;} // off every nearby original triangle counts as off the surface
  return true;};
 auto surfaceOk=[&](const std::vector<PV>&poly,const std::vector<std::array<int,3>>&tri,std::initializer_list<int> around){const std::vector<int> cand=vicinity(around);
  for(auto&t:tri)if(!lies(poly[t[0]],poly[t[1]],poly[t[2]],cand))return false;
  return true;};
 // Best triangulation of a simple polygon (maximise the smallest angle, then
 // the angle sum; dynamic programming over valid diagonals). False if the
 // polygon is not simple or cannot be cut into triangles that all keep the
 // face's plan orientation. With `ground` only triangles that lie on the original
 // surface count: slower, for faces whose best-shaped cut leaves it.
 auto triangulate=[&](const std::vector<PV>&poly,double sign,std::vector<std::array<int,3>>&tri,double*worst,const std::vector<int>*ground=nullptr){tri.clear();const int m=(int)poly.size();
  auto P=[&](int i){return poly[i].p;};auto orient=[&](V2 a,V2 b,V2 c){return Cross(a,b,c)*sign;};
  auto hit=[&](V2 a,V2 b,V2 c,V2 d){double d1=orient(a,b,c),d2=orient(a,b,d),d3=orient(c,d,a),d4=orient(c,d,b);
   if(((d1>1e-12&&d2<-1e-12)||(d1<-1e-12&&d2>1e-12))&&((d3>1e-12&&d4<-1e-12)||(d3<-1e-12&&d4>1e-12)))return true;
   auto on=[&](V2 p,V2 q,V2 r,double o){return std::fabs(o)<=1e-12&&std::min(p.x,q.x)-1e-9<=r.x&&r.x<=std::max(p.x,q.x)+1e-9&&std::min(p.z,q.z)-1e-9<=r.z&&r.z<=std::max(p.z,q.z)+1e-9;};
   return on(a,b,c,d1)||on(a,b,d,d2)||on(c,d,a,d3)||on(c,d,b,d4);};
  for(int i=0;i<m;i++)for(int j=i+2;j<m;j++){if(i==0&&j==m-1)continue;if(hit(P(i),P((i+1)%m),P(j),P((j+1)%m)))return false;}
  std::vector<char> ok(size_t(m)*m,0);
  // Diagonal i->j starts into the polygon's interior at i (O'Rourke's InCone).
  auto inCone=[&](int i,int j){V2 a0=P((i+m-1)%m),a=P(i),a1=P((i+1)%m),b=P(j);
   if(orient(a,a1,a0)>=0)return orient(a,b,a0)>0&&orient(b,a,a1)>0;
   return !(orient(a,b,a1)>=0&&orient(b,a,a0)>=0);};
  for(int i=0;i<m;i++)for(int j=i+1;j<m;j++){bool v;
   if(j==i+1||(i==0&&j==m-1))v=true;
   else{v=inCone(i,j)&&inCone(j,i);for(int k=0;k<m&&v;k++){int k1=(k+1)%m;if(k==i||k==j||k1==i||k1==j)continue;if(hit(P(i),P(j),P(k),P(k1)))v=false;}}
   ok[size_t(i)*m+j]=ok[size_t(j)*m+i]=v;}
  struct Best{double lo=-1,sum=0;int k=-1;};std::vector<Best> best(size_t(m)*m);
  for(int i=0;i+1<m;i++){best[size_t(i)*m+i+1].lo=10;}
  for(int len=2;len<m;len++)for(int i=0;i+len<m;i++){int j=i+len;if(!ok[size_t(i)*m+j])continue;Best&b=best[size_t(i)*m+j];
   for(int k=i+1;k<j;k++){const Best&L=best[size_t(i)*m+k],&R=best[size_t(k)*m+j];if(L.lo<0||R.lo<0)continue;
    if(orient(P(i),P(k),P(j))<=1e-6)continue;double q=minAngle(P(i),P(k),P(j));double lo=std::min({L.lo,R.lo,q}),sum=L.sum+R.sum+q;
    if((lo>b.lo+1e-9||(std::fabs(lo-b.lo)<=1e-9&&sum>b.sum))&&(!ground||lies(poly[i],poly[k],poly[j],*ground))){b.lo=lo;b.sum=sum;b.k=k;}}}
  const Best&root=best[size_t(0)*m+m-1];if(root.lo<0||root.k<0)return false;
  std::vector<std::pair<int,int>> stack{{0,m-1}};
  while(!stack.empty()){auto [i,j]=stack.back();stack.pop_back();if(j-i<2)continue;int k=best[size_t(i)*m+j].k;tri.push_back({i,k,j});stack.push_back({i,k});stack.push_back({k,j});}
  if(worst)*worst=root.lo;return true;};
 // Faces touched by split edges or moved corners.
 auto split=[&](int fi){const Face&f=faces[fi];for(int k=0;k<3;k++){if(moved(f.weld[k])&&shifts(fi,f.weld[k]))return true;auto it=edgeOf.find(ekey(f.weld[k],f.weld[(k+1)%3]));if(it!=edgeOf.end()&&cuts(fi,it->second)&&!plan[it->second].empty())return true;}return false;};
 auto faceEdges=[&](int fi,std::vector<int>&out_){out_.clear();const Face&f=faces[fi];for(int k=0;k<3;k++){auto it=edgeOf.find(ekey(f.weld[k],f.weld[(k+1)%3]));if(it!=edgeOf.end()&&cuts(fi,it->second)&&!plan[it->second].empty())out_.push_back(it->second);}};
 std::vector<int> touched;for(size_t ei=0;ei<edges.size();ei++)if(!plan[ei].empty()){const int h=host((int)ei);touched.push_back(h>=0?h:edges[ei].near);if(h<0)touched.push_back(edges[ei].far);}
 for(size_t v=0;v<wxz.size();v++)if(moved((int)v))for(int f:vertFaces[v])if(shifts(f,(int)v))touched.push_back(f);
 std::sort(touched.begin(),touched.end());touched.erase(std::unique(touched.begin(),touched.end()),touched.end());
 std::vector<std::vector<std::array<int,3>>> faceTris(nf);std::vector<std::vector<PV>> facePoly(nf);
 // The strip pass needs the same score the validated single-face cut produced.
 std::vector<double> faceWorst(opt.mergePairs ? nf : 0);
 // Plan overlap of two triangles' interiors (touching is not overlap).
 auto overlap=[&](const V2 t[3],const V2 u[3]){auto sep=[&](const V2 x[3],const V2 y[3]){for(int k=0;k<3;k++){V2 p=x[k],q=x[(k+1)%3],r=x[(k+2)%3];double side=Cross(p,q,r)>0?1:-1;
    bool all=true;for(int i=0;i<3&&all;i++)if(Cross(p,q,y[i])*side>1e-6)all=false;if(all)return true;}return false;};
  return !sep(t,u)&&!sep(u,t);};
 auto corners=[&](int h,V2 out_[3]){for(int k=0;k<3;k++)out_[k]=wxz[faces[h].weld[k]];};
 // Strips: two faces of the same material in one mesh sharing an unsplit edge
 // (same corner vertices and colours) may be cut together. `join` builds their
 // common polygon across corner k of f; false when they do not belong together.
 std::vector<int> mate(nf,-1);std::vector<std::vector<PV>> mergedPoly(nf);std::vector<std::vector<std::array<int,3>>> mergedTris(nf);
 auto join=[&](int fi,int k,int&gi,std::vector<PV>&mp){const Face&f=faces[fi];int a=f.weld[k],b=f.weld[(k+1)%3];{auto it=edgeOf.find(ekey(a,b));if(it!=edgeOf.end()&&!plan[it->second].empty())return false;}
  auto it=edgeFaces.find(ekey(a,b));if(it==edgeFaces.end()||it->second.size()!=2)return false;gi=it->second[0]==fi?it->second[1]:it->second[0];
  if(gi==fi)return false;const Face&g=faces[gi];if(g.mesh!=f.mesh||(area(g)>0)!=(area(f)>0)||std::fabs(area(g))<1e-6)return false;
  if(memcmp(f.rec,g.rec,52)||memcmp(f.rec+70,g.rec+70,6))return false;
  bool fwdG;int kg=edgeCorner(g,a,b,fwdG);if(kg<0||fwdG)return false; // g runs b->a
  int ga=(kg+1)%3,gb=kg;if(g.local[ga]!=f.local[k]||g.local[gb]!=f.local[(k+1)%3])return false;
  if(memcmp(f.rec+52+k*4,g.rec+52+ga*4,4)||memcmp(f.rec+52+((k+1)%3)*4,g.rec+52+gb*4,4))return false;
  const std::vector<PV> pf=polygon(fi),pg=polygon(gi);
  auto at=[](const std::vector<PV>&p,int face,int corner){for(size_t i=0;i<p.size();i++)if(p[i].face==face&&p[i].corner==corner)return (int)i;return -1;};
  int i1=at(pf,fi,(k+1)%3),i0=at(pf,fi,k),j0=at(pg,gi,ga),j1=at(pg,gi,gb);if(i0<0||i1<0||j0<0||j1<0)return false;
  // f from corner k+1 around to corner k, then g strictly between its a and b corners.
  mp.clear();for(int i=i1;;i=(i+1)%(int)pf.size()){mp.push_back(pf[i]);if(i==i0)break;}
  for(int j=(j0+1)%(int)pg.size();j!=j1;j=(j+1)%(int)pg.size())mp.push_back(pg[j]);
  return true;};
 // A curve may cross the diagonal of its strip's quad: a face that cannot be cut
 // on its own is cut together with the neighbour that makes it work.
 auto pairUp=[&](int fi){if(mate[fi]>=0)return false;double best=0;int bestG=-1;std::vector<PV> poly;std::vector<std::array<int,3>> tri;
  for(int k=0;k<3;k++){int gi;std::vector<PV> mp;std::vector<std::array<int,3>> mt;double w=0;if(!join(fi,k,gi,mp)||mate[gi]>=0)continue;
   if(!triangulate(mp,area(faces[fi])>0?1:-1,mt,&w))continue;
   if(!surfaceOk(mp,mt,{fi,gi})){const std::vector<int> ground=vicinity({fi,gi});if(!triangulate(mp,area(faces[fi])>0?1:-1,mt,&w,&ground))continue;}
   if(w<=best)continue;best=w;bestG=gi;poly=mp;tri=mt;}
  if(bestG<0)return false;mate[fi]=bestG;mate[bestG]=fi;mergedPoly[fi]=poly;mergedTris[fi]=tri;mergedPoly[bestG].clear();mergedTris[bestG].clear();return true;};
 // A cut face must not cover any triangle around it (a point moved past a
 // neighbouring face would otherwise fold the cover at a shared corner).
 auto coverOk=[&](int fi,std::vector<int>&culprits){culprits.clear();V2 of[3],om[3];corners(fi,of);if(mate[fi]>=0)corners(mate[fi],om);
  const int own=mate[fi]<0?fi:mergedPoly[fi].empty()?mate[fi]:fi; // the half of a pair that holds its triangles
  std::vector<int> around;for(int k=0;k<3;k++)for(int h:vertFaces[faces[fi].weld[k]])if(h!=fi&&h!=mate[fi])around.push_back(h);
  std::sort(around.begin(),around.end());around.erase(std::unique(around.begin(),around.end()),around.end());
  bool ok=true;for(int h:around){V2 oh[3];corners(h,oh);if(std::fabs(area(faces[h]))<1e-6||overlap(of,oh)||(mate[fi]>=0&&overlap(om,oh)))continue; // overlapping originals (bridges, folds) are not ours to judge
   std::vector<std::array<V2,3>> mine,theirs;
   auto take=[&](int f,std::vector<std::array<V2,3>>&to){const int o=mate[f]<0?f:mergedPoly[f].empty()?mate[f]:f;const auto&poly=mate[f]<0?facePoly[o]:mergedPoly[o];for(auto&t:mate[f]<0?faceTris[o]:mergedTris[o])to.push_back({poly[t[0]].p,poly[t[1]].p,poly[t[2]].p});};
   take(own,mine);take(h,theirs);if(theirs.empty())theirs.push_back({oh[0],oh[1],oh[2]});
   bool hit=false;for(auto&a:mine){for(auto&b:theirs)if(overlap(a.data(),b.data())){hit=true;break;}if(hit)break;}
   if(hit){ok=false;if(!faceTris[h].empty()||mate[h]>=0)culprits.push_back(h);}}
  return ok;};
 // Ledge of an outline or verge edge: old edge, then the curve back (in
 // the cut face's corner order). Vertex tags: corner 0/1 = old end a/z, 2/3 = moved end a/z.
 std::vector<std::vector<PV>> ledgePoly(edges.size());std::vector<std::vector<std::array<int,3>>> ledgeTris(edges.size());
 auto ledge=[&](int ei){const Edge&e=edges[ei];auto&poly=ledgePoly[ei];auto&tri=ledgeTris[ei];poly.clear();tri.clear();const int h=host(ei),g=giver(ei);auto in=[&](int v){return h>=0&&moved(v)&&shifts(h,v);};if(h<0||(plan[ei].empty()&&!in(e.a)&&!in(e.z)))return true;
  bool fwd;edgeCorner(faces[h],e.a,e.z,fwd);const int c0=fwd?0:1,v0=fwd?e.a:e.z,v1=fwd?e.z:e.a;const auto&pts=plan[ei];
  poly.push_back({wxz[v0],wy[v0],g,c0,ei,-1});poly.push_back({wxz[v1],wy[v1],g,1-c0,ei,-1});if(in(v1))poly.push_back({cxz[v1],cy[v1],g,3-c0,ei,-1});
  for(size_t q=0;q<pts.size();q++){size_t j=fwd?pts.size()-1-q:q;poly.push_back({{pts[j].x,pts[j].z},pts[j].y,g,-1,ei,(int)j});}
  if(in(v0))poly.push_back({cxz[v0],cy[v0],g,2+c0,ei,-1});
  return triangulate(poly,area(faces[h])>0?1:-1,tri,nullptr)&&surfaceOk(poly,tri,{h});};
 // Validate. In a face that cannot be cut cleanly the curves give way step by
 // step: first the seams inside the road, then the verge, the outline last.
 {std::vector<char> dirty(nf,1),ledgeDirty(edges.size(),1);
 for(int iter=0;iter<40;iter++){std::vector<int> bad,badLedge;
  for(int fi:touched)if(dirty[fi]&&mate[fi]>=0){const int g=mate[fi];dirty[g]=1;mate[fi]=mate[g]=-1;mergedPoly[fi].clear();mergedPoly[g].clear();mergedTris[fi].clear();mergedTris[g].clear();}
  std::vector<int> alone;
  for(int fi:touched){if(!dirty[fi])continue;dirty[fi]=0;if(!split(fi)){facePoly[fi].clear();faceTris[fi].clear();continue;}facePoly[fi]=polygon(fi);
   if(!triangulate(facePoly[fi],area(faces[fi])>0?1:-1,faceTris[fi],opt.mergePairs?&faceWorst[fi]:nullptr)||!surfaceOk(facePoly[fi],faceTris[fi],{fi})){alone.push_back(fi);faceTris[fi].clear();}}
  for(int fi:alone)if(mate[fi]<0){const std::vector<int> ground=vicinity({fi});if(!triangulate(facePoly[fi],area(faces[fi])>0?1:-1,faceTris[fi],opt.mergePairs?&faceWorst[fi]:nullptr,&ground)&&!pairUp(fi))bad.push_back(fi);}
  {std::vector<int> culprits;for(int fi:touched){if(faceTris[fi].empty()&&mate[fi]<0)continue;if(!coverOk(fi,culprits)){bad.push_back(fi);bad.insert(bad.end(),culprits.begin(),culprits.end());}}}
  for(size_t ei=0;ei<edges.size();ei++)if(edges[ei].kind<=1&&ledgeDirty[ei]){ledgeDirty[ei]=0;if(!ledge((int)ei))badLedge.push_back((int)ei);}
  std::sort(bad.begin(),bad.end());bad.erase(std::unique(bad.begin(),bad.end()),bad.end());
  if(bad.empty()&&badLedge.empty())break;
  std::fill(ledgeDirty.begin(),ledgeDirty.end(),0);
  std::vector<int> es,vs_,around_,shrink=badLedge;for(int ei:badLedge)for(int v:{edges[ei].a,edges[ei].z})if(moved(v))vs_.push_back(v);
  for(int fi:bad){faceEdges(fi,es);auto tier=[&](int ei){return std::min(edges[ei].kind,2);};int top=0;for(int ei:es)top=std::max(top,tier(ei));
   for(int ei:es)if(iter>=30||tier(ei)==top)shrink.push_back(ei);
   if(top<=1||iter>=30)for(int k=0;k<3;k++)if(moved(faces[fi].weld[k])&&shifts(fi,faces[fi].weld[k])&&(iter>=30||bent[faces[fi].weld[k]]==top+1||es.empty()))vs_.push_back(faces[fi].weld[k]);}
  std::sort(shrink.begin(),shrink.end());shrink.erase(std::unique(shrink.begin(),shrink.end()),shrink.end());
  auto redo=[&](int ei){build(ei);dirty[edges[ei].near]=dirty[edges[ei].far]=1;ledgeDirty[ei]=1;};
  for(int ei:shrink){const bool seam=edges[ei].kind>=2;scale[ei]*=seam?0.5:0.8;if(scale[ei]<(seam?0.2:0.1)||iter>=30)scale[ei]=0;redo(ei);if(!seam)for(int v:{edges[ei].a,edges[ei].z})if(bent[v]==edges[ei].kind+1)around_.push_back(v);}
  for(int v:vs_){cutScale[v]=iter<30&&cutScale[v]>0.1?cutScale[v]*0.8:0;around_.push_back(v);}
  std::sort(around_.begin(),around_.end());around_.erase(std::unique(around_.begin(),around_.end()),around_.end());
  for(int v:around_){placeCorner(v);for(int ei:outlineAt[v])redo(ei);for(int f:vertFaces[v]){dirty[f]=1;for(int k=0;k<3;k++){auto it=edgeOf.find(ekey(faces[f].weld[k],faces[f].weld[(k+1)%3]));if(it!=edgeOf.end())ledgeDirty[it->second]=1;
   if(it!=edgeOf.end()&&edges[it->second].kind>=2&&!plan[it->second].empty())redo(it->second);}}}
  if(iter==39)return false;}}
 if(opt.mergePairs)for(int fi:touched){if(mate[fi]>=0||faceTris[fi].empty())continue;int bestG=-1;double bestGain=0.05;std::vector<PV> bestPoly;std::vector<std::array<int,3>> bestTri;
  const double sign=area(faces[fi])>0?1:-1,wf=faceWorst[fi];
  for(int k=0;k<3;k++){int gi;std::vector<PV> mp;std::vector<std::array<int,3>> mt;double wm=0;if(!join(fi,k,gi,mp)||mate[gi]>=0||!triangulate(mp,sign,mt,&wm))continue;
   const double wg=faceTris[gi].empty()?10:faceWorst[gi];
   double gain=wm-std::min(wf,wg);if(gain<=bestGain)continue;
   if(!surfaceOk(mp,mt,{fi,gi}))continue;
   bestGain=gain;bestG=gi;bestPoly=mp;bestTri=mt;}
  if(bestG>=0){mate[fi]=bestG;mate[bestG]=fi;mergedPoly[fi]=bestPoly;mergedTris[fi]=bestTri;st.mergedPairs++;}}
 // Count what is rounded.
 for(size_t ei=0;ei<edges.size();ei++){if(plan[ei].empty()){if(edges[ei].kind==0)st.straightEdges++;continue;}
  if(edges[ei].kind==0)st.roundedEdges++;else if(edges[ei].kind==3)st.interiorRounded++;else st.corridorRounded++;if(want[ei].wobble)st.wobbleEdges++;
  const Edge&e=edges[ei];V2 A=wxz[e.a],Z=wxz[e.z];for(auto&q:plan[ei])st.maxOffset=std::max(st.maxOffset,std::hypot(q.x-(A.x+(Z.x-A.x)*q.s),q.z-(A.z+(Z.z-A.z)*q.s)));}
 if(!st.roundedEdges)return false;
 for(size_t v=0;v<wxz.size();v++)if(bent[v]==1&&moved((int)v)){st.cutCorners++;st.maxCut=std::max(st.maxCut,std::hypot(cxz[v].x-wxz[v].x,cxz[v].z-wxz[v].z));}
 // Re-emit every mesh: original vertex/light prefix untouched, new vertices appended.
 std::vector<std::vector<int>> meshLedges(nm);for(size_t ei=0;ei<edges.size();ei++)if(!ledgeTris[ei].empty()){meshLedges[faces[giver((int)ei)].mesh].push_back((int)ei);st.ledges++;}
 // By texture: the game makes a new part at every change of it and has room for 50 per mesh. In edge order there were up to 74.
 for(auto&l:meshLedges)std::stable_sort(l.begin(),l.end(),[&](int a,int b){return U32(faces[giver(a)].rec+4)<U32(faces[giver(b)].rec+4);});
 std::vector<uint8_t> headers(in+ms,in+ss),tris,verts,lights;tris.reserve(size_t(nt)*76*2);
 uint32_t totalTris=0;
 for(int mi=0;mi<nm;mi++){const MeshInfo&m=meshes[mi];
  std::vector<uint8_t> vv(in+vs+m.vo,in+vs+m.vo+size_t(m.vc)*48),ll(in+ls+m.lo,in+ls+m.lo+size_t(m.vc)*4);
  std::map<std::tuple<int,int,uint32_t,uint32_t>,uint32_t> made; // (edge, point, local a, local z) -> local vertex
  uint32_t ntri=0;
  // Vertex id and colour of a polygon vertex as used by face `fi`'s record.
  auto vertexOf=[&](const PV&v,uint32_t&id,uint8_t col[4]){const Face&f=faces[v.face];const uint8_t*tr=f.rec;
   if(v.corner>=0&&v.edge<0){id=f.local[v.corner];memcpy(col,tr+52+v.corner*4,4);const int w=f.weld[v.corner];if(!moved(w)||!shifts(v.face,w))return;
    auto it=made.find(std::make_tuple(-1,0,id,0u));if(it==made.end()){uint8_t nvx[48];memcpy(nvx,&vv[size_t(id)*48],48);PutF32(nvx,(float)cxz[w].x);PutF32(nvx+4,(float)cy[w]);PutF32(nvx+8,(float)cxz[w].z);int32_t lv;memcpy(&lv,&ll[size_t(id)*4],4);
     const uint32_t nid=uint32_t(vv.size()/48);vv.insert(vv.end(),nvx,nvx+48);ll.insert(ll.end(),(uint8_t*)&lv,(uint8_t*)&lv+4);it=made.emplace(std::make_tuple(-1,0,id,0u),nid).first;st.addedVertices++;}
    id=it->second;return;}
   const Edge&e=edges[v.edge];bool fwd;int k=edgeCorner(f,e.a,e.z,fwd);int ka=fwd?k:(k+1)%3,kz=fwd?(k+1)%3:k;uint32_t la=f.local[ka],lz=f.local[kz];
   if(v.corner==0||v.corner==1){const int c=v.corner==0?ka:kz;id=f.local[c];memcpy(col,tr+52+c*4,4);return;} // ledge: old corner
   // Curve point, or a ledge's moved corner; on a ledge the ground texture runs on past the old edge.
   Point q;if(v.corner<0)q=plan[v.edge][v.j];else{const V2 A=wxz[e.a],Z=wxz[e.z];const double l2=(Z.x-A.x)*(Z.x-A.x)+(Z.z-A.z)*(Z.z-A.z);q={v.p.x,v.p.z,v.y,std::max(0.0,std::min(1.0,((v.p.x-A.x)*(Z.x-A.x)+(v.p.z-A.z)*(Z.z-A.z))/l2))};}
   const double s=q.s;double run=0,foot=0;int kc=3-ka-kz;const bool strip=v.face==giver(v.edge);if(strip){const V2 A=wxz[e.a],Z=wxz[e.z],C=wxz[f.weld[kc]];const double dx=Z.x-A.x,dy=wy[e.z]-wy[e.a],dz=Z.z-A.z,cx=C.x-A.x,cy_=wy[f.weld[kc]]-wy[e.a],cz=C.z-A.z,l2=dx*dx+dy*dy+dz*dz;
    foot=(cx*dx+cy_*dy+cz*dz)/l2;const double rx=cx-dx*foot,ry=cy_-dy*foot,rz=cz-dz*foot,far_=std::sqrt(rx*rx+ry*ry+rz*rz);run=far_>1e-3?std::min(1.0,std::hypot(q.x-A.x-dx*s,q.z-A.z-dz*s)/far_):0;}
   for(int ch=0;ch<4;ch++)col[ch]=(uint8_t)std::lround(tr[52+ka*4+ch]*(1-s)+tr[52+kz*4+ch]*s);
   auto key=std::make_tuple(v.edge,v.corner<0?v.j*2+strip:-v.corner,la,lz);auto it=made.find(key);
   if(it==made.end()){const uint8_t*va=&vv[size_t(la)*48];const uint8_t*vz=&vv[size_t(lz)*48];uint8_t nvx[48];memcpy(nvx,va,48);
    PutF32(nvx,(float)q.x);PutF32(nvx+4,(float)q.y);PutF32(nvx+8,(float)q.z);
    double nx=F32(va+12)*(1-s)+F32(vz+12)*s,ny=F32(va+16)*(1-s)+F32(vz+16)*s,nz=F32(va+20)*(1-s)+F32(vz+20)*s,nl=std::sqrt(nx*nx+ny*ny+nz*nz);
    if(nl>1e-12){nx/=nl;ny/=nl;nz/=nl;}PutF32(nvx+12,(float)nx);PutF32(nvx+16,(float)ny);PutF32(nvx+20,(float)nz);
    for(int c=24;c<32;c++)nvx[c]=(uint8_t)std::lround(va[c]*(1-s)+vz[c]*s);
    const uint8_t*vc=&vv[size_t(f.local[kc])*48];for(int c=32;c<48;c+=4){const double a=F32(va+c),z=F32(vz+c);PutF32(nvx+c,(float)(a*(1-s)+z*s-run*(F32(vc+c)-(a*(1-foot)+z*foot))));}
    int32_t lA,lZ;memcpy(&lA,&ll[size_t(la)*4],4);memcpy(&lZ,&ll[size_t(lz)*4],4);int32_t lv=(int32_t)std::lround(lA*(1-s)+lZ*s);
    uint32_t nid=uint32_t(vv.size()/48);vv.insert(vv.end(),nvx,nvx+48);ll.insert(ll.end(),(uint8_t*)&lv,(uint8_t*)&lv+4);it=made.emplace(key,nid).first;st.addedVertices++;}
   id=it->second;};
  for(uint32_t t=0;t<m.tc;t++){const uint8_t*tr=in+ts+m.to+size_t(t)*76;int fi=int((m.to/76)+t);
   const std::vector<PV>*poly=nullptr;const std::vector<std::array<int,3>>*cut=nullptr;
   if(mate[fi]>=0){if(mergedPoly[fi].empty())continue; // emitted with its mate
    poly=&mergedPoly[fi];cut=&mergedTris[fi];}
   else if(!faceTris[fi].empty()){poly=&facePoly[fi];cut=&faceTris[fi];}
   if(!poly){tris.insert(tris.end(),tr,tr+76);ntri++;continue;}
   int written=0;
   for(auto&c:*cut){uint8_t o[76];memcpy(o,tr,76);for(int q=0;q<3;q++){uint32_t id;uint8_t col[4];vertexOf((*poly)[c[q]],id,col);PutU16(o+64+q*2,(uint16_t)id);memcpy(o+52+q*4,col,4);}
    tris.insert(tris.end(),o,o+76);ntri++;written++;}
   st.addedTriangles+=written-(mate[fi]>=0?2:1);}
  for(int ei:meshLedges[mi]){const uint8_t*tr=faces[giver(ei)].rec;for(auto&c:ledgeTris[ei]){uint8_t o[76];memcpy(o,tr,76);for(int q=0;q<3;q++){uint32_t id;uint8_t col[4];vertexOf(ledgePoly[ei][c[q]],id,col);PutU16(o+64+q*2,(uint16_t)id);memcpy(o+52+q*4,col,4);}
    tris.insert(tris.end(),o,o+76);ntri++;st.addedTriangles++;}}
  if(vv.size()/48>=2000)return false;
  uint8_t*h=&headers[size_t(mi)*288];PutU32(h+12,(uint32_t)verts.size());PutU32(h+16,uint32_t(vv.size()/48));
  PutU32(h+36,uint32_t(totalTris*76));PutU32(h+40,ntri);PutU32(h+52,(uint32_t)lights.size());PutU32(h+256,0);
  totalTris+=ntri;verts.insert(verts.end(),vv.begin(),vv.end());lights.insert(lights.end(),ll.begin(),ll.end());}
 if(totalTris>65535)return false;
 const size_t shift=tris.size()+verts.size()+lights.size()-(size_t(nt)*76+size_t(nv)*52);
 out.clear();out.reserve(n+shift);out.insert(out.end(),in,in+48);out.insert(out.end(),headers.begin(),headers.end());
 out.insert(out.end(),in+ss,in+ts);out.insert(out.end(),tris.begin(),tris.end());out.insert(out.end(),verts.begin(),verts.end());
 out.insert(out.end(),lights.begin(),lights.end());out.insert(out.end(),in+end,in+n);
 PutU32(&out[8],U32(in+8)+uint32_t(shift));PutU32(&out[12],U32(in+12)+uint32_t(shift));
 PutU32(&out[20],uint32_t(verts.size()/48));PutU32(&out[32],totalTris);
 st.trianglesAfter=(int)totalTris;if(stats)*stats=st;return true;
}
}
#endif
