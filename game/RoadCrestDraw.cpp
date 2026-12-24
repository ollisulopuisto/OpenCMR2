#include "port/types.h"
#include "RoadCrestDraw.h"
#include "RoadCrest.h"
#include "BankRounding.h"
#include "Mesh.h"
#include "SceneNode.h"
#include "Car.h"
#include "port/sys.h"
#pragma push_macro("rand")
#undef rand
#include <cmath>
#include <unordered_map>
#pragma pop_macro("rand")
SceneNode *RallyData_GetChallengeRenderState(void);
namespace {
RoadCrest::Surface g_surface;
RoadCrest::Footing g_footing;
struct Applied{int body=0,wheel[4]={0,0,0,0};bool on=false;} g_applied[8];
std::unordered_map<const Mesh*,std::vector<float>> g_meshOffsets;
bool g_loadingScenery=false;
int Fixed16(double v){return (int)std::lround(v*65536.0);}
}
bool RoadCrest_Active(){return g_surface.Ready();}
// The stage's car nodes may already be gone here: forget them, never touch them.
void RoadCrest_Clear(){for(Applied&a:g_applied)a=Applied{};g_surface.Clear();g_footing.Clear();g_meshOffsets.clear();g_loadingScenery=false;}
bool RoadCrest_Load(const unsigned char*original,size_t size,const char*stage,const unsigned char*route,size_t routeSize,std::vector<unsigned char>&model,bool crests,bool bankRounding){
 RoadCrest_Clear();RoadCrest::Field field;BankRounding::Shape banks;RoadCrest::Stats st;std::vector<uint8_t> out;
 if(crests&&!field.Build(original,size,stage,RoadCrest::RoutePoints(route,routeSize)))Sys_Log("roads: crests: %s has no route or no road under it",stage?stage:"?");
 if(bankRounding)banks.Build(original,size,stage);
 if(!RoadCrest::Displace(model.data(),model.size(),BankRounding::Ground{&field,&banks},out,&st,{},&g_surface)){
  g_surface.Clear();Sys_Log("roads: crests: %s not rounded (no route, no road under it, or unsupported layout)",stage?stage:"?");return false;}
 model.swap(out);
 if(banks.Ready())Sys_Log("roads: banks: %s VISUAL-ONLY rounded, %d ground triangles, at most %.2fm; ORIGINAL contact",stage,(int)banks.Patches(),banks.Most());
 Sys_Log("roads: crests: %s VISUAL-ONLY rounded, %d vertices moved up to %.3fm (+%d vertices, %d->%d triangles); ORIGINAL contact/route/physics, cars and marks drawn with the same offset",
  stage,st.movedVertices,st.maxOffset,st.addedVertices,st.trianglesBefore,st.trianglesAfter);
 return true;}
