// Rounded banks (game/BankRounding.h) on a made-up stage: a road with verges, a 45 degree bank up to a field on one side,
// a stone wall up to another field on the other. Cut and drawn by the crests' own code. No game data.
#include "BankRounding.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <new>

// Count heap requests while building the bank field, not while making the fixture.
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

#define CHECK(x) do{if(!(x)){fprintf(stderr,"bank rounding: line %d: %s\n",__LINE__,#x);return 1;}}while(0)
using u8=std::uint8_t;
static void P32(std::vector<u8>&b,size_t o,uint32_t v){memcpy(&b[o],&v,4);}
static void PF(std::vector<u8>&b,size_t o,float v){memcpy(&b[o],&v,4);}
static float GF(const std::vector<u8>&b,size_t o){float v;memcpy(&v,&b[o],4);return v;}
// Across the road: field, wall, verge, road, verge, bank, field. The bank bends with the road at x = 100.
static const double Z[]={-24,-6.02,-6,-4,4,7,10,26},Y[]={2,2,0,0,0,0,3,3.4};static const int COLS=8,ROWS=21;enum{ROAD=3,WALL=1};
static double Bend(double x){return x<100?0:0.25*(x-100);}
static std::vector<u8> Build(bool duplicateVertices=false){
 struct M{std::vector<float> v;std::vector<int> t,tex;}m[2];
 auto vid=[&](M&q,int i,int c){const float x=(float)(i*10),z=(float)(Z[c]+Bend(i*10)),y=(float)Y[c];for(size_t k=0;k<q.v.size()/3;k++)if(q.v[k*3]==x&&q.v[k*3+1]==y&&q.v[k*3+2]==z)return (int)k;q.v.insert(q.v.end(),{x,y,z});return (int)q.v.size()/3-1;};
 for(int i=0;i+1<ROWS;i++)for(int c=0;c+1<COLS;c++){M&q=m[c<5?0:1];const int a=vid(q,i,c),b=vid(q,i,c+1),d=vid(q,i+1,c),e=vid(q,i+1,c+1);q.t.insert(q.t.end(),{a,b,d,b,e,d});q.tex.insert(q.tex.end(),2,c==ROAD?0:1);}
 // Add unused vertices that weld to the same millimetre keys. Triangles still
 // reference the original vertices, so the first position for each key wins.
 if(duplicateVertices)for(auto&q:m){auto copy=q.v;for(size_t i=0;i<copy.size();i+=3)copy[i]+=0.0002f;q.v.insert(q.v.end(),copy.begin(),copy.end());}
 uint32_t nv=0,nt=0;for(auto&q:m){nv+=q.v.size()/3;nt+=q.t.size()/3;}
 const size_t ms=48,ts=ms+2*288+136,vs=ts+nt*76,ls=vs+nv*48,end=ls+nv*4;std::vector<u8> b(end+4*260,0);memcpy(&b[0],"PP_F",4);P32(b,8,(uint32_t)end);P32(b,12,(uint32_t)(end+260));P32(b,20,nv);P32(b,32,nt);b[26]=2;b[30]=1;
 strcpy((char*)&b[end+260],"T_1a");strcpy((char*)&b[end+520],"Gr_1a");uint32_t vo=0,to=0;
 for(int i=0;i<2;i++){const size_t h=ms+i*288;const uint32_t vc=m[i].v.size()/3,tc=m[i].t.size()/3;P32(b,h+12,vo*48);P32(b,h+16,vc);P32(b,h+36,to*76);P32(b,h+40,tc);P32(b,h+52,vo*4);
  for(uint32_t k=0;k<vc;k++){const size_t o=vs+(vo+k)*48;for(int c=0;c<3;c++)PF(b,o+c*4,m[i].v[k*3+c]);PF(b,o+16,1);}
  for(uint32_t k=0;k<tc;k++){const size_t o=ts+(to+k)*76;P32(b,o+4,m[i].tex[k]);for(int c=0;c<3;c++){const uint16_t id=(uint16_t)m[i].t[k*3+c];memcpy(&b[o+64+c*2],&id,2);}}vo+=vc;to+=tc;}
 return b;}
