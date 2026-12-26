// Are the bends of the drawn road smooth? Runs the game's rounding
// (game/RoadRounding.h) on synthetic roads made of straight pieces, with verge
// strips and steep banks, a side road, and a sector seam in the middle of a
// bend, and measures how the turn is spread along the road's edge and along the
// verge's outer edge. No game data.
#include "RoadRounding.h"
#include "road_plan_metrics.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s (%s)\n",__LINE__,#x,g_case.c_str());return 1;}}while(0)
using u8=std::uint8_t;
using P3=std::array<double,3>;
static std::string g_case;
static const double kDeg=57.29577951308232;
enum{Road,VergeA,VergeB,Grass,Textures};
static const char*const kNames[Textures]={"T_1a","M_Mg1a","M_Mg1b","Gr_1a"};

struct Shape{double width;double piece;std::vector<double> turns;bool sideRoad;};
struct Tri{int mesh,tex;P3 p[3];};
// Columns: bank, verge, road, road, verge, bank. The road is flat, the banks rise 60%.
static std::vector<Tri> Lay(const Shape&s){
 std::vector<std::array<double,2>> line{{0,0}};double heading=0;auto go=[&](double len){auto a=line.back();line.push_back({a[0]+len*std::cos(heading),a[1]+len*std::sin(heading)});};
 for(int i=0;i<3;i++)go(s.piece);
 for(double t:s.turns){heading+=t/kDeg;go(s.piece);}
 for(int i=0;i<4;i++)go(s.piece);
 const double w=s.width/2,off[7]={-w-3.4,-w-1.4,-w,0,w,w+1.4,w+3.4};const int n=(int)line.size();
 std::vector<std::array<P3,7>> row(n);
 for(int i=0;i<n;i++){auto dir=[&](int a){double x=line[a+1][0]-line[a][0],z=line[a+1][1]-line[a][1],l=std::hypot(x,z);return std::array<double,2>{x/l,z/l};};
  auto p=dir(std::max(0,i-1)),q=dir(std::min(n-2,i));double nx=-(p[1]+q[1]),nz=p[0]+q[0],l=std::hypot(nx,nz);nx/=l;nz/=l;const double mitre=1/(nx*-p[1]+nz*p[0]);
  for(int c=0;c<7;c++){const double o=off[c]*mitre;row[i][c]={line[i][0]+nx*o,std::max(0.0,std::fabs(off[c])-w-1.4)*0.6,line[i][1]+nz*o};}}
 std::vector<Tri> r;
 for(int i=0;i+1<n;i++)for(int c=0;c<6;c++){int tex=c==2||c==3?Road:c==1||c==4?(i&1?VergeB:VergeA):Grass;if(s.sideRoad&&i==1&&c>3)tex=Road; // the side road runs out over the verge and the bank
  const int mesh=i<n/2?0:1; // the sector seam crosses the road in the middle of the bends
  r.push_back({mesh,tex,{row[i][c],row[i+1][c],row[i][c+1]}});r.push_back({mesh,tex,{row[i][c+1],row[i+1][c],row[i+1][c+1]}});}
 return r;}
static void Put32(std::vector<u8>&b,size_t o,uint32_t v){memcpy(&b[o],&v,4);}
static void PutF(std::vector<u8>&b,size_t o,double v){float f=(float)v;memcpy(&b[o],&f,4);}
static std::vector<u8> Pack(const std::vector<Tri>&tris){
 std::vector<P3> v[2];std::vector<std::array<int,4>> t[2];
 for(auto&q:tris){std::array<int,4> id{0,0,0,q.tex};for(int k=0;k<3;k++){auto&list=v[q.mesh];size_t i=0;while(i<list.size()&&list[i]!=q.p[k])i++;if(i==list.size())list.push_back(q.p[k]);id[k]=(int)i;}t[q.mesh].push_back(id);}
 const uint32_t nv=v[0].size()+v[1].size(),nt=tris.size();const size_t ms=48,ss=ms+2*288,ts=ss+136,vs=ts+nt*76,ls=vs+nv*48,end=ls+nv*4;
 std::vector<u8> b(end+(Textures+2)*260,0);memcpy(&b[0],"PP_F",4);Put32(b,8,end);Put32(b,12,end+260);Put32(b,20,nv);Put32(b,32,nt);b[26]=2;b[30]=1;
 for(int i=0;i<Textures;i++)strcpy((char*)&b[end+260+i*260],kNames[i]);
 uint32_t vo=0,to=0;for(int m=0;m<2;m++){const size_t h=ms+m*288;Put32(b,h+12,vo*48);Put32(b,h+16,v[m].size());Put32(b,h+36,to*76);Put32(b,h+40,t[m].size());Put32(b,h+52,vo*4);
  for(auto&p:v[m]){const size_t o=vs+vo++*48;for(int k=0;k<3;k++)PutF(b,o+k*4,p[k]);PutF(b,o+16,1);}
  for(auto&q:t[m]){const size_t o=ts+to++*76;Put32(b,o+4,q[3]);for(int k=0;k<3;k++){const uint16_t id=(uint16_t)q[k];memcpy(&b[o+64+k*2],&id,2);}}}
 return b;}
