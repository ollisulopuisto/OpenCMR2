#ifndef OPENCMR2_BANK_ROUNDING_H
#define OPENCMR2_BANK_ROUNDING_H
// Rounded banks and verges beside the road (--bank-rounding). Visual only.
//
// A stage's ground is large flat triangles: a rock bank is one 45 degree face from the verge to a sharp top edge, in pieces
// ten metres long. `Shape` is a vertical offset over them, drawn by the same code as the rounded crests (RoadCrest::Displace),
// so trees, baked shadows and cars follow it and collision, route and physics never see it.
//
// Every original ground triangle becomes a cubic height patch (a Bezier triangle): it goes through its corners, leaves each
// with the slope of the ground around it, and along an edge depends on that edge alone, so neighbours meet exactly.
// The flattest ground at a corner counts most: a bank leaves the verge and meets the field above at their slope, an S with
// a soft foot and a round top, and does the bending itself. Nothing moves on the road or along its edge, along walls, open edges and folds too sharp to be earth. On ground flat enough to
// drive on it moves a few centimetres at most; on steep banks up to `steep`.
#include <cmath>
#include "RoadCrest.h"

namespace BankRounding {
struct Options{
 double flat=0.05,steep=0.30; // cap on the offset (metres), on drivable ground and on banks
 double reach=45;             // ground this far from the road is shaped (metres)
 double most=0.40;            // no point moves farther than this (metres)
 double wall=0.30;            // faces steeper than this (vertical part of the normal) are walls, not ground
 double crease=80;            // degrees; sharper folds are built, not earth
};
class Shape{
 // edge[k]: control heights over edge k -> k+1, near its start and its end. inner[k]: the middle's, as edge k wants it.
 struct Patch{double x[3],y[3],z[3],d,edge[3][2],inner[3];};
 std::vector<Patch> patches;std::unordered_map<uint64_t,std::vector<int>> cells;double most=0,limit=0.4;
 static constexpr double CELL=8;
 static uint64_t Key(long long x,long long z){return (uint64_t(x)<<32)^uint64_t(uint32_t(z));}
 static long long Cell(double v){return (long long)std::floor(v/CELL);}
public:
 bool Ready()const{return !patches.empty();}
 void Clear(){patches.clear();cells.clear();most=0;}
 size_t Patches()const{return patches.size();}
 double Most()const{return most;}
 // The offset of the ground at x, z on the level nearest to y; 0 where there is no moved ground within half a metre of y.
 double Fixed(double x,double y,double z)const{
  auto it=cells.find(Key(Cell(x),Cell(z)));if(it==cells.end())return 0;double best=0.5,o=0;
  for(int i:it->second){const Patch&p=patches[i];const double c=((p.x[1]-p.x[0])*(z-p.z[0])-(p.z[1]-p.z[0])*(x-p.x[0]))/p.d,a=((p.x[2]-p.x[1])*(z-p.z[1])-(p.z[2]-p.z[1])*(x-p.x[1]))/p.d,b=1-a-c;
   if(a<-1e-5||b<-1e-5||c<-1e-5)continue;const double off=std::fabs(a*p.y[0]+b*p.y[1]+c*p.y[2]-y);if(off>=best)continue;best=off;const double w[3]={a,b,c};
   const double ab=a*b,bc=b*c,ca=c*a,all=ab+bc+ca;o=all>1e-12?6*a*b*c*(ab*p.inner[0]+bc*p.inner[1]+ca*p.inner[2])/all:0;for(int k=0;k<3;k++){const double u=w[k],v=w[(k+1)%3];o+=3*u*v*(u*p.edge[k][0]+v*p.edge[k][1]);}}
  return limit*std::tanh(o/limit);} // edges and middle can add up on wide faces

