// Manual offline diagnostic, not a ctest: runs the game's crest rounding
// (game/RoadCrest.h) over owned original render models and route files that the
// caller extracted. No proprietary bytes here; never commit inputs/outputs.
//   road_crest_probe --route DIR [--out DIR] [--round V] [--window M] [--balance B] [--cap M] [--tolerance M] [--csv FILE] STAGE=FILE.c3d ...
// Reports the vertical offset distribution on the road (every 0.5 m of route,
// at the route line and both road edges), the peak per crest/dip, how closely the
// drawn mesh follows the smooth surface, and cracks/flips. A car driven along
// the route at road height reports what tyres and body are off by.
#include "RoadCrest.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <chrono>
using u8=uint8_t;
using namespace RoadRounding::detail;
static std::vector<u8> Read(const std::string&p){std::ifstream f(p,std::ios::binary);return std::vector<u8>((std::istreambuf_iterator<char>(f)),{});}
static double Q(std::vector<double> v,double q){if(v.empty())return 0;size_t i=std::min(v.size()-1,(size_t)(q*(v.size()-1)+0.5));std::nth_element(v.begin(),v.begin()+i,v.end());return v[i];}
struct Mesh3{std::vector<std::array<double,3>> p;std::vector<std::array<int,3>> t;};
static Mesh3 Load(const std::vector<u8>&b){Mesh3 r;RoadCrest::detail::Model m;if(!m.Parse(b.data(),b.size()))return r;for(uint32_t i=0;i<m.nv;i++){const u8*v=&b[m.vs+i*48];r.p.push_back({F32(v),F32(v+4),F32(v+8)});}
 for(auto&M:m.mesh)for(uint32_t t=0;t<M.tc;t++){const u8*q=&b[m.ts+(M.t0+t)*76];r.t.push_back({int(M.v0+U16(q+64)),int(M.v0+U16(q+66)),int(M.v0+U16(q+68))});}return r;}
static int Open(const Mesh3&m){std::map<std::pair<std::array<long long,3>,std::array<long long,3>>,int> e;auto k=[&](int i){return std::array<long long,3>{llround(m.p[i][0]*1e3),llround(m.p[i][1]*1e3),llround(m.p[i][2]*1e3)};};
 for(auto&t:m.t)for(int c=0;c<3;c++){auto a=k(t[c]),b=k(t[(c+1)%3]);if(a==b)continue;if(b<a)std::swap(a,b);e[{a,b}]++;}int n=0;for(auto&x:e)n+=x.second==1;return n;}
static double PlanArea(const Mesh3&m,bool abs_){double s=0;for(auto&t:m.t){auto&a=m.p[t[0]];auto&b=m.p[t[1]];auto&c=m.p[t[2]];double v=(b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0]);s+=abs_?std::fabs(v):v;}return s;}
struct Under{const Mesh3&m;std::unordered_map<uint64_t,std::vector<int>> g;static uint64_t K(long long x,long long z){return (uint64_t(x)<<32)^uint32_t(z);}
 explicit Under(const Mesh3&mm):m(mm){for(size_t i=0;i<m.t.size();i++){double x0=1e30,x1=-1e30,z0=1e30,z1=-1e30;for(int c:m.t[i]){x0=std::min(x0,m.p[c][0]);x1=std::max(x1,m.p[c][0]);z0=std::min(z0,m.p[c][2]);z1=std::max(z1,m.p[c][2]);}if(x1-x0>300||z1-z0>300)continue;for(long long x=(long long)std::floor(x0/8);x<=std::floor(x1/8);x++)for(long long z=(long long)std::floor(z0/8);z<=std::floor(z1/8);z++)g[K(x,z)].push_back((int)i);}}
 bool Y(double x,double near,double z,double&y)const{auto it=g.find(K((long long)std::floor(x/8),(long long)std::floor(z/8)));if(it==g.end())return false;bool any=false;for(int i:it->second){auto&a=m.p[m.t[i][0]];auto&b=m.p[m.t[i][1]];auto&c=m.p[m.t[i][2]];double d=(b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0]);if(std::fabs(d)<1e-9)continue;
   double w=((b[0]-a[0])*(z-a[2])-(b[2]-a[2])*(x-a[0]))/d,v=((x-a[0])*(c[2]-a[2])-(z-a[2])*(c[0]-a[0]))/d,u=1-v-w;if(u<-1e-5||v<-1e-5||w<-1e-5)continue;double q=u*a[1]+v*b[1]+w*c[1];if(!any||std::fabs(q-near)<std::fabs(y-near)){y=q;any=true;}}return any;}};