static std::vector<Tri> Unpack(const std::vector<u8>&b){using namespace RoadRounding::detail;std::vector<Tri> r;const u8*p=b.data();const uint32_t nt=U32(p+32);const size_t ts=48+2*288+136,vs=ts+nt*76;
 for(int m=0;m<2;m++){const u8*h=p+48+m*288;for(uint32_t t=0;t<U32(h+40);t++){const u8*q=p+ts+U32(h+36)+t*76;Tri x{m,(int)U32(q+4),{}};for(int k=0;k<3;k++)for(int c=0;c<3;c++)x.p[k][c]=F32(p+vs+U32(h+12)+U16(q+64+k*2)*48+c*4);r.push_back(x);}}
 return r;}
using Key=std::tuple<long,long,long>;
static Key K(const P3&p){return Key(std::lround(p[0]*1e4),std::lround(p[1]*1e4),std::lround(p[2]*1e4));}
static double Area(const Tri&t){return ((t.p[1][0]-t.p[0][0])*(t.p[2][2]-t.p[0][2])-(t.p[1][2]-t.p[0][2])*(t.p[2][0]-t.p[0][0]))/2;}
static std::map<std::pair<Key,Key>,std::vector<int>> Edges(const std::vector<Tri>&t){std::map<std::pair<Key,Key>,std::vector<int>> e;for(size_t i=0;i<t.size();i++)for(int k=0;k<3;k++){Key a=K(t[i].p[k]),b=K(t[i].p[(k+1)%3]);if(b<a)std::swap(a,b);e[{a,b}].push_back((int)i);}return e;}
static int Open(const std::vector<Tri>&t){int n=0;for(auto&e:Edges(t))n+=e.second.size()==1;return n;}
static int Kind(int tex){return tex==VergeB?VergeA:tex;}
// Lines between two kinds of surface, as chains of points.
static std::vector<std::vector<P3>> Lines(const std::vector<Tri>&t,int one,int other){
 std::map<Key,P3> at;std::map<Key,std::vector<Key>> next;for(auto&x:t)for(auto&p:x.p)at[K(p)]=p;
 for(auto&e:Edges(t))if(e.second.size()==2){const int a=Kind(t[e.second[0]].tex),b=Kind(t[e.second[1]].tex);if((a==one&&b==other)||(a==other&&b==one)){next[e.first.first].push_back(e.first.second);next[e.first.second].push_back(e.first.first);}}
 std::vector<std::vector<P3>> r;std::set<Key> seen;for(auto&n:next){if(n.second.size()!=1||seen.count(n.first))continue;std::vector<P3> l;Key c=n.first;for(bool more=true;more;){seen.insert(c);l.push_back(at[c]);more=false;for(auto&q:next[c])if(!seen.count(q)){c=q;more=true;break;}}r.push_back(l);}
 return r;}
// Places, every half metre, where the line turns over 6 degrees within 2 m and
// more than twice the bend's even share (its turn over the 12 m around). A bend
// that is tight but round has none; a corner between straight pieces has several.
static int Angular(const std::vector<std::vector<P3>>&lines,double&length){int bad=0;for(auto&l:lines){std::vector<std::array<double,2>> q;double carry=0;
  for(size_t i=1;i<l.size();i++){const double dx=l[i][0]-l[i-1][0],dz=l[i][2]-l[i-1][2],len=std::hypot(dx,dz);double d=carry;for(;d<len;d+=0.5)q.push_back({l[i-1][0]+dx*d/len,l[i-1][2]+dz*d/len});carry=d-len;length+=len;}
  auto turn=[&](int k){const double ax=q[k-1][0]-q[k-3][0],az=q[k-1][1]-q[k-3][1],bx=q[k+3][0]-q[k+1][0],bz=q[k+3][1]-q[k+1][1];return std::fabs(std::atan2(ax*bz-az*bx,ax*bx+az*bz))*kDeg;};
  for(int k=13;k+13<(int)q.size();k++){const double t=turn(k);if(t<=6)continue;double even=0;for(int j=-10;j<=10;j++)even+=turn(k+j)*(j==-10||j==10?0.5:1);if(t>2*even/20)bad++;}}
 return bad;}