typedef std::array<double,3> V;struct Mesh3{std::vector<V> p;std::vector<std::array<int,3>> t;};
static Mesh3 Parse(const std::vector<u8>&b){Mesh3 r;RoadCrest::detail::Model m;if(!m.Parse(b.data(),b.size()))return r;for(uint32_t i=0;i<m.nv;i++)r.p.push_back({GF(b,m.vs+i*48),GF(b,m.vs+i*48+4),GF(b,m.vs+i*48+8)});
 for(auto&M:m.mesh)for(uint32_t t=0;t<M.tc;t++){uint16_t id[3];memcpy(id,&b[m.ts+(M.t0+t)*76+64],6);r.t.push_back({int(M.v0+id[0]),int(M.v0+id[1]),int(M.v0+id[2])});}return r;}
static V Normal(const Mesh3&q,int t){const V&a=q.p[q.t[t][0]],&b=q.p[q.t[t][1]],&c=q.p[q.t[t][2]];V u,v;for(int k=0;k<3;k++){u[k]=b[k]-a[k];v[k]=c[k]-a[k];}V n={u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};const double l=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);for(double&x:n)x/=l;return n;}
typedef std::array<long long,3> K;static K Key(const V&p){return {llround(p[0]*1e3),llround(p[1]*1e3),llround(p[2]*1e3)};}
static std::map<std::pair<K,K>,std::vector<int>> Edges(const Mesh3&q){std::map<std::pair<K,K>,std::vector<int>> e;for(size_t t=0;t<q.t.size();t++)for(int k=0;k<3;k++){K a=Key(q.p[q.t[t][k]]),b=Key(q.p[q.t[t][(k+1)%3]]);if(b<a)std::swap(a,b);e[{a,b}].push_back((int)t);}return e;}
// The sharpest fold, in degrees, along the edges whose middle passes `where` (across the road, bend taken out).
template<class F> static double Sharpest(const Mesh3&q,F where){double worst=0;for(auto&e:Edges(q))if(e.second.size()==2){const double x=(e.first.first[0]+e.first.second[0])/2e3;if(x<10.1||x>189.9)continue; /* open ends stay */const double z=(e.first.first[2]+e.first.second[2])/2e3-Bend(x);if(!where(z))continue;const V a=Normal(q,e.second[0]),b=Normal(q,e.second[1]);
 worst=std::max(worst,std::acos(std::max(-1.0,std::min(1.0,a[0]*b[0]+a[1]*b[1]+a[2]*b[2])))*57.29578);}return worst;}
static int Open(const Mesh3&q){int n=0;for(auto&e:Edges(q))n+=e.second.size()==1;return n;}