int main(int argc,char**argv){
 std::string routes,out,csv,scenery;std::vector<double> card,strip,sag,sink2;long cards=0,strips=0,zones=0,zoneFail=0;double shade=0,under=0;size_t zoneMax=0;int round=-1,fail=0;RoadCrest::Options opt;std::vector<double> all,edge,peaks,resid,kink0,kink1,body,bodyStep,travel,tyre,bare;double prevBody=0,cardOff=0;bool havePrev=false;double km=0,act=0;long tb=0,ta=0;double tmax=0;
 for(int i=1;i<argc;i++){auto is=[&](const char*k){return !strcmp(argv[i],k)&&i+1<argc;};
  if(is("--route")){routes=argv[++i];continue;}if(is("--out")){out=argv[++i];continue;}if(is("--round")){round=atoi(argv[++i]);continue;}if(is("--window")){opt.halfWindow=atof(argv[++i]);continue;}
  if(is("--tolerance")){opt.tolerance=atof(argv[++i]);continue;}
  if(is("--scenery")){scenery=argv[++i];continue;}
  if(is("--balance")){opt.balance=atof(argv[++i]);continue;}if(is("--cap")){opt.maxOffset=atof(argv[++i]);continue;}if(is("--csv")){csv=argv[++i];continue;}
  std::string arg=argv[i];auto eq=arg.find('=');if(eq==std::string::npos){fprintf(stderr,"expected STAGE=FILE\n");return 2;}std::string stage=arg.substr(0,eq),file=arg.substr(eq+1),base=file.substr(file.rfind('/')+1);
  auto in=Read(file),cat=Read(routes+"/"+base.substr(0,base.rfind('.'))+".cat");std::vector<double> rt=RoadCrest::RoutePoints(cat.data(),cat.size());
  auto t0=std::chrono::steady_clock::now();std::vector<u8> model=in,tmp,res;if(round>=0){RoadRounding::Options o;o.variation=round;if(RoadRounding::Apply(in.data(),in.size(),stage.c_str(),tmp,nullptr,o))model=tmp;}
  auto t1=std::chrono::steady_clock::now();RoadCrest::Field f;RoadCrest::Stats st;RoadCrest::Surface surf;bool ok=f.Build(in.data(),in.size(),stage.c_str(),rt,opt)&&RoadCrest::Displace(model.data(),model.size(),f,res,&st,opt,&surf);
  double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-t1).count();(void)t0;tmax=std::max(tmax,sec);if(!ok){printf("%-26s unchanged (route %zu points)\n",base.c_str(),rt.size()/2);continue;}
  std::vector<double> a,e,p,r,g0,g1;double on=0;Mesh3 mb=Load(model),ma=Load(res);Under ua(ma),uo(mb);double run=0;int sign=0;std::ofstream c;if(!csv.empty()){c.open(csv);c<<"s,x,z,ground,drawn,offset\n";}
  for(size_t k=0;k<f.Stations();k++){on+=f.Strength(k)>0.5;double d=f.StationOffset(k,0);a.push_back(std::fabs(d));for(bool right:{false,true})e.push_back(std::fabs(f.StationOffset(k,f.HalfWidth(k,right)*(right?1:-1))));
   int s=d>0?1:d<0?-1:0;if(s!=sign){if(run>0.005)p.push_back(run);run=0;sign=s;}run=std::max(run,std::fabs(d));
   auto q=f.StationPoint(k,0.1);double g=f.StationGround(k,0.1),y0,y1;if(uo.Y(q.x,g,q.z,y0)&&ua.Y(q.x,g,q.z,y1)){double want=y0+f.Fixed(q.x,y0,q.z);r.push_back(std::fabs(want-y1));g0.push_back(y0);g1.push_back(y1);if(c.is_open())c<<k*0.5<<','<<q.x<<','<<q.z<<','<<y0<<','<<y1<<','<<f.Fixed(q.x,y0,q.z)<<'\n';}}
  // Slope change between the metre before and the metre after a point: a facet corner shows in full, a rounded one hardly.
  for(size_t k=2;k+2<g0.size();k++){double q0=std::fabs(g0[k+2]-2*g0[k]+g0[k-2]),q1=std::fabs(g1[k+2]-2*g1[k]+g1[k-2]);if(q0<0.5){kink0.push_back(q0);kink1.push_back(q1);}}
  // A car on the road line: each hub one radius above the collision ground.
  for(size_t k=8;k+8<f.Stations();k+=1){auto c0=f.StationPoint(k,0),c1=f.StationPoint(k+1,0);double dx=c1.x-c0.x,dz=c1.z-c0.z,l=std::hypot(dx,dz);if(l<1e-6)continue;dx/=l;dz/=l;RoadCrest::CarPose p{c0.x,c0.z,dx,dz,{},0.35};bool on2=true;double gy[4];
   for(int w=0;w<4;w++){double a_=w<2?1.25:-1.25,s_=w%2?0.75:-0.75;p.wheel[w][0]=c0.x+dx*a_-dz*s_;p.wheel[w][2]=c0.z+dz*a_+dx*s_;on2=on2&&uo.Y(p.wheel[w][0],f.StationGround(k,0),p.wheel[w][2],gy[w])&&std::fabs(gy[w]-f.StationGround(k,0))<1;p.wheel[w][1]=gy[w]+0.35;}
   if(!on2)continue;auto o=RoadCrest::PlaceCar(surf,p);body.push_back(std::fabs(o.body));if(havePrev)bodyStep.push_back(std::fabs(o.body-prevBody));prevBody=o.body;havePrev=true;
   for(int w=0;w<4;w++){travel.push_back(std::fabs(o.wheel[w]));double y1;if(ua.Y(p.wheel[w][0],gy[w],p.wheel[w][2],y1)){tyre.push_back(std::fabs(gy[w]+o.body+o.wheel[w]-y1));bare.push_back(std::fabs(gy[w]-y1));}}}
  havePrev=false;
  std::string why;int ob=Open(mb),oa=Open(ma);double pa=PlanArea(ma,true),pb=PlanArea(mb,true),sa=PlanArea(ma,false),sb=PlanArea(mb,false);if(std::fabs(pa-pb)>1||std::fabs(sa-sb)>1)why+=" area";(void)ob;(void)oa;
  printf("%-26s %s %.1f km active %.0f%% offset p50 %.3f p95 %.3f p99 %.3f max %.3f edge p95 %.3f peaks %zu p50 %.3f p90 %.3f resid p95 %.4f max %.3f tris %d->%d +v %d coarse %d open %d->%d %.2fs%s\n",base.c_str(),why.empty()?"OK  ":"FAIL",a.size()*0.0005,100*on/a.size(),Q(a,.5),Q(a,.95),Q(a,.99),Q(a,1),Q(e,.95),p.size(),Q(p,.5),Q(p,.9),Q(r,.95),Q(r,1),st.trianglesBefore,st.trianglesAfter,st.addedVertices,st.coarseMeshes,ob,oa,sec,why.c_str());
  fail+=!why.empty();km+=a.size()*0.0005;act+=on*0.0005;tb+=st.trianglesBefore;ta+=st.trianglesAfter;auto add=[](std::vector<double>&t,const std::vector<double>&s){t.insert(t.end(),s.begin(),s.end());};add(all,a);add(edge,e);add(peaks,p);add(resid,r);
  // Offset under roadside scenery: camera-facing objects at their foot, world-space strips at their lowest vertices.
  if(!scenery.empty()){RoadCrest::Footing foot;for(const char*ext:{"obj","sht"}){auto b=Read(scenery+"/"+ext+"/"+base.substr(0,base.rfind('.'))+"."+ext);foot.Add(surf,b.data(),b.size());}
   for(const char*ext:{"obj","sht"}){auto b=Read(scenery+"/"+ext+"/"+base.substr(0,base.rfind('.'))+"."+ext);if(b.size()<48)continue;const int nm=U16(&b[26]),no=U16(&b[28]),ns=U16(&b[30]);const size_t ms=48,os=ms+size_t(nm+no)*288,vs=os+size_t(no)*160+size_t(ns)*136+size_t(U16(&b[40]))*28+size_t(U32(&b[32]))*76;
   for(int k=0;k<no;k++){const u8*o=&b[os+size_t(k)*160];const uint32_t mo=U32(o+12);if(mo>=size_t(no)*288)continue;const u8*mh=&b[ms+size_t(nm)*288+mo];const uint32_t vo=U32(mh+12),vc=U32(mh+16);if(vs+vo+size_t(vc)*48>b.size())continue;
    double lo=1e30;for(uint32_t v=0;v<vc;v++)lo=std::min(lo,(double)F32(&b[vs+vo+v*48+4]));
    if(U32(mh+0x30)&2){cards++;double x=(int32_t)U32(o+0x48)/65536.0,y=(int32_t)U32(o+0x4c)/65536.0+lo,z=(int32_t)U32(o+0x50)/65536.0;double d=std::fabs(f.Fixed(x,y,z));if(d>0)card.push_back(d);cardOff=std::max(cardOff,std::fabs(f.Fixed(x,y,z)-f.Fixed(x,y-lo,z)));} // the game asks at the object's own height
    else{strips++;double w=0;for(uint32_t v=0;v<vc;v++){const u8*q=&b[vs+vo+v*48];w=std::max(w,std::fabs(f.Fixed(F32(q),F32(q+4),F32(q+8))));}if(w>0)strip.push_back(w);
     // A card is straight between its corners: how far its foot leaves the moved ground in between.
     const size_t ts=os+size_t(no)*160+size_t(ns)*136+size_t(U16(&b[40]))*28,to=ts+U32(mh+36);double g=0,sunk=0;const uint32_t tc=U32(mh+40);if(to+size_t(tc)*76<=vs)for(uint32_t t=0;t<tc;t++)for(int c=0;c<3;c++){uint32_t i0=U16(&b[to+t*76+64+c*2]),i1=U16(&b[to+t*76+64+(c+1)%3*2]);if(i0>=vc||i1>=vc)continue;const u8*A=&b[vs+vo+i0*48],*B=&b[vs+vo+i1*48];double x0=F32(A),y0=F32(A+4),z0=F32(A+8),x1=F32(B),y1=F32(B+4),z1=F32(B+8),d,h;
      if(!surf.Under(x0,y0,z0,d,h)||y0-h>0.5||!surf.Under(x1,y1,z1,d,h)||y1-h>0.5)continue;double o0=foot.Offset(surf,x0,y0,z0),o1=foot.Offset(surf,x1,y1,z1);for(int q=0;q<=16;q++){double u=q/16.0,x=x0+(x1-x0)*u,y=y0+(y1-y0)*u,z=z0+(z1-z0)*u;if(!surf.Under(x,y,z,d,h)||std::fabs(y-h)>2)continue;double lift=o0*(1-u)+o1*u-d;g=std::max(g,std::min(lift,y-h+lift));sunk=std::max(sunk,-lift);}}
     if(g>0)sag.push_back(g);if(sunk>0)sink2.push_back(sunk);}}}}
  // The stage's baked shadows (.tre light zones), draped like the game does: height over the drawn ground.
  if(!scenery.empty()){auto b=Read(scenery+"/tre/"+base.substr(0,base.rfind('.'))+".tre");if(b.size()>50){const int nz=U16(&b[48]);size_t at=50+size_t(nz)*20;std::vector<std::vector<int>> counts(nz);for(int z=0;z<nz;z++)for(int k=0;k<U16(&b[50+z*20+2]);k++,at+=48)counts[z].push_back((int)U32(&b[at+40]));
    struct H{uint32_t t,v;};std::vector<H> hd;for(int z=0;z<nz;z++,at+=20)hd.push_back({U32(&b[at]),U32(&b[at+4])});std::vector<size_t> vo,to,lo;for(auto&h:hd){vo.push_back(at);at+=size_t(h.v)*48;}for(auto&h:hd){to.push_back(at);at+=size_t(h.t)*76;}for(auto&h:hd){lo.push_back(at);at+=size_t(h.v)*4;}
    for(int z=0;z<nz;z++){if(!hd[z].t)continue;std::vector<u8> v(&b[vo[z]],&b[vo[z]]+size_t(hd[z].v)*48),t(&b[to[z]],&b[to[z]]+size_t(hd[z].t)*76);std::vector<int32_t> l(hd[z].v);memcpy(l.data(),&b[lo[z]],l.size()*4);auto cn=counts[z];
     zones++;const bool done=RoadCrest::Drape(surf,v,t,l,cn);if(!done){bool need=false;for(size_t i=0;i<v.size();i+=48)need=need||surf.Fixed(F32(&v[i]),F32(&v[i+4]),F32(&v[i+8]))!=0;zoneFail+=need;}zoneMax=std::max(zoneMax,v.size()/48);
     for(size_t i=0;i<t.size();i+=76){double c[3]={0,0,0};for(int k=0;k<3;k++)for(int q=0;q<3;q++)c[q]+=F32(&v[size_t(U16(&t[i+64+k*2]))*48+q*4])/3;double y;if(ua.Y(c[0],c[1],c[2],y)&&std::fabs(c[1]-y)<1){const u8*a=&v[size_t(U16(&t[i+64]))*48],*e=&v[size_t(U16(&t[i+66]))*48],*g=&v[size_t(U16(&t[i+68]))*48];double ar=std::fabs((F32(e)-F32(a))*(F32(g+8)-F32(a+8))-(F32(e+8)-F32(a+8))*(F32(g)-F32(a)))/2;shade+=ar;if(c[1]<y)under+=ar;}}}}}
  if(!out.empty()){std::ofstream o(out+"/"+base,std::ios::binary);o.write((char*)res.data(),res.size());}}
 printf("TOTAL %.0f km (%.0f%% active): |offset| p50 %.4f p90 %.4f p95 %.4f p99 %.4f max %.4f m; road edges p95 %.4f max %.4f; per crest/dip (%zu) p50 %.4f p90 %.4f p99 %.4f; drawn-smooth p95 %.4f p99 %.4f max %.4f; triangles x%.2f; max %.2f s\nSLOPE CHANGE over 2 m, original -> drawn: p95 %.3f -> %.3f p99 %.3f -> %.3f p99.9 %.3f -> %.3f\n",km,100*act/std::max(km,1e-9),Q(all,.5),Q(all,.9),Q(all,.95),Q(all,.99),Q(all,1),Q(edge,.95),Q(edge,1),peaks.size(),Q(peaks,.5),Q(peaks,.9),Q(peaks,.99),Q(resid,.95),Q(resid,.99),Q(resid,1),double(ta)/std::max(1L,tb),tmax,Q(kink0,.95),Q(kink1,.95),Q(kink0,.99),Q(kink1,.99),Q(kink0,.999),Q(kink1,.999));
 printf("CAR on the road line: body offset p95 %.3f max %.3f, change per 0.5 m p99 %.4f max %.4f; wheel travel used p95 %.3f p99 %.3f max %.3f; tyre to drawn road p99 %.4f max %.4f (without draw offsets p95 %.4f p99 %.4f max %.4f)\n",Q(body,.95),Q(body,1),Q(bodyStep,.99),Q(bodyStep,1),Q(travel,.95),Q(travel,.99),Q(travel,1),Q(tyre,.99),Q(tyre,1),Q(bare,.95),Q(bare,.99),Q(bare,1));
 auto over=[](const std::vector<double>&v,double t){return (long)std::count_if(v.begin(),v.end(),[&](double x){return x>t;});};
 if(cards+strips)printf("SCENERY facing objects %ld: %zu in the band, over 1 cm %ld, 2 cm %ld, 5 cm %ld, max %.3f, foot error of the game's lookup %.3f; world-space strips %ld: %zu in the band, over 1 cm %ld, 2 cm %ld, 5 cm %ld, max %.3f\n",cards,card.size(),over(card,.01),over(card,.02),over(card,.05),Q(card,1),cardOff,strips,strip.size(),over(strip,.01),over(strip,.02),over(strip,.05),Q(strip,1));
 if(zones)printf("BAKED SHADOWS: %ld zones, %ld need the offset but could not be draped, largest %zu vertices; %.1f%% of their %.0f m2 under the drawn ground\n",zones,zoneFail,zoneMax,100*under/std::max(1.0,shade),shade);
 if(!sag.empty())printf("STRIP FEET against the moved ground: floating %zu, p95 %.3f max %.3f, over 1 cm %ld, 2 cm %ld; deeper in the ground than before %zu, p95 %.3f max %.3f, over 2 cm %ld, 5 cm %ld\n",sag.size(),Q(sag,.95),Q(sag,1),over(sag,.01),over(sag,.02),sink2.size(),Q(sink2,.95),Q(sink2,1),over(sink2,.02),over(sink2,.05));
 return fail?1:0;}
