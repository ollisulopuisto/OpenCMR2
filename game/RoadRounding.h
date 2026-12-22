#ifndef OPENCMR2_ROAD_ROUNDING_H
#define OPENCMR2_ROAD_ROUNDING_H
// Generic load-time road corner rounding (--roads round). Visual only.
//
// Works on any stage's original render model (temp.c3d) with no per-stage
// data: road triangles are found by their texture names (one game-wide
// pattern per country prefix), the road outline is the chain of welded edges
// between a road and a non-road triangle, and each outline edge is split into
// points on a centripetal Catmull-Rom curve through the chain. Both triangles
// on the edge are re-fanned to the same points, so road and ground stay
// stitched (no T-junction cracks). A new point never leaves the two original
// triangles of its edge (in plan) and takes its height from the original
// triangle plane it lies in, so the visible surface stays on the original
// ground: nothing that stands on it floats. Contact (HPC), FIN barriers, AI
// route and physics are never touched; only the render copy changes.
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
#pragma pop_macro("rand")

namespace RoadRounding {

struct Stats{
 int roadTriangles=0,outlineEdges=0,roundedEdges=0,straightEdges=0,skippedEdges=0;
 int addedVertices=0,addedTriangles=0;double maxOffset=0;
 int trianglesBefore=0,trianglesAfter=0;
};
struct Options{
 double degreesPerPoint=3.0; // one extra point per this much turn at the edge's ends
 int maxPoints=6;            // extra points per outline edge
 double minEdge=0.75;        // shorter outline edges stay straight (metres)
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
  {"ken","^rd_|^rdkn_"},
  {"jap","^(j_tm|jl_tm|t_[0-9]|tj_[0-9]|g_1|g_md)"},
  // Tarmac (collision surface 0), gravel G_ (15), mud road M_<digit>/M_so (20).
  {"uk","^(t_[0-9]|tl_|tlj_|tj_|t32t|t_m[0-9]|g2t_|tc_[0-9]|tsr_|g_|m_[0-9]|m_so)"},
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

// Rounds the road outline of `in` into `out`. False (out untouched) when the
// layout is not the plain ground-only stage layout, the stage has no road
// pattern or no road outline, or a limit would be exceeded.
inline bool Apply(const uint8_t*in,size_t n,const char*stage,std::vector<uint8_t>&out,Stats*stats=nullptr,Options opt={}){
 using namespace detail;
 Stats st;
 if(!in||n<48||n>64u*1024*1024||memcmp(in,"PP_F",4))return false;
 const char*pattern=RoadPattern(stage);if(!pattern)return false;
 const uint32_t nvflag=U32(in+16),nv=U32(in+20),nt=U32(in+32);
 const uint16_t nodes=U16(in+24),nm=U16(in+26),no=U16(in+28),ns=U16(in+30),nr=U16(in+38),np=U16(in+40);
 if(nodes||no||nvflag||nr||np||!nm||nv>200000||nt>200000)return false;
 const size_t ms=48,ss=ms+size_t(nm)*288,ts=ss+size_t(ns)*136,vs=ts+size_t(nt)*76,ls=vs+size_t(nv)*48,end=ls+size_t(nv)*4;
 if(end>n||U32(in+8)!=end||U32(in+12)<end||U32(in+12)>n)return false;
 // Road texture slots by name.
 std::vector<std::string> names=TextureNames(in,n);std::vector<char> roadSlot(names.size());
 {std::regex rx(pattern,std::regex::icase|std::regex::optimize);for(size_t i=0;i<names.size();i++)roadSlot[i]=std::regex_search(names[i],rx);}
 // Meshes must be contiguous, in order, inside their tables.
 struct MeshInfo{uint32_t vo,vc,to,tc,lo;};std::vector<MeshInfo> meshes(nm);
 {uint64_t vt=0,tt=0;for(int i=0;i<nm;i++){const uint8_t*m=in+ms+size_t(i)*288;MeshInfo mi{U32(m+12),U32(m+16),U32(m+36),U32(m+40),U32(m+52)};
  if(mi.vo!=vt*48||mi.to!=tt*76||mi.lo!=vt*4||mi.vc>=2000)return false;vt+=mi.vc;tt+=mi.tc;meshes[i]=mi;}
  if(vt!=nv||tt!=nt)return false;}
 // Faces with welded corners (positions quantised to 0.1 mm, like the offline recipe).
 struct Face{int mesh;uint32_t local[3];int weld[3];bool road;};
 std::vector<Face> faces;faces.reserve(nt);
 std::map<std::tuple<long long,long long,long long>,int> weldIndex;std::vector<V2> wxz;std::vector<double> wy;
 for(int mi=0;mi<nm;mi++){const MeshInfo&m=meshes[mi];
  for(uint32_t t=0;t<m.tc;t++){const uint8_t*tr=in+ts+m.to+size_t(t)*76;Face f;f.mesh=mi;
   int32_t slot;memcpy(&slot,tr+4,4);f.road=slot>=0&&size_t(slot)<roadSlot.size()&&roadSlot[slot];
   for(int k=0;k<3;k++){uint32_t id=U16(tr+64+k*2);if(id>=m.vc)return false;f.local[k]=id;
    const uint8_t*v=in+vs+m.vo+size_t(id)*48;float x=F32(v),y=F32(v+4),z=F32(v+8);
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return false;
    auto key=std::make_tuple(llround(x*1e4),llround(y*1e4),llround(z*1e4));
    auto it=weldIndex.find(key);if(it==weldIndex.end()){it=weldIndex.emplace(key,(int)wxz.size()).first;wxz.push_back({x,z});wy.push_back(y);}
    f.weld[k]=it->second;}
   st.roadTriangles+=f.road;faces.push_back(f);}}
 st.trianglesBefore=(int)faces.size();
 // Outline edges: exactly one road and one non-road triangle, both proper in plan.
 auto ekey=[](int a,int b){return a<b?(uint64_t(a)<<32)|uint32_t(b):(uint64_t(b)<<32)|uint32_t(a);};
 std::unordered_map<uint64_t,std::vector<int>> edgeFaces;
 auto area=[&](const Face&f){return Cross(wxz[f.weld[0]],wxz[f.weld[1]],wxz[f.weld[2]]);};
 for(int i=0;i<(int)faces.size();i++)for(int k=0;k<3;k++)edgeFaces[ekey(faces[i].weld[k],faces[i].weld[(k+1)%3])].push_back(i);
 struct Edge{int a,z,road,ground;};std::vector<Edge> outline;std::unordered_map<int,std::vector<int>> chain;
 for(auto&e:edgeFaces){if(e.second.size()!=2)continue;int f0=e.second[0],f1=e.second[1];
  if(faces[f0].road==faces[f1].road)continue;if(!faces[f0].road)std::swap(f0,f1);
  if(std::fabs(area(faces[f0]))<1e-6||std::fabs(area(faces[f1]))<1e-6)continue;
  // Opposite plan winding means the two triangles fold over each other.
  if((area(faces[f0])>0)!=(area(faces[f1])>0))continue;
  int a=int(e.first>>32),z=int(uint32_t(e.first));outline.push_back({a,z,f0,f1});chain[a].push_back(z);chain[z].push_back(a);}
 std::sort(outline.begin(),outline.end(),[](const Edge&p,const Edge&q){return p.a!=q.a?p.a<q.a:p.z<q.z;});
 st.outlineEdges=(int)outline.size();
 // Plan per edge: interior points (x,z,y) in the face-independent a->z direction.
 struct Point{double x,z,y,s;}; // s: linear parameter along a->z for attributes
 std::vector<std::vector<Point>> plan(outline.size());
 std::vector<int> faceEdge(faces.size(),-1);
 auto inside=[&](const Face&f,V2 p){double s0=Cross(wxz[f.weld[0]],wxz[f.weld[1]],p),s1=Cross(wxz[f.weld[1]],wxz[f.weld[2]],p),s2=Cross(wxz[f.weld[2]],wxz[f.weld[0]],p);
  const double e=-1e-9;return area(f)>0?(s0>=e&&s1>=e&&s2>=e):(s0<=-e&&s1<=-e&&s2<=-e);};
 auto planeY=[&](const Face&f,V2 p){V2 A=wxz[f.weld[0]],B=wxz[f.weld[1]],C=wxz[f.weld[2]];double d=Cross(A,B,C);
  double u=Cross(p,B,C)/d,v=Cross(A,p,C)/d,w=1-u-v;return u*wy[f.weld[0]]+v*wy[f.weld[1]]+w*wy[f.weld[2]];};
 auto flat=[&](const Face&f){double ax=wxz[f.weld[1]].x-wxz[f.weld[0]].x,ay=wy[f.weld[1]]-wy[f.weld[0]],az=wxz[f.weld[1]].z-wxz[f.weld[0]].z;
  double bx=wxz[f.weld[2]].x-wxz[f.weld[0]].x,by=wy[f.weld[2]]-wy[f.weld[0]],bz=wxz[f.weld[2]].z-wxz[f.weld[0]].z;
  double cx=ay*bz-az*by,cy=az*bx-ax*bz,cz=ax*by-ay*bx,full=std::sqrt(cx*cx+cy*cy+cz*cz);return full>0&&std::fabs(cy)>=0.3*full;};
 auto other=[&](int at,int not_){auto it=chain.find(at);if(it==chain.end()||it->second.size()!=2)return -1;return it->second[0]==not_?it->second[1]:it->second[0];};
 auto turn=[&](V2 p,V2 q,V2 r){double ax=q.x-p.x,az=q.z-p.z,bx=r.x-q.x,bz=r.z-q.z;double la=std::hypot(ax,az),lb=std::hypot(bx,bz);if(la<1e-9||lb<1e-9)return 0.0;
  double c=(ax*bx+az*bz)/(la*lb);return std::acos(std::max(-1.0,std::min(1.0,c)))*57.29577951308232;};
 // Fan of one face with `pts` inserted on its edge (corner index k -> k+1) must keep orientation.
 auto fanOk=[&](const Face&f,int k,const std::vector<V2>&pts){V2 a=wxz[f.weld[k]],z=wxz[f.weld[(k+1)%3]],o=wxz[f.weld[(k+2)%3]];double sign=area(f)>0?1:-1;
  V2 prev=a;for(size_t i=0;i<=pts.size();i++){V2 cur=i<pts.size()?pts[i]:z;if(Cross(prev,cur,o)*sign<=1e-9)return false;prev=cur;}return true;};
 auto edgeCorner=[&](const Face&f,int a,int z,bool&forward){for(int k=0;k<3;k++){if(f.weld[k]==a&&f.weld[(k+1)%3]==z){forward=true;return k;}if(f.weld[k]==z&&f.weld[(k+1)%3]==a){forward=false;return k;}}return -1;};
 for(size_t ei=0;ei<outline.size();ei++){const Edge&e=outline[ei];
  if(faceEdge[e.road]>=0||faceEdge[e.ground]>=0){st.skippedEdges++;continue;} // one split edge per face
  V2 A=wxz[e.a],Z=wxz[e.z];double len=std::hypot(Z.x-A.x,Z.z-A.z);
  int pa=other(e.a,e.z),pz=other(e.z,e.a);
  V2 P0=pa>=0?wxz[pa]:V2{2*A.x-Z.x,2*A.z-Z.z},P3=pz>=0?wxz[pz]:V2{2*Z.x-A.x,2*Z.z-A.z};
  double ang=std::max(turn(P0,A,Z),turn(A,Z,P3));
  int count=len<opt.minEdge?0:std::min(opt.maxPoints,(int)std::ceil(ang/opt.degreesPerPoint-1e-9));
  if(count<=0){st.straightEdges++;continue;}
  // Centripetal Catmull-Rom (alpha 0.5) through P0,A,Z,P3, sampled on A..Z.
  auto knot=[](V2 p,V2 q,double t){return t+std::max(1e-6,std::sqrt(std::hypot(q.x-p.x,q.z-p.z)));};
  double t0=0,t1=knot(P0,A,t0),t2=knot(A,Z,t1),t3=knot(Z,P3,t2);
  auto lerp=[](V2 p,V2 q,double a,double b,double t){double w=(t-a)/(b-a);return V2{p.x+(q.x-p.x)*w,p.z+(q.z-p.z)*w};};
  auto curve=[&](double t){V2 a1=lerp(P0,A,t0,t1,t),a2=lerp(A,Z,t1,t2,t),a3=lerp(Z,P3,t2,t3,t);V2 b1=lerp(a1,a2,t0,t2,t),b2=lerp(a2,a3,t1,t3,t);return lerp(b1,b2,t1,t2,t);};
  const Face&road=faces[e.road],&ground=faces[e.ground];
  std::vector<Point> pts;bool ok=true;
  for(int j=1;j<=count&&ok;j++){double s=double(j)/(count+1);V2 lin{A.x+(Z.x-A.x)*s,A.z+(Z.z-A.z)*s};V2 c=curve(t1+(t2-t1)*s);
   double dx=c.x-lin.x,dz=c.z-lin.z,d=std::hypot(dx,dz),cap=0.25*len;if(d>cap){dx*=cap/d;dz*=cap/d;}
   // Shrink toward the straight edge until the point is in one of the edge's triangles.
   V2 p=lin;const Face*host=nullptr;
   // Steep triangles (banks, walls) never host a moved point: on them a
   // tiny plan shift is a large height change.
   for(int tries=0;tries<8;tries++){V2 q{lin.x+dx,lin.z+dz};if(flat(road)&&inside(road,q)){p=q;host=&road;break;}if(flat(ground)&&inside(ground,q)){p=q;host=&ground;break;}dx*=.5;dz*=.5;}
   if(!host)p=lin;
   double y=host?planeY(*host,p):wy[e.a]+(wy[e.z]-wy[e.a])*s;
   // Exactly representable as the float32 both triangles will share.
   pts.push_back({(double)(float)p.x,(double)(float)p.z,(double)(float)y,s});}
  // Both fans must keep their orientation; otherwise this edge stays straight.
  for(const Face*f:{&road,&ground}){bool fwd;int k=edgeCorner(*f,e.a,e.z,fwd);if(k<0){ok=false;break;}
   std::vector<V2> seq;for(auto&q:pts)seq.push_back({q.x,q.z});if(!fwd)std::reverse(seq.begin(),seq.end());if(!fanOk(*f,k,seq))ok=false;}
  if(!ok){st.skippedEdges++;continue;}
  for(auto&q:pts)st.maxOffset=std::max(st.maxOffset,std::hypot(q.x-(A.x+(Z.x-A.x)*q.s),q.z-(A.z+(Z.z-A.z)*q.s)));
  plan[ei]=std::move(pts);faceEdge[e.road]=faceEdge[e.ground]=(int)ei;st.roundedEdges++;}
 // Per-mesh vertex limit (the uploader takes fewer than 2000): drop edges touching full meshes.
 for(int pass=0;pass<8;pass++){std::vector<uint32_t> add(nm,0);
  for(size_t ei=0;ei<outline.size();ei++)if(!plan[ei].empty()){const Edge&e=outline[ei];add[faces[e.road].mesh]+=plan[ei].size();if(faces[e.ground].mesh!=faces[e.road].mesh)add[faces[e.ground].mesh]+=plan[ei].size();}
  bool over=false;for(int mi=0;mi<nm;mi++)if(meshes[mi].vc+add[mi]>=2000){over=true;
   for(size_t ei=0;ei<outline.size();ei++){const Edge&e=outline[ei];if(!plan[ei].empty()&&(faces[e.road].mesh==mi||faces[e.ground].mesh==mi)){plan[ei].clear();faceEdge[e.road]=faceEdge[e.ground]=-1;st.roundedEdges--;st.skippedEdges++;}}}
  if(!over)break;}
 if(!st.roundedEdges)return false;
 // Re-emit every mesh: original vertex/light prefix untouched, new vertices appended.
 std::vector<uint8_t> headers(in+ms,in+ss),tris,verts,lights;tris.reserve(size_t(nt)*76*2);
 uint32_t totalTris=0;
 for(int mi=0;mi<nm;mi++){const MeshInfo&m=meshes[mi];
  std::vector<uint8_t> vv(in+vs+m.vo,in+vs+m.vo+size_t(m.vc)*48),ll(in+ls+m.lo,in+ls+m.lo+size_t(m.vc)*4);
  std::map<std::pair<size_t,int>,uint32_t> made; // (edge, point) -> local vertex
  uint32_t ntri=0;
  for(uint32_t t=0;t<m.tc;t++){const uint8_t*tr=in+ts+m.to+size_t(t)*76;int fi=0;
   // faces are in mesh order; recover the face index
   fi=int((m.to/76)+t);const Face&f=faces[fi];int ei=faceEdge[fi];
   if(ei<0||plan[ei].empty()){tris.insert(tris.end(),tr,tr+76);ntri++;continue;}
   const Edge&e=outline[ei];bool fwd;int k=edgeCorner(f,e.a,e.z,fwd);
   // Local ids/attributes of the edge's ends in this mesh, in a->z order.
   int ka=fwd?k:(k+1)%3,kz=fwd?(k+1)%3:k;uint32_t la=f.local[ka],lz=f.local[kz];
   std::vector<uint32_t> ids;
   for(size_t j=0;j<plan[ei].size();j++){auto key=std::make_pair(size_t(ei),int(j));auto it=made.find(key);
    if(it==made.end()){const Point&q=plan[ei][j];const uint8_t*va=&vv[size_t(la)*48];const uint8_t*vz=&vv[size_t(lz)*48];uint8_t nvx[48];memcpy(nvx,va,48);double s=q.s;
     PutF32(nvx,(float)q.x);PutF32(nvx+4,(float)q.y);PutF32(nvx+8,(float)q.z);
     double nx=F32(va+12)*(1-s)+F32(vz+12)*s,ny=F32(va+16)*(1-s)+F32(vz+16)*s,nz=F32(va+20)*(1-s)+F32(vz+20)*s,nl=std::sqrt(nx*nx+ny*ny+nz*nz);
     if(nl>1e-12){nx/=nl;ny/=nl;nz/=nl;}PutF32(nvx+12,(float)nx);PutF32(nvx+16,(float)ny);PutF32(nvx+20,(float)nz);
     for(int c=24;c<32;c++)nvx[c]=(uint8_t)std::lround(va[c]*(1-s)+vz[c]*s);
     for(int c=32;c<48;c+=4)PutF32(nvx+c,(float)(F32(va+c)*(1-s)+F32(vz+c)*s));
     int32_t lA,lZ;memcpy(&lA,&ll[size_t(la)*4],4);memcpy(&lZ,&ll[size_t(lz)*4],4);int32_t lv=(int32_t)std::lround(lA*(1-s)+lZ*s);
     uint32_t id=uint32_t(vv.size()/48);vv.insert(vv.end(),nvx,nvx+48);ll.insert(ll.end(),(uint8_t*)&lv,(uint8_t*)&lv+4);it=made.emplace(key,id).first;st.addedVertices++;}
    ids.push_back(it->second);}
   if(!fwd)std::reverse(ids.begin(),ids.end());
   // Fan (corner k) -> points -> (corner k+1), all to the opposite corner.
   std::vector<uint32_t> seq;seq.push_back(f.local[k]);seq.insert(seq.end(),ids.begin(),ids.end());seq.push_back(f.local[(k+1)%3]);
   std::vector<double> sAlong;sAlong.push_back(0);for(size_t j=0;j<plan[ei].size();j++)sAlong.push_back(fwd?plan[ei][j].s:1-plan[ei][plan[ei].size()-1-j].s);sAlong.push_back(1);
   for(size_t j=0;j+1<seq.size();j++){uint8_t o[76];memcpy(o,tr,76);uint16_t idv[3];uint8_t col[3][4];
    double w[2]={sAlong[j],sAlong[j+1]};uint32_t v2[2]={seq[j],seq[j+1]};
    for(int c=0;c<3;c++){int src=(k+c)%3;
     if(c<2){idv[c]=(uint16_t)v2[c];for(int ch=0;ch<4;ch++)col[c][ch]=(uint8_t)std::lround(tr[52+k*4+ch]*(1-w[c])+tr[52+((k+1)%3)*4+ch]*w[c]);}
     else{idv[c]=(uint16_t)f.local[src];memcpy(col[c],tr+52+src*4,4);}}
    // Write back in the original corner order (corner k stays first slot k).
    uint16_t outIds[3];uint8_t outCol[3][4];
    for(int c=0;c<3;c++){int slot=(k+c)%3;outIds[slot]=idv[c];memcpy(outCol[slot],col[c],4);}
    for(int c=0;c<3;c++){PutU16(o+64+c*2,outIds[c]);memcpy(o+52+c*4,outCol[c],4);}
    tris.insert(tris.end(),o,o+76);ntri++;st.addedTriangles++;}
   st.addedTriangles--; // the original triangle was replaced
  }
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