int main(){
 const std::vector<u8> in=Build();BankRounding::Options opt;BankRounding::Shape shape;CHECK(shape.Build(in.data(),in.size(),".\\Game\\Tracks\\FRANCE\\FRA03",opt));
 // Duplicates increase the local index array's size but must not allocate weld nodes.
 {const auto duplicate=Build(true);BankRounding::Shape original,withDuplicates;
  auto countBuild=[&](BankRounding::Shape&candidate,const std::vector<u8>&data){allocations=0;measuring=true;
   const bool ready=candidate.Build(data.data(),data.size(),"fra03",opt);measuring=false;return ready;};
  CHECK(countBuild(original,in));const size_t originalAllocations=allocations;
  CHECK(countBuild(withDuplicates,duplicate));
  CHECK(original.Patches()==withDuplicates.Patches()&&original.Most()==withDuplicates.Most());
  for(double x:{53.0,55.0,127.0})for(double z:{7.5,8.5,9.5})
   CHECK(original.Fixed(x,z-7,z+Bend(x))==withDuplicates.Fixed(x,z-7,z+Bend(x)));
  if(allocations!=originalAllocations)fprintf(stderr,"weld heap requests: %zu original, %zu with duplicates\n",originalAllocations,allocations);
  CHECK(allocations==originalAllocations);
 }
 std::vector<u8> out;RoadCrest::Stats st;RoadCrest::Surface drawn;const BankRounding::Ground ground{nullptr,&shape};
 CHECK(RoadCrest::Displace(in.data(),in.size(),ground,out,&st,{},&drawn)&&drawn.Ready());const Mesh3 a=Parse(in),b=Parse(out);CHECK(b.t.size()>a.t.size()&&b.t.size()<a.t.size()*20);
 // The foot and the top of the bank are 45 degree folds in the original; drawn, a third of it is gone at the worst spot.
 auto bank=[](double z){return z>6.5&&z<14;};CHECK(Sharpest(a,bank)>44&&Sharpest(b,bank)<32);
 // Halfway up it is where it was; near the foot below the flat face, near the top above it.
 for(double x:{50.0,53.0,55.0,58.0}){CHECK(std::fabs(shape.Fixed(x,1.5,8.5))<0.3&&shape.Fixed(x,0.5,7.5)<-0.05&&shape.Fixed(x,2.5,9.5)>0.05);}
 // Every original corner stays, no cracks open up, and nothing is off by more than the cap.
 {std::map<std::pair<long long,long long>,int> n;for(auto&p:b.p){n[{Key(p)[0],Key(p)[2]}]|=1;}for(auto&p:a.p){bool there=false;for(auto&r:b.p)there=there||Key(r)==Key(p);CHECK(there);}}
 {auto border=[](const Mesh3&q){double len=0;for(auto&e:Edges(q))if(e.second.size()==1){const auto&s=e.first.first,&t=e.first.second;len+=std::hypot(double(s[0]-t[0]),double(s[2]-t[2]))/1e3;}return len;};CHECK(Open(a)>0&&std::fabs(border(a)-border(b))<0.05);}
 double most=0;for(auto&p:b.p){const double z=p[2]-Bend(p[0]);double y=0;for(int c=0;c+1<COLS;c++)if(z>=Z[c]-1e-3&&z<=Z[c+1]+1e-3&&c!=WALL){y=Y[c]+(Y[c+1]-Y[c])*(z-Z[c])/(Z[c+1]-Z[c]);if(std::fabs(p[1]-y)<0.5)break;}
  const double off=std::fabs(p[1]-y);most=std::max(most,off);
  if(z>-4.001&&z<4.001)CHECK(off<1e-4);         // the road and its edge
  if(z<-4&&z>-6.03)CHECK(off<opt.flat+1e-3||(z<-5.99&&p[1]>-1e-3&&p[1]<2.001)); // verge at the wall: flat ground at most
  if(z<-6.03||(z>4&&z<6.9))CHECK(off<opt.most);}
 CHECK(most>0.08&&most<opt.most);
 // The wall itself is not ground: its faces stay flat and upright.
 for(size_t t=0;t<b.t.size();t++){const V n=Normal(b,(int)t);double z=0,x=0;for(int k:b.t[t]){z+=b.p[k][2]/3;x+=b.p[k][0]/3;}if(z-Bend(x)>-6.02&&z-Bend(x)<-6.0)CHECK(std::fabs(n[1])<0.05);}
 // Trees, shadows and cars ask for the drawn height: it is the one drawn.
 for(auto&p:b.p){const double z=p[2]-Bend(p[0]);if(z<7.2||z>25||p[0]<1||p[0]>199)continue;double y=0;for(int c=5;c+1<COLS;c++)if(z>=Z[c]&&z<=Z[c+1])y=Y[c]+(Y[c+1]-Y[c])*(z-Z[c])/(Z[c+1]-Z[c]);CHECK(std::fabs(drawn.Fixed(p[0],y,p[2])-(p[1]-y))<0.02);}
 // Switched off or unknown stages: nothing moves. Same input, same bytes.
 {std::vector<u8> keep{1},again;BankRounding::Shape none;CHECK(!none.Build(in.data(),in.size(),"xyz01")&&!RoadCrest::Displace(in.data(),in.size(),BankRounding::Ground{nullptr,&none},keep)&&keep.size()==1);
  BankRounding::Shape twin;CHECK(twin.Build(in.data(),in.size(),"fra03",opt)&&RoadCrest::Displace(in.data(),in.size(),BankRounding::Ground{nullptr,&twin},again)&&again==out);}
 printf("bank rounding: folds %.0f -> %.0f degrees, at most %.2f m, %d -> %d triangles, road, corners and wall untouched\n",Sharpest(a,bank),Sharpest(b,bank),most,(int)a.t.size(),(int)b.t.size());return 0;}
