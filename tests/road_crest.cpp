// Rounded road crests and dips (game/RoadCrest.h) on a synthetic stage: a
// straight road with a sharp crest and a sharp dip, verges on both sides, split
// across two meshes. No game data.
#include "RoadCrest.h"
#include <cmath>
#include <cstdio>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
using u8=std::uint8_t;
static void put32(std::vector<u8>&b,size_t o,uint32_t v){memcpy(&b[o],&v,4);}
static void putf(std::vector<u8>&b,size_t o,float v){memcpy(&b[o],&v,4);}
static uint32_t get32(const std::vector<u8>&b,size_t o){uint32_t v;memcpy(&v,&b[o],4);return v;}
static float getf(const std::vector<u8>&b,size_t o){float v;memcpy(&v,&b[o],4);return v;}
// Rows every 10 m along x; road 8 m wide at z -4..4, near verge to 8, far ground to 16.
static const double Z[]={-16,-8,-4,4,8,16};static const int COLS=6,ROWS=21;
static double Profile(double x){return x<70?0.05*x:x<130?3.5-0.05*(x-70):0.5+0.08*(x-130);} // crest at 70, dip at 130
static std::vector<u8> Build(double camber=0.02){
 struct M{std::vector<float> v;std::vector<int> t,tex;}m[2];
 auto vid=[&](M&q,int i,int c){double x=i*10,z=Z[c],y=Profile(x)+camber*z;for(size_t k=0;k<q.v.size()/3;k++)if(q.v[k*3]==(float)x&&q.v[k*3+2]==(float)z)return (int)k;q.v.push_back((float)x);q.v.push_back((float)y);q.v.push_back((float)z);return (int)q.v.size()/3-1;};
 for(int i=0;i+1<ROWS;i++)for(int c=0;c+1<COLS;c++){const bool road=c==2;M&q=m[road?0:1];int a=vid(q,i,c),b=vid(q,i,c+1),d=vid(q,i+1,c),e=vid(q,i+1,c+1);q.t.insert(q.t.end(),{a,b,d,b,e,d});q.tex.push_back(road?0:1);q.tex.push_back(road?0:1);}
 uint32_t nv=0,nt=0;for(auto&q:m){nv+=q.v.size()/3;nt+=q.t.size()/3;}
 size_t ms=48,ss=ms+2*288,ts=ss+136,vs=ts+nt*76,ls=vs+nv*48,end=ls+nv*4;std::vector<u8> b(end+4*260,0);memcpy(&b[0],"PP_F",4);put32(b,8,(uint32_t)end);put32(b,12,(uint32_t)(end+260));put32(b,20,nv);put32(b,32,nt);b[26]=2;b[30]=1;
 strcpy((char*)&b[end+260],"T_1a");strcpy((char*)&b[end+520],"Gr_1a");uint32_t vo=0,to=0;
 for(int i=0;i<2;i++){size_t h=ms+i*288;uint32_t vc=m[i].v.size()/3,tc=m[i].t.size()/3;put32(b,h+12,vo*48);put32(b,h+16,vc);put32(b,h+36,to*76);put32(b,h+40,tc);put32(b,h+52,vo*4);
  for(uint32_t k=0;k<vc;k++){size_t o=vs+(vo+k)*48;for(int c=0;c<3;c++)putf(b,o+c*4,m[i].v[k*3+c]);putf(b,o+16,1);b[o+24]=200;putf(b,o+32,m[i].v[k*3]*.1f);putf(b,o+36,m[i].v[k*3+2]*.1f);put32(b,ls+(vo+k)*4,1000+(uint32_t)m[i].v[k*3]);}
  for(uint32_t k=0;k<tc;k++){size_t o=ts+(to+k)*76;put32(b,o+4,m[i].tex[k]);for(int c=0;c<3;c++){b[o+52+c*4]=100;uint16_t id=(uint16_t)m[i].t[k*3+c];memcpy(&b[o+64+c*2],&id,2);}}vo+=vc;to+=tc;}
 return b;}