 bool Build(const uint8_t*in,size_t n,const char*stage,const Options&opt={}){
  using namespace RoadCrest::detail;Clear();limit=std::max(1e-6,opt.most);for(const char*c=stage;c&&*c;c++)if(*c=='\\'||*c=='/')stage=c+1;
  const char*pattern=RoadRounding::RoadPattern(stage);Model m;if(!pattern||!m.Parse(in,n))return false;
  std::vector<std::string> names=RoadRounding::TextureNames(in,n);std::vector<char> slot(names.size());{std::regex rx(pattern,std::regex::icase|std::regex::optimize);for(size_t i=0;i<names.size();i++)slot[i]=std::regex_search(names[i],rx);}
  struct P{double x,y,z;};struct Face{int v[3];double gx,gz,up,area;bool road,ground,near;};std::vector<P> pts;std::vector<Face> faces;std::map<std::tuple<long long,long long,long long>,int> weld;
  for(auto&M:m.mesh){std::vector<int> local(M.vc);for(uint32_t i=0;i<M.vc;i++){const uint8_t*v=in+m.vs+size_t(M.v0+i)*48;const P p{F32(v),F32(v+4),F32(v+8)};if(!std::isfinite(p.x+p.y+p.z)||std::fabs(p.x)>1e6||std::fabs(p.z)>1e6)return false;
    auto it=weld.try_emplace(std::make_tuple(llround(p.x*1e3),llround(p.y*1e3),llround(p.z*1e3)),(int)pts.size());if(it.second)pts.push_back(p);local[i]=it.first->second;}
   for(uint32_t t=0;t<M.tc;t++){const uint8_t*r=in+m.ts+size_t(M.t0+t)*76;Face f;for(int k=0;k<3;k++){const uint32_t id=U16(r+64+k*2);if(id>=M.vc)return false;f.v[k]=local[id];}
    if(f.v[0]==f.v[1]||f.v[1]==f.v[2]||f.v[2]==f.v[0])continue;int32_t s;memcpy(&s,r+4,4);f.road=s>=0&&size_t(s)<slot.size()&&slot[s];
    const P&a=pts[f.v[0]],&b=pts[f.v[1]],&c=pts[f.v[2]];const double ux=b.x-a.x,uy=b.y-a.y,uz=b.z-a.z,vx=c.x-a.x,vy=c.y-a.y,vz=c.z-a.z,nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx,l=std::sqrt(nx*nx+ny*ny+nz*nz);
    f.area=l/2;f.up=l>1e-9?std::fabs(ny)/l:0;f.ground=f.up>=opt.wall&&std::fabs(ny)>1e-6;f.gx=f.ground?-nx/ny:0;f.gz=f.ground?-nz/ny:0;faces.push_back(f);}}
  auto ekey=[](int a,int b){return a<b?(uint64_t(a)<<32)|uint32_t(b):(uint64_t(b)<<32)|uint32_t(a);};
  struct Sides{int f[2]={-1,-1},n=0;};std::unordered_map<uint64_t,Sides> sides;for(size_t i=0;i<faces.size();i++)for(int k=0;k<3;k++){Sides&s=sides[ekey(faces[i].v[k],faces[i].v[(k+1)%3])];if(s.n<2)s.f[s.n]=(int)i;s.n++;}
  // Near the road: within `reach` of a road corner, by squares of a third of it.
  {const double q=opt.reach/3;std::unordered_map<uint64_t,char> close;auto at=[&](double v){return (long long)std::floor(v/q);};for(const Face&f:faces)if(f.road)for(int v:f.v){const long long x=at(pts[v].x),z=at(pts[v].z);if(close[Key(x,z)]==2)continue;close[Key(x,z)]=2;for(int i=-3;i<=3;i++)for(int k=-3;k<=3;k++)if(i*i+k*k<=10)close.emplace(Key(x+i,z+k),1);}
   for(Face&f:faces){f.near=false;for(int v:f.v)f.near=f.near||close.count(Key(at(pts[v].x),at(pts[v].z)));}}
  // Slope at every corner: the ground around it, by area and flatness.
  std::vector<double> gx(pts.size(),0),gz(pts.size(),0),ga(pts.size(),0);for(const Face&f:faces)if(f.ground){const double w=f.area*std::pow(f.up,10);for(int v:f.v){gx[v]+=f.gx*w;gz[v]+=f.gz*w;ga[v]+=w;}}
  for(size_t i=0;i<pts.size();i++)if(ga[i]>0){gx[i]/=ga[i];gz[i]/=ga[i];}
  const double fold=std::cos(opt.crease*3.14159265358979/180);
  auto steepness=[](const Face&f){return Smooth01((0.94-f.up)/0.16);}; // 0 at 20 degrees, 1 at 39
  auto movable=[&](uint64_t key,double&cap){const Sides&s=sides[key];if(s.n!=2)return false;const Face&f=faces[s.f[0]],&g=faces[s.f[1]];if(f.road||g.road||!f.ground||!g.ground||!f.near||!g.near)return false;
   const double dot=(1+f.gx*g.gx+f.gz*g.gz)*f.up*g.up;if(dot<fold)return false;cap=opt.flat+(opt.steep-opt.flat)*std::max(steepness(f),steepness(g));return true;};
  // Control heights over an edge: where the slope of either corner leads, against the straight edge. Both the same way lift its
  // middle by 3/4 of them; opposite ways make an S, 0.29 of them at its widest.
  auto controls=[&](int a,int b,double cap,double out[2]){const P&A=pts[a],&B=pts[b];const double dx=B.x-A.x,dy=B.y-A.y,dz=B.z-A.z,p=(gx[a]*dx+gz[a]*dz-dy)/3,q=(dy-gx[b]*dx-gz[b]*dz)/3;
   auto hold=[](double v,double l){return std::max(-l,std::min(l,v));};const double both=hold((p+q)/2,cap*4/3),s=hold((p-q)/2,cap*3.46);out[0]=both+s;out[1]=both-s;most=std::max(most,std::max(std::fabs(both)*0.75,std::fabs(s)*0.289));};
  for(const Face&f:faces){if(f.road||!f.ground||!f.near)continue;Patch p;bool any=false,moves[3];double caps[3]={0,0,0};
   for(int k=0;k<3;k++){const int a=f.v[k],b=f.v[(k+1)%3];double cap=0;p.edge[k][0]=p.edge[k][1]=0;p.x[k]=pts[a].x;p.y[k]=pts[a].y;p.z[k]=pts[a].z;
    moves[k]=movable(ekey(a,b),cap);if(!moves[k])continue;caps[k]=cap;controls(a,b,cap,p.edge[k]);
    for(double c:p.edge[k])any=any||std::fabs(c)>1e-3;}
   // Halfway along an edge the ground across it has the mean slope of its two corners, on both sides of the edge.
   double mean=0;for(auto&e:p.edge)mean+=(e[0]+e[1])/4;
   for(int k=0;k<3;k++){p.inner[k]=mean;if(!moves[k])continue;const int a=f.v[k],b=f.v[(k+1)%3],c=f.v[(k+2)%3];const P&A=pts[a],&B=pts[b],&C=pts[c];
    const double slope=((gx[a]+gx[b])*(C.x-(A.x+B.x)/2)+(gz[a]+gz[b])*(C.z-(A.z+B.z)/2))/2-(C.y-(A.y+B.y)/2),limit=std::max({caps[0],caps[1],caps[2]})*3.46;
    p.inner[k]=std::max(-limit,std::min(limit,(slope+1.125*(p.edge[k][0]+p.edge[k][1])-0.75*(p.edge[(k+1)%3][0]+p.edge[(k+2)%3][1]))/1.5));}
   p.d=(p.x[1]-p.x[0])*(p.z[2]-p.z[0])-(p.z[1]-p.z[0])*(p.x[2]-p.x[0]);if(!any||std::fabs(p.d)<1e-6)continue;
   const double x0=std::min({p.x[0],p.x[1],p.x[2]}),x1=std::max({p.x[0],p.x[1],p.x[2]}),z0=std::min({p.z[0],p.z[1],p.z[2]}),z1=std::max({p.z[0],p.z[1],p.z[2]});if(x1-x0>400||z1-z0>400)continue;
   for(long long x=Cell(x0-1e-3);x<=Cell(x1+1e-3);x++)for(long long z=Cell(z0-1e-3);z<=Cell(z1+1e-3);z++)cells[Key(x,z)].push_back((int)patches.size());patches.push_back(p);}
  return Ready();}
};
// Crests and banks as one field for RoadCrest::Displace; either may be missing.
struct Ground{
 const RoadCrest::Field*crest=nullptr;const Shape*bank=nullptr;
 bool Ready()const{return (crest&&crest->Ready())||(bank&&bank->Ready());}
 double Fixed(double x,double y,double z)const{return (crest?crest->Fixed(x,y,z):0)+(bank?bank->Fixed(x,y,z):0);}
 bool Banks()const{return bank&&bank->Ready();}
 RoadCrest::Field::Shares Split(double x,double y,double z)const{return {crest?crest->Fixed(x,y,z):0,bank?bank->Fixed(x,y,z):0};}
};
}
#endif