void RoadCrest_AddScenery(const unsigned char*file,size_t size){if(g_surface.Ready())g_footing.Add(g_surface,file,size);}
int RoadCrest_Fixed(int x,int y,int z){return g_surface.Ready()?Fixed16(g_surface.Fixed(x/65536.0,y/65536.0,z/65536.0)):0;}
int RoadCrest_Loose(int x,int y,int z){return g_surface.Ready()?Fixed16(g_surface.Loose(x/65536.0,y/65536.0,z/65536.0)):0;}
void RoadCrest_ForgetCar(int car){g_applied[car]=Applied{};}
int RoadCrest_CarBody(int car){return car>=0&&car<8?g_applied[car].body:0;}
void RoadCrest_PlaceCar(int car){
 g_applied[car]=Applied{};if(!g_surface.Ready())return;Car&c=g_carBuffer[car];const FixMatrix&body=g_carTransforms[car].body;if(!c.pSceneRoot||!c.pBodyNode)return;
 RoadCrest::CarPose p;p.x=body.position.x/65536.0;p.z=body.position.z/65536.0;p.radius=0x5999/65536.0;
 double fx=body.right.x/65536.0,fz=body.right.z/65536.0; // the car's length runs along `right`
 // Direction of travel in plan from the axles, so the body axis naming does not matter.
 for(int w=0;w<4;w++){const FixVector&l=g_carWheelTransforms[car][w].position;const double x=l.x/65536.0,y=l.y/65536.0,z=l.z/65536.0;
  p.wheel[w][0]=(x*body.right.x+y*body.up.x+z*body.forward.x+body.position.x)/65536.0;p.wheel[w][1]=(x*body.right.y+y*body.up.y+z*body.forward.y+body.position.y)/65536.0;p.wheel[w][2]=(x*body.right.z+y*body.up.z+z*body.forward.z+body.position.z)/65536.0;}
 fx=p.wheel[0][0]+p.wheel[1][0]-p.wheel[2][0]-p.wheel[3][0];fz=p.wheel[0][2]+p.wheel[1][2]-p.wheel[2][2]-p.wheel[3][2];const double n=std::hypot(fx,fz);p.fx=n>1e-6?fx/n:1;p.fz=n>1e-6?fz/n:0;
 const RoadCrest::CarOffsets o=RoadCrest::PlaceCar(g_surface,p);Applied&a=g_applied[car];a.body=Fixed16(o.body);a.on=true;
 c.pSceneRoot->current.position.y+=a.body;c.pBodyNode->current.position.y+=a.body;
 // Wheel nodes hang below the body: a world-vertical shift, only while the car is roughly upright.
 const double up=body.up.y/65536.0;for(int w=0;w<4;w++){SceneNode*node=c.pWheelNodes[w];if(!node||node->pParent==RallyData_GetChallengeRenderState()||up<0.5)continue;
  a.wheel[w]=Fixed16(o.wheel[w]/up);node->current.position.y+=a.wheel[w];if(c.pExtraNodes[w])c.pExtraNodes[w]->current.position.y+=a.wheel[w];}
}
void RoadCrest_RestoreCars(){
 for(int car=0;car<8;car++){Applied&a=g_applied[car];if(!a.on||!g_carBuffer)continue;Car&c=g_carBuffer[car];
  if(c.pSceneRoot)c.pSceneRoot->current.position.y-=a.body;if(c.pBodyNode)c.pBodyNode->current.position.y-=a.body;
  for(int w=0;w<4;w++)if(a.wheel[w]){if(c.pWheelNodes[w])c.pWheelNodes[w]->current.position.y-=a.wheel[w];if(c.pExtraNodes[w])c.pExtraNodes[w]->current.position.y-=a.wheel[w];}
  a=Applied{};}}
bool RoadCrest_DrapeShadow(const void*vertices,int nv,const void*triangles,int nt,const int*levels,std::vector<int>&counts,std::vector<unsigned char>&ov,std::vector<unsigned char>&ot,std::vector<int>&ol){
 if(!g_surface.Ready()||nv<=0||nt<=0)return false;ov.assign((const uint8_t*)vertices,(const uint8_t*)vertices+size_t(nv)*48);ot.assign((const uint8_t*)triangles,(const uint8_t*)triangles+size_t(nt)*76);ol.assign(levels,levels+nv);
 return RoadCrest::Drape(g_surface,ov,ot,ol,counts);}
void RoadCrest_LoadingScenery(bool on){g_loadingScenery=on&&g_surface.Ready();}
void RoadCrest_NoteMesh(const Mesh*mesh){
 if(!g_loadingScenery)return;g_meshOffsets.erase(mesh);if(!mesh->pVertexData||(mesh->flags&2))return; // flag 2: camera-facing, placed by its object
 std::vector<float> d((size_t)mesh->field_0x10);bool any=false;const float*v=(const float*)mesh->pVertexData;
 for(int i=0;i<mesh->field_0x10;i++){d[i]=(float)g_footing.Offset(g_surface,v[i*12],v[i*12+1],v[i*12+2]);any=any||d[i]!=0;}
 if(any)g_meshOffsets.emplace(mesh,std::move(d));}
float RoadCrest_SceneryOffset(float x,float y,float z){return g_surface.Ready()?(float)g_footing.Offset(g_surface,x,y,z):0;}
const float*RoadCrest_MeshOffsets(const Mesh*mesh){auto it=g_meshOffsets.find(mesh);return it==g_meshOffsets.end()?nullptr:it->second.data();}
void RoadCrest_ApplyMesh(const Mesh*mesh,void*vertices){
 if(g_meshOffsets.empty())return;auto it=g_meshOffsets.find(mesh);if(it==g_meshOffsets.end())return;float*v=(float*)vertices;for(size_t i=0;i<it->second.size();i++)v[i*12+1]+=it->second[i];}