struct Parsed{std::vector<std::array<double,3>> p;std::vector<std::array<int,3>> t;};
static Parsed Parse(const std::vector<u8>&b){Parsed r;RoadCrest::detail::Model m;if(!m.Parse(b.data(),b.size()))return r;for(uint32_t i=0;i<m.nv;i++)r.p.push_back({getf(b,m.vs+i*48),getf(b,m.vs+i*48+4),getf(b,m.vs+i*48+8)});
 for(auto&M:m.mesh)for(uint32_t t=0;t<M.tc;t++){uint16_t id[3];memcpy(id,&b[m.ts+(M.t0+t)*76+64],6);r.t.push_back({int(M.v0+id[0]),int(M.v0+id[1]),int(M.v0+id[2])});}return r;}
static bool Height(const Parsed&q,double x,double z,double&y){for(auto&t:q.t){auto&a=q.p[t[0]];auto&b=q.p[t[1]];auto&c=q.p[t[2]];double d=(b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0]);if(std::fabs(d)<1e-9)continue;double w=((b[0]-a[0])*(z-a[2])-(b[2]-a[2])*(x-a[0]))/d,v=((x-a[0])*(c[2]-a[2])-(z-a[2])*(c[0]-a[0]))/d,u=1-v-w;if(u<-1e-6||v<-1e-6||w<-1e-6)continue;y=u*a[1]+v*b[1]+w*c[1];return true;}return false;}
static double Area(const Parsed&q,size_t i){auto&a=q.p[q.t[i][0]];auto&b=q.p[q.t[i][1]];auto&c=q.p[q.t[i][2]];return (b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0]);}
// Edges with one triangle whose ends are not on the outer border: cracks.
static int Cracks(const Parsed&q){std::map<std::pair<std::array<long,3>,std::array<long,3>>,int> e;auto k=[&](int i){auto&p=q.p[i];return std::array<long,3>{std::lround(p[0]*1e4),std::lround(p[1]*1e4),std::lround(p[2]*1e4)};};for(auto&t:q.t)for(int c=0;c<3;c++){auto a=k(t[c]),b=k(t[(c+1)%3]);if(b<a)std::swap(a,b);e[{a,b}]++;}
 int n=0;for(auto&x:e)if(x.second==1){auto&a=x.first.first;auto&b=x.first.second;bool border=(a[0]==b[0]&&(a[0]==0||a[0]==2000000))||(a[2]==b[2]&&std::labs(a[2])==160000);n+=!border;}return n;}

