#ifndef ROAD_PLAN_METRICS_H
#define ROAD_PLAN_METRICS_H
// Plan (top-down) comparison of the visible road before and after rounding:
// how far the new road surface reaches outside the original road (overshoot)
// and how much of the original road it gives up (narrowing). Test/probe code.
#pragma push_macro("rand")
#undef rand
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>
#include <vector>
#pragma pop_macro("rand")
namespace RoadPlan {
struct Tri{std::array<double,3> p[3];};
struct Metrics{
 std::vector<double> over,under; // metres, one per sample every ~0.25 m of outline (0 = not outside / not given up)
 std::vector<std::array<double,3>> outside; // sample positions that lie outside the original road
 double overArea=0,lostArea=0,roadArea=0,outline=0;
};
struct Grid{const std::vector<Tri>*t;std::map<std::pair<long,long>,std::vector<int>> cell;
 static long C(double v){return (long)std::floor(v/8);}
 explicit Grid(const std::vector<Tri>&tr):t(&tr){for(size_t i=0;i<tr.size();i++){double b[4];Box(tr[i],b);for(long x=C(b[0]);x<=C(b[1]);x++)for(long z=C(b[2]);z<=C(b[3]);z++)cell[{x,z}].push_back((int)i);}}
 static void Box(const Tri&t,double b[4]){b[0]=b[2]=1e30;b[1]=b[3]=-1e30;for(auto&p:t.p){b[0]=std::min(b[0],p[0]);b[1]=std::max(b[1],p[0]);b[2]=std::min(b[2],p[2]);b[3]=std::max(b[3],p[2]);}}
 std::vector<int> Near(const Tri&q)const{double b[4];Box(q,b);std::vector<int> r;for(long x=C(b[0]);x<=C(b[1]);x++)for(long z=C(b[2]);z<=C(b[3]);z++){auto it=cell.find({x,z});if(it!=cell.end())r.insert(r.end(),it->second.begin(),it->second.end());}
  std::sort(r.begin(),r.end());r.erase(std::unique(r.begin(),r.end()),r.end());return r;}
};
inline double Cross(const std::array<double,3>&a,const std::array<double,3>&b,double x,double z){return (b[0]-a[0])*(z-a[2])-(b[2]-a[2])*(x-a[0]);}
inline double Area(const Tri&t){return std::fabs(Cross(t.p[0],t.p[1],t.p[2][0],t.p[2][2]))/2;}
// Same level of a bridge: heights within 2 m.
inline bool Covers(const Tri&t,double x,double y,double z){double d=Cross(t.p[0],t.p[1],t.p[2][0],t.p[2][2]);if(std::fabs(d)<1e-9)return false;
 double w=Cross(t.p[0],t.p[1],x,z)/d,u=Cross(t.p[1],t.p[2],x,z)/d,v=Cross(t.p[2],t.p[0],x,z)/d;if(u<-1e-5||v<-1e-5||w<-1e-5)return false;
 return std::fabs(u*t.p[0][1]+v*t.p[1][1]+w*t.p[2][1]-y)<2;}
inline double ClipArea(const Tri&a,const Tri&b){ // area of a cut by b
 std::vector<std::pair<double,double>> poly;for(auto&p:a.p)poly.push_back({p[0],p[2]});double s=Cross(b.p[0],b.p[1],b.p[2][0],b.p[2][2])>0?1:-1;
 for(int k=0;k<3&&!poly.empty();k++){auto&p=b.p[k];auto&q=b.p[(k+1)%3];std::vector<std::pair<double,double>> n;
  for(size_t i=0;i<poly.size();i++){auto u=poly[i],v=poly[(i+1)%poly.size()];double du=Cross(p,q,u.first,u.second)*s,dv=Cross(p,q,v.first,v.second)*s;
   if(du>=0)n.push_back(u);if((du>=0)!=(dv>=0)){double t=du/(du-dv);n.push_back({u.first+(v.first-u.first)*t,u.second+(v.second-u.second)*t});}}
  poly.swap(n);}
 double r=0;for(size_t i=1;i+1<poly.size();i++)r+=(poly[i].first-poly[0].first)*(poly[i+1].second-poly[0].second)-(poly[i].second-poly[0].second)*(poly[i+1].first-poly[0].first);return std::fabs(r)/2;}
inline double MeanY(const Tri&t){return (t.p[0][1]+t.p[1][1]+t.p[2][1])/3;}
using Seg=std::pair<std::array<double,3>,std::array<double,3>>;
// Samples outline `s`; distance to outline `o` where the sample is not (over) /
// is (inside) covered by the road `g`.
inline std::vector<double> Samples(const std::vector<Seg>&s,const std::vector<Seg>&o,const Grid&g,bool outside,double&length,std::vector<std::array<double,3>>*where){
 std::map<std::pair<long,long>,std::vector<int>> cell;auto C=Grid::C;
 for(size_t i=0;i<o.size();i++)for(long x=C(std::min(o[i].first[0],o[i].second[0])-3);x<=C(std::max(o[i].first[0],o[i].second[0])+3);x++)for(long z=C(std::min(o[i].first[2],o[i].second[2])-3);z<=C(std::max(o[i].first[2],o[i].second[2])+3);z++)cell[{x,z}].push_back((int)i);
 std::vector<double> r;length=0;
 for(auto&e:s){double len=std::hypot(e.second[0]-e.first[0],e.second[2]-e.first[2]);length+=len;int n=std::max(1,(int)std::ceil(len/0.25));
  for(int j=0;j<n;j++){double t=(j+0.5)/n,x=e.first[0]+(e.second[0]-e.first[0])*t,y=e.first[1]+(e.second[1]-e.first[1])*t,z=e.first[2]+(e.second[2]-e.first[2])*t;
   bool in=false;auto it=g.cell.find({C(x),C(z)});if(it!=g.cell.end())for(int i:it->second)if(Covers((*g.t)[i],x,y,z)){in=true;break;}
   if(in==outside){r.push_back(0);continue;}
   double best=3;auto ic=cell.find({C(x),C(z)});if(ic!=cell.end())for(int i:ic->second){auto&a=o[i].first;auto&b=o[i].second;double dx=b[0]-a[0],dz=b[2]-a[2],l=dx*dx+dz*dz,u=l>0?std::max(0.0,std::min(1.0,((x-a[0])*dx+(z-a[2])*dz)/l)):0;
     if(std::fabs(a[1]+(b[1]-a[1])*u-y)>2)continue;best=std::min(best,std::hypot(x-a[0]-dx*u,z-a[2]-dz*u));}
   if(best<1e-4)best=0;r.push_back(best);if(where&&best>0)where->push_back({x,y,z});}}
 return r;}
inline Metrics Compare(const std::vector<Tri>&before,const std::vector<Tri>&after,const std::vector<Seg>&outBefore,const std::vector<Seg>&outAfter){
 Metrics m;Grid ga(before),gb(after);double lb=0;
 m.over=Samples(outAfter,outBefore,ga,true,lb,&m.outside);
 // Narrowing: how deep the new outline runs inside the original road.
 m.under=Samples(outAfter,outBefore,ga,false,m.outline,nullptr);
 double kept=0;for(auto&t:before)m.roadArea+=Area(t);
 for(auto&t:after){double a=Area(t),c=0;for(int i:ga.Near(t))if(std::fabs(MeanY(before[i])-MeanY(t))<6)c+=ClipArea(t,before[i]);c=std::min(c,a);m.overArea+=a-c;kept+=c;}
 m.lostArea=std::max(0.0,m.roadArea-kept);return m;}
inline double Quantile(std::vector<double> v,double q){if(v.empty())return 0;size_t i=std::min(v.size()-1,(size_t)(q*(v.size()-1)+0.5));std::nth_element(v.begin(),v.begin()+i,v.end());return v[i];}
}
#endif