static double Sharpest(const std::vector<std::vector<P3>>&lines){double r=0;for(auto&l:lines)for(size_t i=1;i+1<l.size();i++){const double ax=l[i][0]-l[i-1][0],az=l[i][2]-l[i-1][2],bx=l[i+1][0]-l[i][0],bz=l[i+1][2]-l[i][2];r=std::max(r,std::fabs(std::atan2(ax*bz-az*bx,ax*bx+az*bz))*kDeg);}return r;}
static RoadPlan::Metrics Plan(const std::vector<Tri>&a,const std::vector<Tri>&b){
 auto road=[](const std::vector<Tri>&t){std::vector<RoadPlan::Tri> r;for(auto&x:t)if(x.tex==Road)r.push_back({{x.p[0],x.p[1],x.p[2]}});return r;};
 auto line=[](const std::vector<Tri>&t){std::map<Key,P3> at;for(auto&x:t)for(auto&p:x.p)at[K(p)]=p;std::vector<RoadPlan::Seg> s;for(auto&e:Edges(t)){int r=0,g=0;for(int i:e.second)(t[i].tex==Road?r:g)++;if(r==1&&g)s.push_back({at[e.first.first],at[e.first.second]});}return s;};
 return RoadPlan::Compare(road(a),road(b),line(a),line(b));}

static int Run(const Shape&s,int variation,int&worst){
 const std::vector<u8> in=Pack(Lay(s));std::vector<u8> out;RoadRounding::Options o;o.variation=variation;CHECK(RoadRounding::Apply(in.data(),in.size(),"fra01",out,nullptr,o));
 // The game makes a new part at every change of texture and has room for 50 in a mesh: the ledges, laid last, add one per texture at most.
 auto parts=[](const std::vector<Tri>&t,int mesh){int n=0,last=-1;for(auto&x:t)if(x.mesh==mesh&&x.tex!=last){n++;last=x.tex;}return n;};
 {const auto was=Unpack(in),now=Unpack(out);for(int m=0;m<2;m++)CHECK(parts(now,m)<=parts(was,m)+Textures);}
 const std::vector<Tri> a=Unpack(in),b=Unpack(out);
 // Smooth, both edges. (A side road's corners are meant to be corners.)
 if(!s.sideRoad)for(int which=0;which<2;which++){double la=0,lb=0;const int before=Angular(Lines(a,which?Grass:Road,VergeA),la),after=Angular(Lines(b,which?Grass:Road,VergeA),lb);
  if(getenv("ROAD_BENDS_PRINT"))printf("%s %s: angular places %d -> %d\n",g_case.c_str(),which?"verge edge":"road edge",before,after);
  CHECK(before>=8&&lb>0.95*la&&lb<1.02*la);CHECK(Sharpest(Lines(b,which?Grass:Road,VergeA))<14);
  // A lone 70 degree corner would need a wider arc than the narrowing limits give: round, but tight. (The same keeps a few places in the 6 m hairpin.)
  if(s.turns.size()==1&&s.turns[0]>60)continue;
  worst=std::max(worst,after);CHECK(after<=std::max(1,before/4));}
 // The cover stays whole: no gap, no overlap, nothing turned over, and both sectors have the same points on their seam.
 CHECK(Open(a)==Open(b));const double sign=Area(a[0])>0?1:-1;double sa=0,sb=0;for(auto&t:a)sa+=Area(t)*sign;for(auto&t:b){CHECK(Area(t)*sign>0);sb+=Area(t)*sign;}CHECK(std::fabs(sa-sb)<0.05);
 // Never outside the real road, and narrower by the limits only (0.05 m of wobble at 60).
 const RoadPlan::Metrics m=Plan(a,b);CHECK(RoadPlan::Quantile(m.over,1)<=0.002&&m.overArea<0.02);
 CHECK(RoadPlan::Quantile(m.under,1)<=std::min(o.maxHairpinCut,o.maxHairpinShare*s.width)+0.08*variation/100+0.002&&m.lostArea<0.06*m.roadArea);
 // The road and the verge are flat, so nothing drawn as either may rise; the banks are the original triangles.
 auto same=[](const Tri&t){std::array<Key,3> k{K(t.p[0]),K(t.p[1]),K(t.p[2])};std::sort(k.begin(),k.end());return k;};std::set<std::array<Key,3>> left;
 for(auto&t:b){if(t.tex!=Grass)for(auto&p:t.p)CHECK(s.sideRoad||std::fabs(p[1])<1e-6);else left.insert(same(t));}
 for(auto&t:a)if(t.tex==Grass)CHECK(left.count(same(t)));
 return 0;}

int main(){
 int worst=0;
 for(double width:{6.0,10.0})for(int variation:{0,60})for(bool side:{false,true})
  for(auto&bend:std::vector<std::pair<const char*,std::vector<double>>>{{"15s",{15,15,15,15}},{"left 30s",{30,30,30}},{"right 45s",{-45,-45}},{"one 40",{40}},{"hairpin",{30,50,60,20}},{"s-bend",{35,35,-35,-35}},{"uneven",{12,40,18,-25}},{"one 70",{70}}}){
   const Shape s{width,std::string(bend.first)=="15s"?14.0:9.0,bend.second,side};g_case=std::string(bend.first)+", "+std::to_string((int)width)+" m, variation "+std::to_string(variation)+(side?", side road":"");
   if(int bad=Run(s,variation,worst))return bad;}
 printf("road bends: round, inside the real road, whole across the sector seam (at most %d angular places left in a bend)\n",worst);return 0;
}