int main(){
 const std::vector<u8> in=Build();std::vector<double> route;for(int x=0;x<=200;x+=5){route.push_back(x);route.push_back(0.3);}
 RoadCrest::Options opt;RoadCrest::Field f;CHECK(f.Build(in.data(),in.size(),"fra03",route,opt));
 std::vector<u8> out;RoadCrest::Stats st;RoadCrest::Surface s;CHECK(RoadCrest::Displace(in.data(),in.size(),f,out,&st,opt,&s)&&s.Ready());
 const Parsed a=Parse(in),b=Parse(out);CHECK(!a.p.empty()&&!b.p.empty()&&b.t.size()>a.t.size());
 // Stitched, no flips, same plan cover, only heights move, and never past the cap.
 CHECK(Cracks(a)==0&&Cracks(b)==0);double pa=0,pb=0;const double sign=Area(a,0)>0?1:-1;for(size_t i=0;i<a.t.size();i++)pa+=Area(a,i)*sign;for(size_t i=0;i<b.t.size();i++){CHECK(Area(b,i)*sign>1e-6);pb+=Area(b,i)*sign;}CHECK(std::fabs(pa-pb)<0.01);
 for(auto&p:b.p){double y;CHECK(Height(a,p[0],p[2],y));CHECK(std::fabs(p[1]-y)<=opt.maxOffset+1e-4);if(std::fabs(p[2])>=8-1e-6)CHECK(std::fabs(p[1]-y)<1e-6);}
 // The crest is lowered, the dip raised, and the corner is spread out: at both road edges and the middle.
 for(double z:{-3.9,0.0,3.9}){double y0,y1;CHECK(Height(a,70,z,y0)&&Height(b,70,z,y1)&&y1<y0-0.02);CHECK(Height(a,130,z,y0)&&Height(b,130,z,y1)&&y1>y0+0.02);
  auto kink=[&](const Parsed&q,double x){double l,m,r;Height(q,x-1,z,l);Height(q,x,z,m);Height(q,x+1,z,r);return std::fabs(l-2*m+r);};
  double k0=0,k1=0;for(double x=60;x<=140;x+=0.5){k0=std::max(k0,kink(a,x));k1=std::max(k1,kink(b,x));}CHECK(k0>0.09&&k1<0.5*k0);}
 // Balanced by default: smaller than cutting inside every corner.
 {RoadCrest::Options cut;cut.balance=0;RoadCrest::Field g;cut.maxOffset=1;CHECK(g.Build(in.data(),in.size(),"fra03",route,cut));CHECK(f.MaxOffset()<0.8*g.MaxOffset());cut.maxOffset=0.03;CHECK(g.Build(in.data(),in.size(),"fra03",route,cut)&&g.MaxOffset()<=0.03+1e-6&&g.MaxOffset()>0.02);}
 // The sampler returns exactly what is drawn, on this level only; loose things lose it with height, smoothly.
 for(double x=20;x<180;x+=1.7)for(double z:{-7.0,-2.5,0.4,3.0,6.5}){double y0,y1;CHECK(Height(a,x,z,y0)&&Height(b,x,z,y1));CHECK(std::fabs(s.Fixed(x,y0,z)-(y1-y0))<1e-4&&std::fabs(s.Loose(x,y0,z)-(y1-y0))<1e-4);CHECK(s.Fixed(x,y0+6,z)==0&&s.Loose(x,y0+1.6,z)==0);}
 {double y0;Height(a,70,0,y0);double last=s.Loose(70,y0,0),full=std::fabs(last);CHECK(full>0.02);for(double up=0;up<2;up+=0.02){double v=s.Loose(70,y0+up,0);CHECK(std::fabs(v-last)<=0.05*full&&std::fabs(v)<=full+1e-9);last=v;}CHECK(last==0);}
 // A car driven over crest and dip: tyres on the drawn road, the body moves smoothly, the suspension takes a bounded rest.
 auto car=[&](double x,double lift){RoadCrest::CarPose p{x,0,1,0,{},0.35};for(int w=0;w<4;w++){p.wheel[w][0]=x+(w<2?1.25:-1.25);p.wheel[w][2]=w%2?0.75:-0.75;double y=0;Height(a,p.wheel[w][0],p.wheel[w][2],y);p.wheel[w][1]=y+0.35+lift;}return p;};
 {std::vector<double> sim,drawn;for(double x=20;x<180;x+=0.25){auto p=car(x,0);auto o=RoadCrest::PlaceCar(s,p);double mean=0;for(int w=0;w<4;w++){double y;CHECK(Height(b,p.wheel[w][0],p.wheel[w][2],y));CHECK(std::fabs(p.wheel[w][1]-0.35+o.body+o.wheel[w]-y)<1e-3);CHECK(std::fabs(o.wheel[w])<=0.07);mean+=p.wheel[w][1]/4;}
   if(!drawn.empty())CHECK(std::fabs((mean+o.body)-drawn.back())<0.04);sim.push_back(mean);drawn.push_back(mean+o.body);}
  // The drawn body bends no more sharply over the crest than the simulated one.
  auto bend=[](const std::vector<double>&v){double k=0;for(size_t i=4;i+4<v.size();i++)k=std::max(k,std::fabs(v[i-4]-2*v[i]+v[i+4]));return k;};printf("body bend %.4f -> %.4f\n",bend(sim),bend(drawn));CHECK(bend(drawn)<bend(sim));}
 // Take-off over the crest: no jump at any height, nothing left when airborne.
 {double prev=RoadCrest::PlaceCar(s,car(70,0)).body;CHECK(std::fabs(prev)>0.01);for(double up=0;up<2;up+=0.02){auto o=RoadCrest::PlaceCar(s,car(70,up));CHECK(std::fabs(o.body-prev)<0.002);prev=o.body;}CHECK(prev==0);}
 // Baked shadows 1 cm above the facets stay 1 cm above the drawn ground, grouped by owner.
 {std::vector<u8> v,t;std::vector<int32_t> lv;std::vector<int> n{3,3};auto add=[&](double x,double z,int32_t l){size_t o=v.size();v.resize(o+48,0);double y;Height(a,x,z,y);putf(v,o,(float)x);putf(v,o+4,(float)(y+0.01));putf(v,o+8,(float)z);putf(v,o+32,(float)x);lv.push_back(l);};
  add(60.5,-3,10);add(69.5,-3,10);add(69.5,3,40);add(70.5,-3,7);add(79.5,3,7);add(70.5,3,7);for(uint32_t k=0;k<2;k++){size_t o=t.size();t.resize(o+76,0);put32(t,o+4,k);for(int c=0;c<3;c++){uint16_t id=(uint16_t)(k*3+c);memcpy(&t[o+64+c*2],&id,2);}}
  // Within one facet pair only the facet diagonal may lie under a shadow triangle; that sag is in the original too.
  auto v2=v,t2=t;auto l2=lv;auto n2=n;CHECK(RoadCrest::Drape(s,v2,t2,l2,n2)&&n2[0]+n2[1]==(int)(v2.size()/48)&&l2.size()==v2.size()/48&&t2.size()>t.size());
  // Too many vertices for one mesh: cut more coarsely, never left behind on the old ground.
  {auto v3=v,t3=t;auto l3=lv;auto n3=n;CHECK(RoadCrest::Drape(s,v3,t3,l3,n3,6)&&v3.size()/48<=6);double y;Height(b,69.5,3,y);CHECK(std::fabs(getf(v3,2*48+4)-y-0.01)<2e-3);}
  size_t at=0;for(size_t i=0;i<t2.size();i+=76){uint32_t owner=get32(t2,i+4);CHECK(owner>=at);at=owner;double c[3]={0,0,0};for(int k=0;k<3;k++){uint16_t id;memcpy(&id,&t2[i+64+k*2],2);CHECK((int)id>=(owner?n2[0]:0)&&(int)id<(owner?n2[0]+n2[1]:n2[0]));for(int q=0;q<3;q++)c[q]+=getf(v2,id*48+q*4)/3;CHECK(std::fabs(getf(v2,id*48+32)-getf(v2,id*48))<1e-3);}
   double g;CHECK(Height(b,c[0],c[2],g));CHECK(std::fabs(c[1]-g-0.01)<2e-3);}}
 // A 30 m banner across the dip: its corners go down until no part of the foot
 // hangs above the drawn ground; a panel sharing the post gets the same height.
 {RoadCrest::Footing foot;auto at=[&](double x,double p[3]){p[0]=x;p[2]=5;Height(a,x,5,p[1]);};double p[3],q[3];at(130,p);at(160,q);foot.Edge(s,p,q);double o0=foot.Offset(s,p[0],p[1],p[2]),o1=foot.Offset(s,q[0],q[1],q[2]);
  double worst=-1;for(int i=0;i<=60;i++){double u=i/60.0,x=130+30*u,y=p[1]*(1-u)+q[1]*u,g;Height(b,x,5,g);worst=std::max(worst,y+o0*(1-u)+o1*u-g);}CHECK(worst<0.003);
  CHECK(foot.Lower(130,5)>0.02&&foot.Lower(130,5)==foot.Lower(160,5)&&foot.Offset(s,130,p[1]+1.5,5)==s.Fixed(130,p[1]+1.5,5)-foot.Lower(130,5)&&foot.Lower(50,5)==0);}
 // Deterministic; refusals leave the output untouched; a flat road does not move.
 {RoadCrest::Field g;std::vector<u8> again;CHECK(g.Build(in.data(),in.size(),".\\Game\\Tracks\\FRANCE\\FRA03",route,opt)&&RoadCrest::Displace(in.data(),in.size(),g,again)&&again==out);
  std::vector<u8> keep{1,2,3};RoadCrest::Field no;CHECK(!no.Build(in.data(),in.size(),"xyz01",route)&&!RoadCrest::Displace(in.data(),in.size(),no,keep)&&keep.size()==3);CHECK(!no.Build(in.data(),in.size(),"fra03",{}));
  std::vector<double> far=route;for(size_t i=1;i<far.size();i+=2)far[i]+=500;CHECK(!no.Build(in.data(),in.size(),"fra03",far)||!RoadCrest::Displace(in.data(),in.size(),no,keep));CHECK(keep.size()==3);}
 // With rounded corners (--roads round) underneath: tests/road_crest_probe on owned stages.
 puts("road crests: rounded within the cap, stitched, car and shadows follow, blends out in the air");return 0;}
