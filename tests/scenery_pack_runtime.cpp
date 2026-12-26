#include <SDL3/SDL_timer.h>
#include "port/types.h"
#include <string>
#include <vector>
#include <map>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include "Graphics.h"
#include "SceneryPack.h"
#include "ScenerySHA256.h"
#include "SceneryMip.h"
#include <filesystem>
#include <chrono>
#include "SceneryPackFormat.h"
#include <fstream>
#include <sstream>
#include "Sector.h"
#include "MeshVertex.h"
#include "StageGates.h"
#include "port/sys.h"
#include "render/gfx_internal.h"
#include "SceneryMotion.h"
#include <new>
#include <cstdlib>
// Allocation counter for the steady-state checks: every operator new in this binary goes through here.
static unsigned long long allocations=0;
void *operator new(size_t n){++allocations;if(void *p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void *operator new[](size_t n){++allocations;if(void *p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void *p)noexcept{std::free(p);}
void operator delete[](void *p)noexcept{std::free(p);}
void operator delete(void *p,size_t)noexcept{std::free(p);}
void operator delete[](void *p,size_t)noexcept{std::free(p);}
static int hedgeMode=-1;static unsigned alphaReads=0;static unsigned char fixedAlpha[64*32];
static int rowMode=-1;static bool fixedMode=false,verifiedFixed=true;
static int genericMode=-1;static unsigned stageMask=~StageGates::kGenericStrips;static bool stripCutout=false;
static unsigned lodOptionReads=0;
static int matchLighting=-1;static bool capturedLit=false;static DWORD capturedFactor=0;static int capturedStage1=0;
static bool separate=false,legacy=false,windEnabled=true;static int reactEnabled=0;static std::string base; static unsigned draws; static GfxMatrix world;static GfxTexture *bound;static std::vector<GfxVertex> captured;
static bool gather=false;     // captured holds every draw since it was emptied, not just the last
static size_t streamedBytes=0; // of the last frame: vertices that had to be copied for it
#include "RallyRoute.h"
// SceneryPack.cpp reads the stage route (brush extrusion); this test has no route, so define empty globals.
RallyRouteNode *g_routeNodes=nullptr;int g_routeNodeCount=0;
// Rounded crests (RoadCrestDraw.h): the offsets of a strip's cards, set by the tests below.
struct Mesh;static const float *crestOffsets=nullptr;const float *RoadCrest_MeshOffsets(const Mesh *){return crestOffsets;}float RoadCrest_SceneryOffset(float,float,float){return 0;}
static const float kCrest[4]={.05f,.02f,.05f,.02f}; // card corners x=0, x=8 (top, bottom)
// Same body as `flat`, moved with the 8 wide card at every vertex.
static bool FollowsCrest(const std::vector<GfxVertex>&flat,const std::vector<GfxVertex>&now){if(flat.empty()||flat.size()!=now.size())return false;
 for(size_t i=0;i<flat.size();i++)if(std::fabs(now[i].x-flat[i].x)>1e-5f||std::fabs(now[i].z-flat[i].z)>1e-5f||std::fabs(now[i].y-flat[i].y-(.05f-.03f*flat[i].x/8))>2e-3f)return false;return true;}
D3DTextureManager* CGraphics::m_pTextureManager=nullptr;
unsigned int CGraphics::m_textureCount=0;
int CGraphics::m_cullMode=GFX_CULL_CCW;
struct SceneryPackTestAccess {
 static void Set(D3DTextureManager *manager,unsigned count){CGraphics::m_pTextureManager=manager;CGraphics::m_textureCount=count;}
};
struct SysFile { FILE *file; };
extern "C" SysFile *Sys_OpenFile(const char *p,int){FILE *f=fopen(p,"rb");
 if(f&&legacy&&std::string(p).find("tree.obj")!=std::string::npos){
  FILE *copy=tmpfile();char line[256];fgets(line,sizeof line,f);int ch;while((ch=fgetc(f))!=EOF)fputc(ch,copy);fclose(f);rewind(copy);f=copy;
 }return f?new SysFile{f}:nullptr;}
extern "C" BOOL Sys_HasSceneryDirectory(){return separate;}
extern "C" SysFile *Sys_OpenSceneryFile(const char*p){return Sys_OpenFile((base+"/"+p).c_str(),SYS_FILE_READ);}
extern "C" void Sys_CloseFile(SysFile *f){fclose(f->file);delete f;}
extern "C" DWORD Sys_GetFileSize(SysFile *f){fseek(f->file,0,SEEK_END);long n=ftell(f->file);rewind(f->file);return n;}
extern "C" DWORD Sys_ReadFile(SysFile *f,void *b,DWORD n){return fread(b,1,n,f->file);}
extern "C" int Sys_GetOption(const char *key,int f){if(fixedMode){if(!strcmp(key,"video.texture_uprez"))return 1;if(!strcmp(key,"video.strip_hedge"))return hedgeMode<0?f:hedgeMode;if(!strcmp(key,"video.tree_rows"))return rowMode<0?f:rowMode;if(!strcmp(key,"video.generic_strips"))return genericMode<0?f:genericMode;}if(!strcmp(key,"video.tree_3d_radius"))++lodOptionReads;if(!strcmp(key,"video.tree_match_lighting")&&matchLighting>=0)return matchLighting;if(!strcmp(key,"video.spectator_react"))return reactEnabled;return !strcmp(key,"video.tree_wind")?int(windEnabled):f;}
extern "C" double Sys_GetTicksPrecise(void){return 0;}
extern "C" const char *Sys_GetOptionText(const char*,const char*){return base.c_str();}
static std::string logs;
extern "C" void Sys_Log(const char*fmt,...){char b[2048];va_list ap;va_start(ap,fmt);vsnprintf(b,sizeof b,fmt,ap);va_end(ap);logs+=std::string(b)+"\n";}
extern "C" void Sys_GetDesktopSize(int *w,int *h){*w=640;*h=480;}
int Platform_GetSettingInt(const char*,int x){return x;}
const char *Platform_GetSetting(const char*,const char *x){return x;}
static unsigned treeSamples=0,atlasSamples=0;
#include <functional>
static std::function<void(const std::vector<GfxVertex>&)> GfxDrawHook; // sees every draw's vertices, in order
static bool samplingValid=true;
// Leaves are cut out, never blended: a half clear edge that writes depth keeps the sky's colour in front of what is drawn later behind it.
static bool cutValid=true;static int cutDraws=0;
struct Capture: GfxExecutor {
 bool SetVideoMode(int,int,bool)override{return true;} void SetFullscreen(bool)override{}
 void Execute(GfxFrame &frame,std::vector<GfxTexture*>&,GfxReadback&,bool,bool,bool)override{
 streamedBytes=frame.vertices.size();
 for(auto &c:frame.commands)if(c.type==GFX_CMD_DRAW){draws++;auto &s=frame.states[c.state];world=s.world;bound=s.stages[0].texture;capturedLit=s.lighting;capturedFactor=s.textureFactor;capturedStage1=s.stages[1].colorOp;
 cutDraws++;cutValid&=s.alphaTest&&s.alphaFunc==GFX_CMP_GREATER&&s.alphaRef==127&&s.depthWrite&&!s.alphaBlend;
 if(bound&&bound->mipLevels>1){++treeSamples;
  samplingValid &= s.stages[0].minFilter==GFX_FILTER_LINEAR&&s.stages[0].magFilter==GFX_FILTER_LINEAR&&s.stages[0].mipFilter==GFX_MIPFILTER_LINEAR;
  unsigned opaque=0;for(size_t i=3;i<bound->levels[0][0].size();i+=4)opaque+=bound->levels[0][0][i]>=128;
  double coverage=double(opaque)/(bound->width*bound->height);unsigned w=bound->width,h=bound->height;
  auto expected=bound->levels[0][0];for(int level=1;level<bound->mipLevels;level++){
   expected=SceneryMip::Down(expected,w,h,coverage);samplingValid &= expected==bound->levels[0][level];w=std::max(1u,w/2);h=std::max(1u,h/2);
  }
 }else{++atlasSamples;samplingValid &= s.stages[0].minFilter==GFX_FILTER_POINT&&s.stages[0].magFilter==GFX_FILTER_POINT&&s.stages[0].mipFilter==GFX_MIPFILTER_NONE;}
 const GfxVertex *v=c.buffer?c.buffer->vertices.data()+c.firstVertexByte/sizeof(GfxVertex):(const GfxVertex*)(frame.vertices.data()+c.firstVertexByte);if(!gather)captured.clear();const size_t had=captured.size();captured.insert(captured.end(),v,v+c.vertexCount);
 const GfxWind &wind=s.wind; // as the vertex shader moves them (tree_wind_render)
 for(size_t i=had;i<captured.size();i++)if(auto &p=captured[i];true)SceneryMotion::ApplyWind({wind.offset,wind.rustle,{wind.phase[0],wind.phase[1],wind.phase[2],wind.phase[3]}},wind.bottom,wind.height,&p.x,p.y,&p.u0,&p.v0);
 if(GfxDrawHook)GfxDrawHook(captured);}}
 void DestroyTexture(GfxTexture*)override{} void ReadTexture(GfxTexture*)override{}
};
GfxExecutor *Gfx_CreateGpuExecutor(){return new Capture;}
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line%d: %s\n",__LINE__,#x);return 1;}}while(0)
static int FixedIntegration(){
 fixedMode=true;memset(fixedAlpha,255,sizeof fixedAlpha);CHECK(Gfx_SetVideoMode(640,480,FALSE));
 GfxMatrix identity={};identity._11=identity._22=identity._33=identity._44=1;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);
 Texture tex={};strcpy(tex.name,"tresh_test.dds");tex.pSurface=Gfx_CreateTexture(8,8,GFX_FORMAT_BGRA8,1,0);
 D3DTextureManager manager={};manager.textureBuffer[0]=&tex;SceneryPackTestAccess::Set(&manager,1);
 MeshVertexF v[4]={};float p[4][3]={{0,4,10},{8,4,10},{0,0,10},{8,0,10}};
 for(int i=0;i<4;i++){v[i].x=p[i][0];v[i].y=p[i][1];v[i].z=p[i][2];v[i].diffuseColour=0xff808080;v[i].textureCoordinates[0][0]=i%2;v[i].textureCoordinates[0][1]=i/2;}
 unsigned short ix[]={0,1,3,0,3,2};MeshPart part={};part.texture=0;part.indexCount=6;part.pData=ix;
 Mesh mesh={};mesh.flags=0x801;mesh.pVertexData=(DWORD*)v;mesh.field_0x10=4;
 RallyRouteNode route[2]={};route[0].position.x=-20*65536;route[1].position.x=20*65536;g_routeNodes=route;g_routeNodeCount=2;
 auto draw=[&](){captured.clear();bool ok=SceneryPack_DrawFixedPart(&mesh,&part);Gfx_Present(FALSE);return ok;};
 // No texture verification and no matching geometry hash must both fail closed.
 hedgeMode=1;verifiedFixed=false;CHECK(!draw());verifiedFixed=true;
 v[0].x=.25f;SceneryPack_Clear();CHECK(!draw());v[0].x=0;SceneryPack_Clear();
 hedgeMode=-1;CHECK(draw());CHECK(captured.size()==54); // unselected enhancement stays OFF
 hedgeMode=1;CHECK(draw());CHECK(captured.size()>54);auto grown=captured.size();CHECK(alphaReads>0);
 for(auto&x:captured)CHECK(x.z>=10-1e-5); // all added depth is away from z=0 road
 // The body stays on the graphics chip: only the front (54 corners, it sways) is copied for a frame, the first one included.
 {gather=true;hedgeMode=1;SceneryPack_Clear();CHECK(draw());CHECK(captured.size()>=grown+54);CHECK(streamedBytes==54*sizeof(GfxVertex));
  const auto first=captured;CHECK(draw());CHECK(streamedBytes==54*sizeof(GfxVertex)&&captured.size()==first.size()&&!memcmp(captured.data(),first.data(),first.size()*sizeof(GfxVertex)));
  // Relit: the new colour at once, copied until the light has settled, the same picture after that.
  for(auto&q:v)q.diffuseColour=0xff402010;CHECK(draw());CHECK(streamedBytes==first.size()*sizeof(GfxVertex));const auto relit=captured;
  size_t changed=0;for(size_t i=54;i<first.size();i++)changed+=relit[i].diffuse!=first[i].diffuse&&relit[i].x==first[i].x&&relit[i].y==first[i].y&&relit[i].z==first[i].z;CHECK(changed==first.size()-54);
  for(int i=0;i<12;i++){CHECK(draw());CHECK(!memcmp(captured.data(),relit.data(),relit.size()*sizeof(GfxVertex)));}CHECK(streamedBytes==54*sizeof(GfxVertex));
  for(auto&q:v)q.diffuseColour=0xff808080;gather=false;SceneryPack_Clear();}
 // On a rounded crest the hedge body and the plain relief both move with the card.
 for(int hedge:{1,0}){hedgeMode=hedge;SceneryPack_Clear();CHECK(draw());auto flat=captured;crestOffsets=kCrest;SceneryPack_Clear();CHECK(draw());CHECK(FollowsCrest(flat,captured));CHECK(draw());CHECK(FollowsCrest(flat,captured));crestOffsets=nullptr;SceneryPack_Clear();}
 hedgeMode=1;CHECK(draw());
 hedgeMode=0;CHECK(draw());CHECK(captured.size()==54); // live option invalidates cache
 hedgeMode=1;GfxMatrix moved=identity;moved._41=2;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&moved);
 CHECK(draw());CHECK(captured.size()==54); // non-identity world declines only the body
 Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);CHECK(draw());CHECK(captured.size()==grown);
 g_routeNodes=nullptr;g_routeNodeCount=0;CHECK(draw());CHECK(captured.size()==54);
 g_routeNodes=route;g_routeNodeCount=2;CHECK(draw());CHECK(captured.size()==grown);
 // Stage unload clears the cache even if every part/route address and count is reused.
 SceneryPack_Clear();route[0].position.z=route[1].position.z=10*65536;
 CHECK(draw());CHECK(captured.size()==54); // ambiguous centreline, same pointer/count
 SceneryPack_Clear();route[0].position.z=route[1].position.z=0;CHECK(draw());CHECK(captured.size()==grown);
 // Far out (500 units from the route, Finland1 leftovers): the every-card side test
 // still extrudes the hedge, away from the road.
 SceneryPack_Clear();route[0].position.z=route[1].position.z=-490*65536;CHECK(draw());CHECK(captured.size()>54);
 for(auto&x:captured)CHECK(x.z>=10-1e-5);
 SceneryPack_Clear();route[0].position.z=route[1].position.z=0;
 // Clear also prevents a previous verified part being reused for changed stage geometry.
 SceneryPack_Clear();v[0].x=.5f;CHECK(!draw());v[0].x=0;
 verifiedFixed=false;CHECK(!draw());verifiedFixed=true;
 SceneryPack_Clear();g_routeNodes=nullptr;g_routeNodeCount=0;Gfx_Shutdown();
 puts("SceneryPack fixed-strip integration: texture/hash gates, default off, world/route decline, option/cache invalidation and same-address stage reload pass");return 0;
}

// Generic strip volume (StageGates::kGenericStrips): any verified strip cutout on a
// generic stage, no per-part geometry hash. The volume is drawn behind the card and
// the call still returns false, so the game draws the original card itself.
static int GenericIntegration(){
 fixedMode=true;stripCutout=true;stageMask=StageGates::kGenericStrips;memset(fixedAlpha,255,sizeof fixedAlpha);CHECK(Gfx_SetVideoMode(640,480,FALSE));
 GfxMatrix identity={};identity._11=identity._22=identity._33=identity._44=1;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);
 Texture tex={};strcpy(tex.name,"tre_sh6a.dds");tex.pSurface=Gfx_CreateTexture(8,8,GFX_FORMAT_BGRA8,1,0);
 D3DTextureManager manager={};manager.textureBuffer[0]=&tex;SceneryPackTestAccess::Set(&manager,1);
 MeshVertexF v[4]={};float p[4][3]={{0,4,10},{8,4,10},{0,0,10},{8,0,10}};
 for(int i=0;i<4;i++){v[i].x=p[i][0];v[i].y=p[i][1];v[i].z=p[i][2];v[i].diffuseColour=0xff808080;v[i].textureCoordinates[0][0]=i%2;v[i].textureCoordinates[0][1]=i/2;}
 MeshVertexF saved[4];memcpy(saved,v,sizeof v);
 unsigned short ix[]={0,1,3,0,3,2};MeshPart part={};part.texture=0;part.indexCount=6;part.pData=ix;
 Mesh mesh={};mesh.flags=0x801;mesh.pVertexData=(DWORD*)v;mesh.field_0x10=4;
 RallyRouteNode route[2]={};route[0].position.x=-20*65536;route[1].position.x=20*65536;g_routeNodes=route;g_routeNodeCount=2;
 auto draw=[&](){captured.clear();bool ok=SceneryPack_DrawFixedPart(&mesh,&part);if(!ok)SceneryPack_DrawBehindPart(&mesh,&part);Gfx_Present(FALSE);return ok;};
 CHECK(!draw()&&captured.empty());                 // default off
 genericMode=1;CHECK(!draw()&&!captured.empty());  // volume added, original card still drawn by the game
 auto grown=captured.size();for(auto&x:captured)CHECK(x.z>=10-1e-5f&&x.z<=14+1e-4f&&x.x>=-1e-4f&&x.x<=8+1e-4f);
 {auto flat=captured;crestOffsets=kCrest;SceneryPack_Clear();CHECK(!draw()&&FollowsCrest(flat,captured));crestOffsets=nullptr;SceneryPack_Clear();} // rounded crest: the body moves with its card
 genericMode=0;CHECK(!draw()&&captured.empty());genericMode=1;
 stageMask=StageGates::kTextures|StageGates::kFixedStrips;CHECK(!draw()&&captured.empty());stageMask=StageGates::kGenericStrips;
 stripCutout=false;CHECK(!draw()&&captured.empty());stripCutout=true;
 verifiedFixed=false;CHECK(!draw()&&captured.empty());verifiedFixed=true;
 GfxMatrix moved=identity;moved._41=2;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&moved);CHECK(!draw()&&captured.empty());Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);
 g_routeNodes=nullptr;g_routeNodeCount=0;CHECK(!draw()&&captured.empty());g_routeNodes=route;g_routeNodeCount=2;
 CHECK(!draw()&&captured.size()==grown);
 for(auto&q:v)q.diffuseColour=0xff202020;CHECK(!draw());for(auto&x:captured)CHECK((x.diffuse&0xff)<=0x20);memcpy(v,saved,sizeof v);
 // A relit card shows at once, and still right after its colours settled into the buffer again.
 for(auto&q:v)q.diffuseColour=0xff101010;for(int i=0;i<12;i++){CHECK(!draw()&&captured.size()==grown);for(auto&x:captured)CHECK((x.diffuse&0xff)<=0x10);}memcpy(v,saved,sizeof v);
 // Car reflections show the card alone; the next normal draw has the body again.
 SceneryPack_BeginReflectionFaces(false);CHECK(!draw()&&captured.empty());SceneryPack_EndReflectionFaces();CHECK(!draw()&&captured.size()==grown);
 // Placed in its stage (StripSite.h): ground 1 unit lower behind the card, both ends free. The feet go down, the
 // layers draw in at the ends, the card's side stays; a new stage without the files is the plain box again.
 {auto flat=captured;SceneryPack_Clear();
  auto pp=[](const std::vector<MeshVertexF>&vs,const std::vector<unsigned short>&is,const char*name){
   std::vector<unsigned char> b(48+288,0);memcpy(&b[0],"PP_F",4);auto w16=[&](size_t at,unsigned x){memcpy(&b[at],&x,2);};auto w32=[&](size_t at,unsigned x){memcpy(&b[at],&x,4);};
   const unsigned nt=(unsigned)is.size()/3,nv=(unsigned)vs.size();w16(26,1);w32(32,nt);w32(64,nv);w32(88,nt);w32(96,0x9f4);size_t ts=b.size();b.resize(ts+nt*76+nv*48,0);
   for(unsigned t=0;t<nt;t++)memcpy(&b[ts+t*76+64],&is[t*3],6);for(unsigned i=0;i<nv;i++)memcpy(&b[ts+nt*76+i*48],&vs[i],48);w32(12,(unsigned)b.size());b.resize(b.size()+261,0);strcpy((char*)&b[b.size()-261],name);return b;};
  std::vector<MeshVertexF> card(v,v+4),land(8);const float lp[8][3]={{-30,0,-9},{30,0,-9},{-30,0,10.1f},{30,0,10.1f},{-30,-1,10.2f},{30,-1,10.2f},{-30,-1,40},{30,-1,40}};for(int i=0;i<8;i++){land[i]={};land[i].x=lp[i][0];land[i].y=lp[i][1];land[i].z=lp[i][2];}
  auto sht=pp(card,{0,1,3,0,3,2},"tre_sh6a.dds"),road=pp(land,{0,1,2,1,3,2,2,3,4,3,5,4,4,5,6,5,7,6},"grass.dds");
  genericMode=0;SceneryPack_SetStripStage(road.data(),road.size(),sht.data(),sht.size());genericMode=1;CHECK(!draw()&&captured.size()==flat.size());for(size_t i=0;i<flat.size();i++)CHECK(captured[i].y==flat[i].y&&captured[i].x==flat[i].x); // options off while loading: plain boxes
  SceneryPack_Clear();SceneryPack_SetStripStage(road.data(),road.size(),sht.data(),sht.size());CHECK(!draw()&&captured.size()==flat.size()+32);
  // The ragged pieces past the two free ends follow the body in the buffer: a little past the card, never on its road side.
  float past=0;for(size_t i=flat.size();i<captured.size();i++){auto&x=captured[i];CHECK(x.z>=10-1e-5f&&x.x>-.5f&&x.x<8.5f&&x.y>-1.6f&&x.y<=4+1e-4f);past=std::max(past,x.x);}CHECK(past>8.3f);
  float low=9,left=9,wide=0;for(size_t i=0;i<flat.size();i++){auto&x=captured[i];CHECK(x.z>=10-1e-5f&&x.z<=14+1e-4f&&x.x>=-1e-4f&&x.x<=8+1e-4f&&x.y<=4+1e-4f);low=std::min(low,x.y);if(x.z>10.7f){left=std::min(left,x.x);wide=std::max(wide,x.x);}}
  CHECK(low<-1&&low>-1.1f&&left>.3f&&wide<7.7f);
  auto placed=captured;crestOffsets=kCrest;SceneryPack_Clear();SceneryPack_SetStripStage(road.data(),road.size(),sht.data(),sht.size());CHECK(!draw()&&captured.size()==placed.size());for(size_t i=0;i<placed.size();i++)CHECK(std::fabs(captured[i].y-placed[i].y-(.05f-.03f*placed[i].x/8))<2e-3f);crestOffsets=nullptr;
  SceneryPack_Clear();CHECK(!draw()&&captured.size()==flat.size());for(size_t i=0;i<flat.size();i++)CHECK(captured[i].y==flat[i].y&&captured[i].x==flat[i].x);}
 // Cropped UVs refuse the quad; the original card is untouched either way.
 SceneryPack_Clear();v[1].textureCoordinates[0][0]=.5f;CHECK(!draw()&&captured.empty());memcpy(v,saved,sizeof v);
 // Same addresses after a stage clear, road now on the other side: the body flips away from it.
 SceneryPack_Clear();route[0].position.z=route[1].position.z=20*65536;CHECK(!draw()&&!captured.empty());
 for(auto&x:captured)CHECK(x.z<=10+1e-5f&&x.z>=6-1e-4f);
 CHECK(!memcmp(v,saved,sizeof v)&&ix[0]==0&&ix[5]==2);
 SceneryPack_Clear();g_routeNodes=nullptr;g_routeNodeCount=0;genericMode=-1;stageMask=~StageGates::kGenericStrips;stripCutout=false;Gfx_Shutdown();
 puts("SceneryPack generic strip volume: default off, stage/texture/world/route gates, away-only body, live colours, cropped refusal, stage reload pass");return 0;
}

// gre01 carries both its hand-reviewed rows (fixed strips, brush walls) and the
// generic strip row. The reviewed paths keep priority; the generic body takes only
// the strips they leave (the ~700 unhashed bsh_sh1/tre_s1 parts there).
static int GreeceIntegration(){
 fixedMode=true;stripCutout=true;memset(fixedAlpha,255,sizeof fixedAlpha);CHECK(Gfx_SetVideoMode(640,480,FALSE));
 const unsigned gre01=StageGates::kTextures|StageGates::kFixedStrips|StageGates::kBrushWalls|StageGates::kGenericStrips;stageMask=gre01;
 GfxMatrix identity={};identity._11=identity._22=identity._33=identity._44=1;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);
 Texture tex={};strcpy(tex.name,"tresh_test.dds");tex.pSurface=Gfx_CreateTexture(8,8,GFX_FORMAT_BGRA8,1,0);
 D3DTextureManager manager={};manager.textureBuffer[0]=&tex;SceneryPackTestAccess::Set(&manager,1);
 MeshVertexF v[4]={};float p[4][3]={{0,4,10},{8,4,10},{0,0,10},{8,0,10}};
 for(int i=0;i<4;i++){v[i].x=p[i][0];v[i].y=p[i][1];v[i].z=p[i][2];v[i].diffuseColour=0xff808080;v[i].textureCoordinates[0][0]=i%2;v[i].textureCoordinates[0][1]=i/2;}
 unsigned short ix[]={0,1,3,0,3,2};MeshPart part={};part.texture=0;part.indexCount=6;part.pData=ix;
 Mesh mesh={};mesh.flags=0x801;mesh.pVertexData=(DWORD*)v;mesh.field_0x10=4;
 RallyRouteNode route[2]={};route[0].position.x=-20*65536;route[1].position.x=20*65536;g_routeNodes=route;g_routeNodeCount=2;
 auto draw=[&](){captured.clear();bool ok=SceneryPack_DrawFixedPart(&mesh,&part);if(!ok)SceneryPack_DrawBehindPart(&mesh,&part);Gfx_Present(FALSE);return ok;};
 // A hashed fixed strip keeps its reviewed relief (drawn here, returns true), generic on or off.
 genericMode=1;CHECK(draw()&&captured.size()==54);genericMode=0;SceneryPack_Clear();CHECK(draw()&&captured.size()==54);
 // An unhashed brush strip: the generic body behind the card, the game draws the card.
 strcpy(tex.name,"bsh_sh1a.dds");v[1].x=8.5f;v[3].x=8.5f;SceneryPack_Clear();
 genericMode=0;CHECK(!draw()&&captured.empty());
 genericMode=1;CHECK(!draw()&&!captured.empty());for(auto&x:captured)CHECK(x.z>=10-1e-5f&&x.z<=14+1e-4f);
 strcpy(tex.name,"tre_s1_b.dds");SceneryPack_Clear();CHECK(!draw()&&!captured.empty());
 // Not a strip cutout, or no generic row: nothing.
 stripCutout=false;SceneryPack_Clear();CHECK(!draw()&&captured.empty());stripCutout=true;
 stageMask=gre01&~StageGates::kGenericStrips;SceneryPack_Clear();CHECK(!draw()&&captured.empty());stageMask=gre01;
 SceneryPack_Clear();g_routeNodes=nullptr;g_routeNodeCount=0;genericMode=-1;stageMask=~StageGates::kGenericStrips;stripCutout=false;Gfx_Shutdown();
 puts("SceneryPack gre01 generic strips: reviewed strip keeps priority, unhashed brush/shrub strips get the body, gates pass");return 0;
}

static int RowIntegration(const char*fixture){
 fixedMode=true;rowMode=1;memset(fixedAlpha,255,sizeof fixedAlpha);CHECK(Gfx_SetVideoMode(640,480,FALSE));
 auto temp=std::filesystem::temp_directory_path()/("cmr-row-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 std::filesystem::copy(fixture,temp,std::filesystem::copy_options::recursive);base=temp.string();
 {std::ofstream o(temp/"tree.obj");o<<"# opencmr2-source-canvas-1 256 256\nmtllib tree.mtl\nv -.2 0 -.1\nv .2 0 .1\nv 0 1 0\nvt 0 0\nvt 1 0\nvt .5 1\nvn 0 0 1\nusemtl 0_crown\nf 1/1/1 2/2/1 3/3/1\nusemtl 0_trunk\nf 1/1/1 2/2/1 3/3/1\n";}
 {std::ofstream o(temp/"tree.mtl");o<<"newmtl 0_crown\nmap_Kd f0.tga\nnewmtl 0_trunk\nmap_Kd f1.tga\n";}
 {std::ofstream o(temp/"manifest.tsv");o<<"tree-row\tfinhit.bfl\ttresh_test.dds\ttree.obj\t\t1\n";}
 {std::ofstream o(temp/"source-identities.tsv");o<<"finhit.bfl/tresh_test.dds\t3\t"<<SceneryIdentity::SHA256("abc",3)<<"\n";}
 GfxMatrix identity={};identity._11=identity._22=identity._33=identity._44=1;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);
 Texture tex={};strcpy(tex.name,"tresh_test.dds");tex.pSurface=Gfx_CreateTexture(8,8,GFX_FORMAT_BGRA8,1,0);
 D3DTextureManager manager={};manager.textureBuffer[0]=&tex;SceneryPackTestAccess::Set(&manager,1);
 MeshVertexF v[4]={};float p[4][3]={{0,4,10},{8,4,10},{0,0,10},{8,0,10}};
 for(int i=0;i<4;i++){v[i].x=p[i][0];v[i].y=p[i][1];v[i].z=p[i][2];v[i].diffuseColour=0xff808080;v[i].textureCoordinates[0][0]=i%2;v[i].textureCoordinates[0][1]=i/2;}
 unsigned short ix[]={0,1,3,0,3,2};MeshPart part={};part.texture=0;part.indexCount=6;part.pData=ix;
 Mesh mesh={};mesh.flags=0x801;mesh.pVertexData=(DWORD*)v;mesh.field_0x10=4;
 RallyRouteNode route[2]={};route[0].position.x=-20*65536;route[1].position.x=20*65536;g_routeNodes=route;g_routeNodeCount=2;
 auto draw=[&](){captured.clear();bool ok=SceneryPack_DrawFixedPart(&mesh,&part);Gfx_Present(FALSE);return ok;};
 auto bind=[&](){SceneryPack_RegisterSource(&tex,"abc",3);};bind();
 CHECK(draw());CHECK(captured.size()==3);for(auto&q:captured)CHECK(q.z>=10&&q.x>=0&&q.x<=8&&q.diffuse==0xff808080);
 // The rows stay on the graphics chip: nothing is copied for a frame, its first included, nor allocated for one.
 CHECK(streamedBytes==0);
 // Once per part: with the shape unchanged the checksum is not worked out again.
 {const auto before=SceneryPack_RowChecks();for(int i=0;i<5;i++)CHECK(draw());CHECK(SceneryPack_RowChecks()==before&&streamedBytes==0&&captured.size()==3);}
 // Relit: copied while the light changes, in the new colour at once; back on the chip when it has settled.
 {const auto first=captured;v[0].diffuseColour=0xff102030;v[2].specularColour=0x40000000;CHECK(draw());CHECK(streamedBytes>0);const auto relit=captured;
  bool colour=false,fog=false;for(size_t i=0;i<3;i++){colour|=relit[i].diffuse!=first[i].diffuse;fog|=relit[i].specular!=first[i].specular;CHECK(relit[i].x==first[i].x&&relit[i].y==first[i].y&&relit[i].z==first[i].z);}
  CHECK(colour&&fog);
  for(int i=0;i<12;i++){CHECK(draw());CHECK(!memcmp(captured.data(),relit.data(),3*sizeof(GfxVertex)));}CHECK(streamedBytes==0);
  v[0].diffuseColour=0xff808080;v[2].specularColour=0;for(int i=0;i<12;i++)CHECK(draw());CHECK(streamedBytes==0&&!memcmp(captured.data(),first.data(),3*sizeof(GfxVertex)));}
 // Another shape in the same part is noticed on the next draw, and the known one when it is back.
 {const float x=v[0].x;v[0].x=.25f;CHECK(!draw()||captured.size()!=3);v[0].x=x;CHECK(draw());CHECK(captured.size()==3);}
 // Coexistence after merging #395: valid rows win; an explicitly enabled
 // hedge is the fallback when rows are switched off, never stacked on them.
 hedgeMode=1;CHECK(draw());CHECK(captured.size()==3);
 rowMode=0;CHECK(draw());CHECK(captured.size()>54);
 rowMode=1;CHECK(draw());CHECK(captured.size()==3);hedgeMode=0;
 MeshVertexF saved[4];memcpy(saved,v,sizeof v);
 for(auto&q:v)q.diffuseColour=0xff202020;CHECK(draw());CHECK(captured[0].diffuse==0xff202020);memcpy(v,saved,sizeof v);
 rowMode=-1;CHECK(draw());CHECK(captured.size()==54);rowMode=0;CHECK(draw());CHECK(captured.size()==54);rowMode=1;CHECK(draw());CHECK(captured.size()==3);
 GfxMatrix moved=identity;moved._41=2;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&moved);CHECK(draw());CHECK(captured.size()==54);Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);
 verifiedFixed=false;CHECK(!draw());verifiedFixed=true;CHECK(draw());CHECK(captured.size()==3);
 SceneryPack_RegisterSource(&tex,"bad",3);CHECK(draw());CHECK(captured.size()==54);bind();CHECK(draw());CHECK(captured.size()==3);
 g_routeNodes=nullptr;g_routeNodeCount=0;CHECK(draw());CHECK(captured.size()==54);g_routeNodes=route;g_routeNodeCount=2;
 SceneryPack_Clear();bind();route[0].position.z=route[1].position.z=10*65536;CHECK(draw());CHECK(captured.size()==54);
 SceneryPack_Clear();bind();route[0].position.z=route[1].position.z=0;CHECK(draw());CHECK(captured.size()==3);
 SceneryPack_Clear();bind();v[0].x=.25f;CHECK(!draw());memcpy(v,saved,sizeof v);
 CHECK(!memcmp(v,saved,sizeof v));CHECK(ix[0]==0&&ix[5]==2);SceneryPack_Clear();g_routeNodes=nullptr;g_routeNodeCount=0;
 Gfx_Shutdown();std::filesystem::remove_all(temp);puts("row runtime: identities, geometry gate, route/world/off fallback, live colours, stage reload and immutable sources pass");return 0;
}

// Multi-tree atlas cards (SceneryAtlas.h): a billboard whose UVs select one tree of the card draws that tree's
// converted geometry fitted to the quad; near misses still match; a rectangle showing two trees, too little of
// one, or a modified card keeps the original. Identical cards share one fitted copy; stage unload clears routes.
static int AtlasIntegration(const char*fixture){
 CHECK(Gfx_SetVideoMode(640,480,FALSE));
 auto temp=std::filesystem::temp_directory_path()/("cmr-atlas-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 std::filesystem::copy(fixture,temp,std::filesystem::copy_options::recursive);base=temp.string();
 // Left tree: one triangle; right tree: two. Canvas 128x256 each, x in canvas heights about the canvas centre.
 {std::ofstream o(temp/"left.obj");o<<"# opencmr2-source-canvas-1 128 256\nmtllib tree.mtl\nv .05 0 0\nv .1 0 0\nv .05 1 0\nvt 0 0\nvt 1 0\nvt .5 1\nvn 0 0 1\nusemtl crown\nf 1/1/1 2/2/1 3/3/1\n";}
 {std::ofstream o(temp/"right.obj");o<<"# opencmr2-source-canvas-1 128 256\nmtllib tree.mtl\nv .05 0 0\nv .1 0 .1\nv .05 1 0\nvt 0 0\nvt 1 0\nvt .5 1\nvn 0 0 1\nusemtl crown\nf 1/1/1 2/2/1 3/3/1\nf 1/1/1 3/3/1 2/2/1\n";}
 {std::ofstream o(temp/"manifest.tsv");
  o<<"tree-atlas\titahit.bfl\ttre_3ab.dds\tleft.obj\t256,256,0,0,128,256,8,4,120,256\t1\n";
  o<<"tree-atlas\titahit.bfl\ttre_3ab.dds\tright.obj\t256,256,128,0,256,256,136,0,250,256\t1\n";
  o<<"tree\tfrahit.bfl\ttre_md1.dds\ttree.obj\t256,256,0,0,256,256,30,0,226,256\t1\n";}
 // Line ends as the pack tools write them on Windows, on every system.
 {std::ofstream o(temp/"source-identities.tsv",std::ios::binary);o<<"itahit.bfl/tre_3ab.dds\t3\t"<<SceneryIdentity::SHA256("abc",3)<<"\r\nfrahit.bfl/tre_md1.dds\t3\t"<<SceneryIdentity::SHA256("def",3)<<"\r\n";}
 D3DTextureManager manager={};SceneryPackTestAccess::Set(&manager,1);
 Texture source={};source.width=source.height=256;strcpy(source.name,"tre_3ab.dds");manager.textureBuffer[0]=&source;
 MeshTriangle tris[2]={};tris[0].vertexIndex[0]=0;tris[0].vertexIndex[1]=1;tris[0].vertexIndex[2]=2;tris[1].vertexIndex[0]=0;tris[1].vertexIndex[1]=2;tris[1].vertexIndex[2]=3;
 // Billboard quad 6 wide, 10 tall, in mesh units; UVs set per case. v=1 is the bottom row of the card.
 MeshVertexF verts[4]={};float xy[4][2]={{-3,0},{3,0},{3,10},{-3,10}};
 auto quad=[&](MeshVertexF *q,float u0,float u1){float uv[4][2]={{u0,1},{u1,1},{u1,0},{u0,0}};
  for(int i=0;i<4;i++){q[i]=MeshVertexF();q[i].x=xy[i][0];q[i].y=xy[i][1];q[i].textureCoordinates[0][0]=uv[i][0];q[i].textureCoordinates[0][1]=uv[i][1];}};
 Mesh mesh={};mesh.flags=2;mesh.pTriangles=tris;mesh.triangleCount=2;mesh.pVertexData=(DWORD*)verts;mesh.field_0x10=4;
 StageObject object={};object.pMesh=&mesh;object.matrix.right.x=object.matrix.up.y=object.matrix.forward.z=65536;
 GfxMatrix billboard={};billboard._11=billboard._22=billboard._33=billboard._44=1;
 auto draw=[&](Mesh &m){object.pMesh=&m;captured.clear();bool ok=SceneryPack_Draw(&object,(float*)&billboard);Gfx_Present(FALSE);return ok;};
 auto near=[](float a,float b){return a>b-1e-4f&&a<b+1e-4f;};
 SceneryPack_RegisterSource(&source,"abc",3);
 // Left half: tree 0. Its base vertex (.05 canvas heights right of the canvas centre) is at canvas u .6, card u .3, x .6.
 quad(verts,0,.5f);CHECK(draw(mesh));CHECK(captured.size()==3);CHECK(near(captured[0].x,.6f)&&near(captured[0].y,0));
 // Right half: tree 1, two triangles. Card u .8 is x .6 on this quad too.
 Mesh right=mesh;MeshVertexF rightVerts[4];quad(rightVerts,.5f,1);right.pVertexData=(DWORD*)rightVerts;
 CHECK(draw(right));CHECK(captured.size()==6);CHECK(near(captured[0].x,.6f));
 // Near miss: shifted by 2% of the card, still tree 0, placed by card UV (card u .3 at x (.3-.02)/.5*6-3 = .36).
 Mesh shifted=mesh;MeshVertexF shiftedVerts[4];quad(shiftedVerts,.02f,.52f);shifted.pVertexData=(DWORD*)shiftedVerts;
 CHECK(draw(shifted));CHECK(captured.size()==3);CHECK(near(captured[0].x,.36f));
 // Full card (Challenge bsh_02): both trees, each where the card draws it (tree 0's base at card u .3 is x -1.2 on
 // this quad, tree 1's at card u .8 is x 1.8). The middle (half of each) keeps the original card, logged once.
 Mesh full=mesh;MeshVertexF fullVerts[4];quad(fullVerts,0,1);full.pVertexData=(DWORD*)fullVerts;
 Mesh middle=mesh;MeshVertexF middleVerts[4];quad(middleVerts,.25f,.75f);middle.pVertexData=(DWORD*)middleVerts;
 {unsigned before=draws;CHECK(draw(full));CHECK(draws-before==2);CHECK(captured.size()==6&&near(captured[0].x,1.8f));}
 {std::vector<GfxVertex> first;GfxDrawHook=[&](const std::vector<GfxVertex>&v){if(first.empty())first=v;};
  CHECK(draw(full));GfxDrawHook=nullptr;CHECK(first.size()==3&&near(first[0].x,-1.2f));}
 CHECK(!draw(middle));CHECK(!draw(middle));
 CHECK(logs.find("tree atlas tre_3ab")!=std::string::npos);
 {unsigned routed=0,declined=0;SceneryPack_GetAtlasStatus(&routed,&declined);CHECK(routed==4&&declined==1);} // per mesh, not per draw
 // Another stage mesh with the same card bytes reuses the route and the fitted copy.
 Mesh twin=mesh;MeshVertexF twinVerts[4];memcpy(twinVerts,verts,sizeof verts);twin.pVertexData=(DWORD*)twinVerts;
 CHECK(draw(twin));CHECK(captured.size()==3&&near(captured[0].x,.6f));
 {unsigned routed=0;SceneryPack_GetAtlasStatus(&routed,nullptr);CHECK(routed==5);}
 // Card dimensions must match the placement; modified bytes keep the original.
 source.width=128;CHECK(!draw(mesh));source.width=256;CHECK(draw(mesh));
 SceneryPack_RegisterSource(&source,"bad",3);CHECK(!draw(mesh));CHECK(!draw(right));
 SceneryPack_RegisterSource(&source,"abc",3);CHECK(draw(right));CHECK(captured.size()==6);
 // A single tree with a placement: a crop that trims only empty texels draws the tree, a deeper crop does not.
 strcpy(source.name,"tre_md1.dds");SceneryPack_RegisterSource(&source,"def",3);
 Mesh trimmed=mesh;MeshVertexF trimmedVerts[4];quad(trimmedVerts,.067f,.933f);trimmed.pVertexData=(DWORD*)trimmedVerts;
 Mesh deep=mesh;MeshVertexF deepVerts[4];quad(deepVerts,.3f,.7f);deep.pVertexData=(DWORD*)deepVerts;
 CHECK(draw(trimmed));CHECK(!captured.empty());CHECK(!draw(deep));CHECK(draw(full));CHECK(!captured.empty());
 // Stage unload drops every route even when the next stage reuses the mesh addresses.
 SceneryPack_Clear();strcpy(source.name,"tre_3ab.dds");SceneryPack_RegisterSource(&source,"abc",3);
 quad(verts,.5f,1);CHECK(draw(mesh));CHECK(captured.size()==6); // same address, now the right half
 {unsigned routed=0,declined=1;SceneryPack_GetAtlasStatus(&routed,&declined);CHECK(routed==1&&declined==0);}
 CHECK(mesh.flags==2&&verts[0].textureCoordinates[0][0]==.5f); // sources untouched
 SceneryPack_Clear();Gfx_Shutdown();std::filesystem::remove_all(temp);
 puts("atlas runtime: per-tree UV-rect routing, near miss, whole card, half/too-little fallback, shared cards, dimensions, identity, cropped single tree, stage reload: pass");return 0;
}

// video.tree_match_lighting: the converted tree takes the card's colour (the lighting the original game baked
// in and relights per sector) per draw as the texture factor, over a grey crown shade baked per vertex, plus the
// card's specular (fog factor) and normal sampled over the card; and the card's lighting state when its mesh
// keeps the pass's state (flag 0x20). Option 0: the old unlit white tree.
static int ShadeIntegration(const char*fixture){
 base=fixture;CHECK(Gfx_SetVideoMode(640,480,FALSE));windEnabled=false;
 D3DTextureManager manager={};SceneryPackTestAccess::Set(&manager,1);
 Texture source={};source.width=source.height=256;strcpy(source.name,"tre_md1.dds");GenericFile archive={};source.pArchive=&archive;manager.textureBuffer[0]=&source;
 SceneryPack_RegisterArchive(&archive,"DATA/FRAHIT.BFL");
 // Quad card 1x2, u right, v down. Bottom row dark, top row light; specular: bottom alpha 0x40, top 0xc0.
 const DWORD dark=0xff204060,light=0xffa0c0e0;
 MeshVertexF verts[4]={};float p[4][3]={{0,0,0},{1,0,0},{1,2,0},{0,2,0}},uv[4][2]={{0,1},{1,1},{1,0},{0,0}};
 for(int i=0;i<4;i++){verts[i].x=p[i][0];verts[i].y=p[i][1];verts[i].z=p[i][2];verts[i].nz=-1;verts[i].textureCoordinates[0][0]=uv[i][0];verts[i].textureCoordinates[0][1]=uv[i][1];
  verts[i].diffuseColour=i<2?dark:light;verts[i].specularColour=i<2?0x40000000:0xc0000000;}
 MeshTriangle tris[2]={};const int idx[6]={0,1,2,0,2,3};for(int i=0;i<6;i++){tris[i/3].vertexIndex[i%3]=(unsigned short)idx[i];}
 Mesh mesh={};mesh.flags=2|0x20;mesh.pTriangles=tris;mesh.triangleCount=2;mesh.pVertexData=(DWORD*)verts;mesh.field_0x10=4;
 StageObject object={};object.pMesh=&mesh;object.matrix.right.x=object.matrix.up.y=object.matrix.forward.z=65536;
 GfxMatrix billboard={};billboard._11=billboard._22=billboard._33=billboard._44=1;
 // Fixture tree: canvas triangle (0,0) (1,0) (0,1). Its two base vertices sit on the card's bottom row (one
 // past the right edge: clamped to the corner), the apex on the top row. Crown shade: base 0.8, apex 1,
 // mean 0.8667: the card colour is divided by it (the tree is as bright as the card on average).
 auto expectLit=[&](bool lit,DWORD factor)->int{
  CHECK(captured.size()==3);CHECK(capturedLit==lit); // last part drawn (fixture: crown, trunk)
  CHECK(capturedFactor==factor&&capturedStage1==GFX_TOP_MODULATE);
  for(auto &q:captured){
   CHECK(q.nx==0&&q.ny==0&&q.nz==-1);
   if(q.y>1)CHECK(q.diffuse==0xffffffff&&q.specular==0xc0000000);else CHECK(q.diffuse==0xffcccccc&&q.specular==0x40000000);
  }
  return 0;};
 Gfx_SetLighting(TRUE);
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);if(expectLit(true,0xff6f94b9))return 1; // card average 0xff6080a0 / 0.8667
 // Wind path (per-frame copies of the shared parts) carries the same colours and state.
 windEnabled=true;CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);if(expectLit(true,0xff6f94b9))return 1;windEnabled=false;
 // The stage relights the card (Scene_RelightSector): the next draw follows, the fitted vertices stay.
 for(auto &q:verts)q.diffuseColour=0xff102030;
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);if(expectLit(true,0xff122537))return 1;
 // Stage objects with the same card share pVertexData but draw from their own vertex buffer slot, whose colour
 // the relight wrote for that object: the slot's colour wins over pVertexData's.
 GfxVertexBuffer *slot=Gfx_CreateVertexBuffer(8);{GfxVertex *w=Gfx_LockVertexBuffer(slot);for(int i=0;i<8;i++)w[i].diffuse=i<2?0xff000000:0xff405060;Gfx_UnlockVertexBuffer(slot);}
 manager.pVertexBuffers[150]=slot;mesh.vertexBufferIndex=150;   // past the original 100 buffers
 mesh.vertexOffset=2;
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);if(expectLit(true,0xff4a5c6f))return 1;
 mesh.vertexOffset=6;CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);if(expectLit(true,0xff122537))return 1; // past the buffer: pVertexData
 manager.pVertexBuffers[150]=nullptr;Gfx_DestroyVertexBuffer(slot);mesh.vertexBufferIndex=0;mesh.vertexOffset=0;
 // A mesh that would switch lighting mode: the tree is drawn unlit, still in the card's colour.
 mesh.flags=2;CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);if(expectLit(false,0xff122537))return 1;
 // Option off: the previous white unlit tree.
 SceneryPack_Clear();matchLighting=0;mesh.flags=2|0x20;SceneryPack_RegisterArchive(&archive,"DATA/FRAHIT.BFL");
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);
 CHECK(captured.size()==3&&!capturedLit&&capturedStage1==GFX_TOP_DISABLE);for(auto &q:captured)CHECK(q.diffuse==0xffffffff&&q.specular==0);
 // Fitted lighting must distinguish different triangle diagonals even when the vertex bytes match.
 SceneryPack_Clear();matchLighting=1;strcpy(source.name,"tre_diagonal.dds");SceneryPack_RegisterArchive(&archive,"DATA/FRAHIT.BFL");
 verts[0].specularColour=verts[2].specularColour=0x40000000;
 verts[1].specularColour=verts[3].specularColour=0xc0000000;
 Mesh other=mesh;MeshTriangle otherTris[2]={};const int otherIdx[6]={0,1,3,1,2,3};
 for(int i=0;i<6;i++)otherTris[i/3].vertexIndex[i%3]=(unsigned short)otherIdx[i];
 other.pTriangles=otherTris;
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);
 CHECK(captured.size()==3&&captured[2].specular==0x40000000); // center UV, first diagonal
 object.pMesh=&other;
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);
 CHECK(captured.size()==3&&captured[2].specular==0xc0000000); // center UV, second diagonal
 SceneryPack_Clear();Gfx_Shutdown();puts("converted trees take the card's colour, crown shading and lighting state: pass");return 0;
}
// Stacked billboards (Sweden tre_sd2a/tre_sd2c): one stage mesh, a crown card quad standing on a trunk card quad,
// each showing one tree of its two-tree card. Both quads resolve, so the pair draws as one converted tree: the
// crown tree fitted to the crown quad, the trunk to the trunk quad, both originals hidden. Anything that does not
// resolve as a whole (one card unverified, quads apart, a third card) keeps the original mesh.
static int StackedIntegration(const char*fixture){
 CHECK(Gfx_SetVideoMode(640,480,FALSE));windEnabled=false;
 auto temp=std::filesystem::temp_directory_path()/("cmr-stacked-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 std::filesystem::copy(fixture,temp,std::filesystem::copy_options::recursive);base=temp.string();
 // Every converted tree: one triangle from its canvas bottom centre (0,0) to its top (y 1); the trunk's has two.
 {std::ofstream o(temp/"crown.obj");o<<"# opencmr2-source-canvas-1 128 256\nmtllib tree.mtl\nv 0 0 0\nv .1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt .5 1\nvn 0 0 1\nusemtl crown\nf 1/1/1 2/2/1 3/3/1\n";}
 {std::ofstream o(temp/"trunk.obj");o<<"# opencmr2-source-canvas-1 64 128\nmtllib tree.mtl\nv 0 0 0\nv .1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt .5 1\nvn 0 0 1\nusemtl trunk\nf 1/1/1 2/2/1 3/3/1\nf 1/1/1 3/3/1 2/2/1\n";}
 {std::ofstream o(temp/"manifest.tsv");
  o<<"tree-atlas\tswehit.bfl\ttre_sd2a.dds\tcrown.obj\t256,256,0,0,128,256,16,0,109,256\t1\n";
  o<<"tree-atlas\tswehit.bfl\ttre_sd2a.dds\tcrown.obj\t256,256,128,0,256,256,146,0,237,256\t1\n";
  o<<"tree-atlas\tswehit.bfl\ttre_sd2c.dds\ttrunk.obj\t128,128,0,0,64,128,15,0,48,128\t1\n";
  o<<"tree-atlas\tswehit.bfl\ttre_sd2c.dds\ttrunk.obj\t128,128,64,0,128,128,79,0,112,128\t1\n";}
 {std::ofstream o(temp/"source-identities.tsv");o<<"swehit.bfl/tre_sd2a.dds\t3\t"<<SceneryIdentity::SHA256("abc",3)<<"\nswehit.bfl/tre_sd2c.dds\t3\t"<<SceneryIdentity::SHA256("def",3)<<"\n";}
 D3DTextureManager manager={};SceneryPackTestAccess::Set(&manager,3);
 Texture crown={},trunk={},other={};crown.width=crown.height=256;trunk.width=trunk.height=128;other.width=other.height=64;
 strcpy(crown.name,"tre_sd2a.dds");strcpy(trunk.name,"tre_sd2c.dds");strcpy(other.name,"tre_xx.dds");
 manager.textureBuffer[0]=&crown;manager.textureBuffer[1]=&trunk;manager.textureBuffer[2]=&other;
 SceneryPack_RegisterSource(&crown,"abc",3);SceneryPack_RegisterSource(&trunk,"def",3);
 // As on Swe02: crown quad 2.72 wide over y 2.72..8.17, trunk quad 1.36 wide over y 0..2.72, both on the left tree.
 MeshVertexF verts[8]={};float xy[8][2]={{-1.36f,2.72f},{1.36f,2.72f},{1.36f,8.17f},{-1.36f,8.17f},{-.68f,0},{.68f,0},{.68f,2.72f},{-.68f,2.72f}};
 auto build=[&](MeshVertexF *q,float u0,float u1){float uv[4][2]={{u0,1},{u1,1},{u1,0},{u0,0}};
  for(int i=0;i<8;i++){q[i]=MeshVertexF();q[i].x=xy[i][0];q[i].y=xy[i][1];q[i].textureCoordinates[0][0]=uv[i%4][0];q[i].textureCoordinates[0][1]=uv[i%4][1];
   q[i].diffuseColour=i<4?0xff8090a0:0xff403020;}};
 build(verts,0,.5f);
 MeshTriangle tris[4]={};int ix[4][3]={{0,1,2},{0,2,3},{4,5,6},{4,6,7}};
 for(int t=0;t<4;t++){for(int j=0;j<3;j++)tris[t].vertexIndex[j]=(unsigned short)ix[t][j];tris[t].textures[0]=t<2?0:1;}
 Mesh mesh={};mesh.flags=2;mesh.pTriangles=tris;mesh.triangleCount=4;mesh.pVertexData=(DWORD*)verts;mesh.field_0x10=8;mesh.vertexBufferIndex=-1;
 StageObject object={};object.pMesh=&mesh;object.matrix.right.x=object.matrix.up.y=object.matrix.forward.z=65536;
 GfxMatrix billboard={};billboard._11=billboard._22=billboard._33=billboard._44=1;
 std::vector<std::vector<GfxVertex>> drawn;std::vector<GfxTexture*> textures;std::vector<DWORD> factors;
 GfxDrawHook=[&](const std::vector<GfxVertex>&v){drawn.push_back(v);textures.push_back(bound);factors.push_back(capturedFactor);};
 auto draw=[&](Mesh &m){object.pMesh=&m;drawn.clear();textures.clear();bool ok=SceneryPack_Draw(&object,(float*)&billboard);Gfx_Present(FALSE);return ok;};
 auto near=[](float a,float b){return a>b-2e-3f&&a<b+2e-3f;};
 CHECK(draw(mesh));CHECK(drawn.size()==2);
 // The crown tree stands on the crown quad: its canvas bottom centre (card u .25, the quad's middle) at x 0, y 2.72,
 // its top at 8.17. The trunk (two triangles) stands on the trunk quad, 0..2.72.
 const std::vector<GfxVertex> &c=drawn[0].size()==3?drawn[0]:drawn[1],&t=drawn[0].size()==3?drawn[1]:drawn[0];
 CHECK(c.size()==3&&t.size()==6);
 CHECK(near(c[0].x,0)&&near(c[0].y,2.72f)&&near(c[2].y,8.17f));
 CHECK(near(t[0].x,0)&&near(t[0].y,0)&&near(t[2].y,2.72f));
 CHECK(textures[0]!=textures[1]);
 // Each card keeps its own colour: the crown greyish blue, the trunk brown (both / the trees' mean crown shade).
 CHECK(factors[0]!=factors[1]&&(factors[drawn[0].size()==3?0:1]&0xff)>(factors[drawn[0].size()==3?1:0]&0xff));
 {unsigned routed=0;SceneryPack_GetAtlasStatus(&routed,nullptr);CHECK(routed==2);} // one route per card quad
 // The right-hand tree of both cards: same layout, card u .5..1.
 Mesh right=mesh;MeshVertexF rightVerts[8];build(rightVerts,.5f,1);right.pVertexData=(DWORD*)rightVerts;
 CHECK(draw(right));CHECK(drawn.size()==2);
 // Quads apart (the trunk dropped below the crown): two cards, not one tree; original mesh.
 Mesh apart=mesh;MeshVertexF apartVerts[8];build(apartVerts,0,.5f);for(int i=4;i<8;i++)apartVerts[i].y-=1;apart.pVertexData=(DWORD*)apartVerts;
 CHECK(!draw(apart));CHECK(drawn.empty());
 // The trunk quad half a card off its tree: it does not resolve, so neither part replaces.
 Mesh cut=mesh;MeshVertexF cutVerts[8];build(cutVerts,0,.5f);for(int i=4;i<8;i++)cutVerts[i].textureCoordinates[0][0]+=.25f;cut.pVertexData=(DWORD*)cutVerts;
 CHECK(!draw(cut));CHECK(drawn.empty());
 // A third card in the mesh, or an unverified trunk card: original mesh.
 MeshTriangle three[5];memcpy(three,tris,sizeof tris);three[4]=tris[3];three[4].textures[0]=2;
 Mesh triple=mesh;triple.pTriangles=three;triple.triangleCount=5;CHECK(!draw(triple));
 SceneryPack_RegisterSource(&trunk,"bad",3);CHECK(!draw(mesh));CHECK(drawn.empty());
 SceneryPack_RegisterSource(&trunk,"def",3);CHECK(draw(mesh));CHECK(drawn.size()==2);
 // Wind: both parts sway with the whole billboard's height, so the crown's base moves with the trunk's top.
 windEnabled=true;CHECK(draw(mesh));CHECK(drawn.size()==2);windEnabled=false;
 CHECK(verts[0].textureCoordinates[0][0]==0&&mesh.triangleCount==4); // sources untouched
 GfxDrawHook=nullptr;SceneryPack_Clear();Gfx_Shutdown();std::filesystem::remove_all(temp);
 puts("stacked crown+trunk billboards: one converted tree from both cards, fitted per quad; apart/cut/third card/unverified keep the original: pass");return 0;
}

// Car reflection faces (Graphics_RenderNodeCubeMapFaces): the six faces of one cube render draw the
// same fixed parts in the same frame, with the same vertex colours and clock, so the relief's
// vertices are computed once per part and drawn again from that copy, byte for byte. Outside the
// faces, and in the next cube render, they are computed from the live colours again.
static int RepeatIntegration(){
 fixedMode=true;memset(fixedAlpha,255,sizeof fixedAlpha);CHECK(Gfx_SetVideoMode(640,480,FALSE));
 GfxMatrix identity={};identity._11=identity._22=identity._33=identity._44=1;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);
 Texture tex={};strcpy(tex.name,"tresh_test.dds");tex.pSurface=Gfx_CreateTexture(8,8,GFX_FORMAT_BGRA8,1,0);
 D3DTextureManager manager={};manager.textureBuffer[0]=&tex;SceneryPackTestAccess::Set(&manager,1);
 MeshVertexF v[4]={};float p[4][3]={{0,4,10},{8,4,10},{0,0,10},{8,0,10}};
 for(int i=0;i<4;i++){v[i].x=p[i][0];v[i].y=p[i][1];v[i].z=p[i][2];v[i].diffuseColour=0xff808080;v[i].textureCoordinates[0][0]=i%2;v[i].textureCoordinates[0][1]=i/2;}
 unsigned short ix[]={0,1,3,0,3,2};MeshPart part={};part.texture=0;part.indexCount=6;part.pData=ix;
 Mesh mesh={};mesh.flags=0x801;mesh.pVertexData=(DWORD*)v;mesh.field_0x10=4;
 auto draw=[&](){captured.clear();bool ok=SceneryPack_DrawFixedPart(&mesh,&part);Gfx_Present(FALSE);return ok;};
 SceneryPack_Clear();
 CHECK(draw()&&captured.size()==54);auto outside=captured;
 unsigned long long reused=0,checked=0,mismatched=0;
 SceneryPack_BeginReflectionFaces(false);
 CHECK(draw());CHECK(captured.size()==outside.size()&&!memcmp(captured.data(),outside.data(),captured.size()*sizeof(GfxVertex)));
 for(int face=1;face<6;face++){CHECK(draw());CHECK(!memcmp(captured.data(),outside.data(),captured.size()*sizeof(GfxVertex)));}
 SceneryPack_GetReflectionFaceStatus(&reused,&checked,&mismatched);CHECK(reused==5&&checked==0&&mismatched==0);
 // The copy is the first face's: a colour written mid-render (which the game never does) is not read again.
 v[0].diffuseColour=v[1].diffuseColour=v[2].diffuseColour=v[3].diffuseColour=0xff204060;
 CHECK(draw());CHECK(!memcmp(captured.data(),outside.data(),captured.size()*sizeof(GfxVertex)));
 SceneryPack_EndReflectionFaces();
 // Outside the faces every draw reads the live colours.
 CHECK(draw());CHECK(memcmp(captured.data(),outside.data(),captured.size()*sizeof(GfxVertex))!=0);auto relit=captured;
 // The next cube render starts from the live colours too.
 SceneryPack_BeginReflectionFaces(false);CHECK(draw());CHECK(!memcmp(captured.data(),relit.data(),captured.size()*sizeof(GfxVertex)));SceneryPack_EndReflectionFaces();
 // Checking mode (video.gpu_pass_log) recomputes every repeat and counts copies that differ.
 SceneryPack_BeginReflectionFaces(true);CHECK(draw());CHECK(draw());
 v[0].diffuseColour=0xff808080;CHECK(draw());CHECK(!memcmp(captured.data(),relit.data(),captured.size()*sizeof(GfxVertex)));SceneryPack_EndReflectionFaces();
 SceneryPack_GetReflectionFaceStatus(&reused,&checked,&mismatched);CHECK(reused==8&&checked==2&&mismatched==1);
 // In the faces the copy goes with its box: drawn while the face sees it, dropped when it does not.
 {
  GfxMatrix projection={};projection._11=projection._22=1;projection._33=80.f/79.9f;projection._34=1;projection._43=-.1f*80.f/79.9f;
  GfxMatrix away=identity;away._41=-100;   // view moved 100 units to the right of the strip
  GfxViewport face={0,0,64,64,0,1};Gfx_SetViewport(&face);Gfx_SetTransform(GFX_TRANSFORM_PROJECTION,&projection);
  Gfx_SetOffscreenCull(TRUE);SceneryPack_BeginReflectionFaces(false);
  draws=0;CHECK(draw()&&captured.size()==54&&draws==1);
  Gfx_SetTransform(GFX_TRANSFORM_VIEW,&away);draws=0;CHECK(draw()&&captured.empty()&&draws==0);
  Gfx_SetTransform(GFX_TRANSFORM_VIEW,&identity);draws=0;CHECK(draw()&&captured.size()==54&&draws==1);
  SceneryPack_EndReflectionFaces();Gfx_SetOffscreenCull(FALSE);Gfx_SetTransform(GFX_TRANSFORM_PROJECTION,&identity);
  SceneryPack_GetReflectionFaceStatus(&reused,&checked,&mismatched);CHECK(reused==10);
 }
 // A part drawn under another world matrix inside the faces is rebuilt, not reused.
 SceneryPack_BeginReflectionFaces(false);CHECK(draw());GfxMatrix moved=identity;moved._41=2;Gfx_SetTransform(GFX_TRANSFORM_WORLD,&moved);
 CHECK(draw());Gfx_SetTransform(GFX_TRANSFORM_WORLD,&identity);SceneryPack_EndReflectionFaces();
 SceneryPack_GetReflectionFaceStatus(&reused,&checked,&mismatched);CHECK(reused==10);
 SceneryPack_Clear();Gfx_Shutdown();
 puts("SceneryPack reflection faces: one relief computation per part per cube render, live colours outside it, checking mode counts differences");return 0;
}

int main(int argc,char **argv){
 if(argc>2&&!strcmp(argv[2],"fixed"))return FixedIntegration();
 if(argc>2&&!strcmp(argv[2],"repeat"))return RepeatIntegration();
 if(argc>2&&!strcmp(argv[2],"generic"))return GenericIntegration();
 if(argc>2&&!strcmp(argv[2],"greece"))return GreeceIntegration();
 if(argc>2&&!strcmp(argv[2],"rows"))return RowIntegration(argv[1]);
 if(argc>2&&!strcmp(argv[2],"atlas"))return AtlasIntegration(argv[1]);
 if(argc>2&&!strcmp(argv[2],"shade"))return ShadeIntegration(argv[1]);
 if(argc>2&&!strcmp(argv[2],"stacked"))return StackedIntegration(argv[1]);
if(argc<2)return 0;base=argv[1];legacy=argc>2&&!strcmp(argv[2],"legacy");separate=argc>2&&!strcmp(argv[2],"separate");CHECK(Gfx_SetVideoMode(640,480,FALSE));
 bool identityMode=argc>2&&!strcmp(argv[2],"identity");
 std::filesystem::path temporary;
 if(identityMode){
   CHECK(SceneryIdentity::SHA256("",0)=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
   CHECK(SceneryIdentity::SHA256("abc",3)=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
   CHECK(SceneryIdentity::SHA256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",56)=="248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
   std::string multi(1000,'a');CHECK(SceneryIdentity::SHA256(multi.data(),multi.size())=="41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
   temporary=std::filesystem::temp_directory_path()/("cmr-identity-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
   std::filesystem::copy(base,temporary,std::filesystem::copy_options::recursive);base=temporary.string();
   std::ofstream wind(temporary/"tree-wind-identities.tsv",std::ios::binary);wind<<"frahit.bfl/tre_unknown.dds\t3\t"<<SceneryIdentity::SHA256("ghi",3)<<"\n";wind.close();
   std::ofstream ids(temporary/"source-identities.tsv",std::ios::binary);ids<<"frahit.bfl/tre_md1.dds\t3\t"<<SceneryIdentity::SHA256("abc",3)<<"\nfrahit.bfl/spc_mn9a.dds\t3\t"<<SceneryIdentity::SHA256("def",3)<<"\n";ids.close();
 }
 D3DTextureManager manager={};SceneryPackTestAccess::Set(&manager,1);
 Texture source={};source.width=source.height=256;strcpy(source.name,"C:\\textures\\TRE_MD1.TGA");GenericFile archive={};source.pArchive=&archive;manager.textureBuffer[0]=&source;
 MeshTriangle triangle={};triangle.vertexIndex[1]=1;triangle.vertexIndex[2]=2;MeshVertexF verts[3]={};verts[1].y=2;verts[2].x=1;verts[0].textureCoordinates[0][1]=1;verts[2].textureCoordinates[0][0]=1;verts[2].textureCoordinates[0][1]=1;Mesh mesh={};mesh.flags=2;mesh.pTriangles=&triangle;mesh.triangleCount=1;mesh.pVertexData=(DWORD*)verts;mesh.field_0x10=3;
 StageObject object={};object.pMesh=&mesh;object.matrix.right.x=object.matrix.up.y=object.matrix.forward.z=65536;object.matrix.position.x=3*65536;
 GfxMatrix billboard={};billboard._11=billboard._22=billboard._33=billboard._44=1;billboard._41=99;
 CHECK(!SceneryPack_Draw(&object,(float*)&billboard));SceneryPack_RegisterArchive(&archive,"DATA/FRAHIT.BFL");
 if(identityMode){
   // Actual stage archive is not the recipe's source container.
   SceneryPack_RegisterArchive(&archive,"DATA/FRA01HI.BFL");
   CHECK(!SceneryPack_Draw(&object,(float*)&billboard));
   SceneryPack_RegisterSource(&source,"bad",3);CHECK(!SceneryPack_Draw(&object,(float*)&billboard));
   SceneryPack_RegisterSource(&source,"abc",3);CHECK(SceneryPack_Draw(&object,(float*)&billboard));
   // Loose texture, no runtime archive; identity still reaches the animation.
   source.pArchive=nullptr;strcpy(source.name,"spc_mn9a.dds");SceneryPack_RegisterSource(&source,"def",3);
   CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);auto firstFrame=bound;
   for(int i=0;i<5;i++)SceneryPack_Advance(65536);
   CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(bound!=firstFrame);
   unsigned long long tick=0;unsigned frame=0,changes=0;CHECK(SceneryPack_GetAnimationStatus(&tick,&frame,&changes));CHECK(tick==5&&changes>0);
   for(int i=0;i<25;i++)SceneryPack_Advance(65536);
   CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(SceneryPack_GetAnimationStatus(&tick,&frame,&changes)&&tick==30&&changes>1);
   CHECK(logs.find("bound-frame-changes=")!=std::string::npos);
   // Raised-arm cheer frame (video.spectator_react): a fast car at the card makes it bind the atlas's raised
   // frame (synthetic r.tga, 10/20/30), never part of the idle cycle; flag off or no car: the cycle frame.
   {auto isRaised=[&](){if(!bound||bound->levels[0][0].size()<4)return false;auto &px=bound->levels[0][0];
     return px[1]==20&&((px[0]==10&&px[2]==30)||(px[0]==30&&px[2]==10));};
    auto draw=[&](){bound=nullptr;bool ok=SceneryPack_Draw(&object,(float*)&billboard);Gfx_Present(FALSE);return ok;};
    for(int i=0;i<12;i++){SceneryPack_Advance(65536);CHECK(draw());CHECK(!isRaised());}
    SceneryPack_SetReactionSource(0,object.position.x,object.position.z,65536*6/5,true);
    CHECK(draw());CHECK(!isRaised()); // flag off
    reactEnabled=1;CHECK(draw());CHECK(isRaised());
    for(int i=0;i<12;i++){SceneryPack_Advance(65536);SceneryPack_SetReactionSource(0,object.position.x,object.position.z,65536*6/5,true);CHECK(draw());CHECK(isRaised());} // held
    SceneryPack_SetReactionSource(0,object.position.x,object.position.z,30*65536,false);CHECK(draw());CHECK(!isRaised());
    SceneryPack_SetReactionSource(0,object.position.x,object.position.z,65536/5,true);CHECK(draw());CHECK(!isRaised()); // 0.2 units per tick (5 a second): watched, no cheer
    SceneryPack_SetReactionSource(0,0,0,0,false);reactEnabled=0;}
   strcpy(source.name,"tre_unknown.dds");source.pSurface=bound;SceneryPack_RegisterSource(&source,"ghi",3);
   CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);auto beforeWind=captured;auto originalX=verts[1].x;
   for(int i=0;i<20;i++)SceneryPack_Advance(65536);
   CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);
   CHECK(captured[0].x==beforeWind[0].x&&captured[2].x==beforeWind[2].x); // fixed base
   CHECK(captured[1].x!=beforeWind[1].x&&verts[1].x==originalX); // moving top, immutable source
   CHECK(logs.find("tree wind active")!=std::string::npos);
   // Steady state: a warm wind card draw allocates nothing (reused scratch, not a vector per draw),
   // and the output is the same bytes as the reference formula (base untouched, top swayed).
   {auto warm=captured;unsigned long long before=allocations;
    CHECK(SceneryPack_Draw(&object,(float*)&billboard));unsigned long long during=allocations-before;Gfx_Present(FALSE);
    CHECK(during==0);CHECK(captured.size()==warm.size()&&!memcmp(captured.data(),warm.data(),warm.size()*sizeof(GfxVertex)));
    float bottom=verts[0].y,top=bottom;for(int i=0;i<mesh.field_0x10;i++){bottom=std::min(bottom,verts[i].y);top=std::max(top,verts[i].y);}
    float phase=((unsigned)object.position.x^(unsigned)object.position.z)%6283*.001f;const unsigned long long tick=74; // SceneryPack_Advance(65536) steps above: 5+25, 12+12 in the raised-arm block, 20 for wind
    for(int k=0;k<3;k++){auto &v=verts[triangle.vertexIndex[k]];
     GfxVertex e={v.x+SceneryMotion::Offset(v.y,bottom,top-bottom,tick*65536,(unsigned)(phase*1000),true),v.y,v.z,v.nx,v.ny,v.nz,v.diffuseColour,v.specularColour,v.textureCoordinates[0][0],v.textureCoordinates[0][1],0,0};
     CHECK(!memcmp(&e,&captured[k],sizeof e));}}
   if(argc>3){std::ofstream evidence(argv[3]);for(auto &v:beforeWind)evidence<<"before "<<v.x<<" "<<v.y<<" "<<v.z<<"\n";for(auto &v:captured)evidence<<"after "<<v.x<<" "<<v.y<<" "<<v.z<<"\n";}

   // Stage objects with the same card share pVertexData, but each draws from its own vertex buffer slot, which
   // the relight (Scene_RelightSector) writes for that object: the wind card takes the slot's colours.
   {GfxVertexBuffer *slot=Gfx_CreateVertexBuffer(4);GfxVertex *w=Gfx_LockVertexBuffer(slot);for(int i=0;i<4;i++){w[i].diffuse=0xff112233+i;w[i].specular=0x80000000;}Gfx_UnlockVertexBuffer(slot);
    manager.pVertexBuffers[5]=slot;mesh.vertexBufferIndex=5;mesh.vertexOffset=1;
    CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(captured.size()==3);
    for(int k=0;k<3;k++){unsigned ix=triangle.vertexIndex[k];CHECK(captured[k].diffuse==0xff112233+1+ix&&captured[k].specular==0x80000000);}
    mesh.vertexOffset=2;CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE); // slot range past the buffer: pVertexData
    for(int k=0;k<3;k++)CHECK(captured[k].diffuse==verts[triangle.vertexIndex[k]].diffuseColour);
    manager.pVertexBuffers[5]=nullptr;Gfx_DestroyVertexBuffer(slot);mesh.vertexBufferIndex=0;mesh.vertexOffset=0;}
   windEnabled=false;CHECK(!SceneryPack_Draw(&object,(float*)&billboard));windEnabled=true;
   SceneryPack_RegisterSource(&source,"bad",3);CHECK(!SceneryPack_Draw(&object,(float*)&billboard));
   unsigned td=0,wd=0,og=0,fc=1;SceneryPack_GetTreeStatus(&td,&wd,&og,&fc);CHECK(wd==5&&td==1&&fc==0); // no eye set: LOD gate never declines
   strcpy(source.name,"spc_mn9a.dds");
   SceneryPack_RegisterSource(&source,"xyz",3);CHECK(!SceneryPack_Draw(&object,(float*)&billboard));
   CHECK(logs.find("spectator sidecar active")!=std::string::npos);
   CHECK(samplingValid&&treeSamples>0&&atlasSamples>0);
   SceneryPack_Clear();SceneryPack_RegisterArchive(&archive,"DATA/FRAHIT.BFL");source.pArchive=&archive;
   CHECK(!SceneryPack_Draw(&object,(float*)&billboard)); // new pack must not bypass missing identity
   Gfx_Shutdown();std::filesystem::remove_all(temporary);puts("exact-byte scenery routing: stage archives, loose textures, animation frames, modified bytes and reset pass");return 0;
 }

 if(argc>2&&!strcmp(argv[2],"owned")){
  std::ifstream input(base+"/manifest.tsv");std::string line;unsigned routed=0;
  std::ifstream ids(base+"/source-identities.tsv");std::map<std::string,std::string> hashes;while(std::getline(ids,line)){auto p=SceneryFormat::Split(line,'\t');if(p.size()==3)hashes[p[0]]=p[2];}
  // Owned source bytes provided in a private directory, not repository fixtures.
  while(std::getline(input,line)){SceneryFormat::Entry entry;if(!SceneryFormat::ParseEntry(line,entry))continue;
   std::ifstream f(std::string(argv[3])+"/"+entry.archive+"/"+entry.source+".dds",std::ios::binary);std::vector<char> bytes((std::istreambuf_iterator<char>(f)),{});CHECK(!bytes.empty());
   CHECK(SceneryIdentity::SHA256(bytes.data(),bytes.size())==hashes[entry.archive+"/"+entry.source+".dds"]);
   // DDS width/height are original dimensions used by source-fit routing.
   source.width=(unsigned char)bytes[16]|((unsigned char)bytes[17]<<8);source.height=(unsigned char)bytes[12]|((unsigned char)bytes[13]<<8);
   snprintf(source.name,sizeof source.name,"%s.dds",entry.source.c_str());SceneryPack_RegisterSource(&source,bytes.data(),bytes.size());
   // Placed rows (multi-tree atlases): the billboard shows that tree's alpha box, as the stage billboards do.
   MeshVertexF saved[3];memcpy(saved,verts,sizeof verts);
   if(entry.placed)for(auto &q:verts){auto &b=entry.placement.box;q.textureCoordinates[0][0]=b.u0+q.textureCoordinates[0][0]*(b.u1-b.u0);q.textureCoordinates[0][1]=b.v0+q.textureCoordinates[0][1]*(b.v1-b.v0);}
   bool drawn=SceneryPack_Draw(&object,(float*)&billboard);Gfx_Present(FALSE);memcpy(verts,saved,sizeof verts);
   CHECK(drawn);CHECK(!captured.empty());routed++;
  }
  CHECK(routed>100);SceneryPack_Clear();Gfx_Shutdown();printf("owned actual manifest source-fit runtime draws=%u; GPU execution stubbed\n",routed);return 0;
 }
 if(legacy){CHECK(!SceneryPack_Draw(&object,(float*)&billboard));
 CHECK(logs.find("frahit.bfl/tre_md1")!=std::string::npos&&logs.find("source-canvas-1 header")!=std::string::npos);
 auto logged=logs;CHECK(!SceneryPack_Draw(&object,(float*)&billboard));CHECK(logs==logged);strcpy(source.name,"spc_mn9a.dds");CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(draws==1);SceneryPack_Clear();Gfx_Shutdown();puts("headerless legacy tree rejected; spectator preserved: pass");return 0;}
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(draws==2);CHECK(streamedBytes==0);CHECK(world._41==3&&world._11==1);CHECK(mesh.flags==2&&object.pMesh==&mesh);
 source.width=128;CHECK(!SceneryPack_Draw(&object,(float*)&billboard));CHECK(logs.find("dimensions differ")!=std::string::npos);source.width=256;
 CHECK(!captured.empty());CHECK(captured[0].x==.5f&&captured[0].y==0);
 auto restTree=captured;for(int i=0;i<15;i++)SceneryPack_Advance(65536);
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);auto movedTree=captured;
 CHECK(restTree.size()==movedTree.size());bool crownMoved=false;
 for(size_t i=0;i<restTree.size();i++){
  if(restTree[i].y==0)CHECK(restTree[i].x==movedTree[i].x);
  else if(restTree[i].x!=movedTree[i].x)crownMoved=true;
 }CHECK(crownMoved);
 CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);
 CHECK(captured.size()==movedTree.size()&&!memcmp(captured.data(),movedTree.data(),captured.size()*sizeof(GfxVertex)));
 // Sway fades with the distance to the eye (video.tree_wind_radius, 150 here): whole near by, half at 120, and past the
 // radius the tree is drawn still, which is what keeps a far forest cheap.
 {size_t top=0;for(size_t i=0;i<restTree.size();i++)if(std::fabs(movedTree[i].x-restTree[i].x)>std::fabs(movedTree[top].x-restTree[top].x))top=i;
  const float full=movedTree[top].x-restTree[top].x;CHECK(std::fabs(full)>1e-3f);
  bool drawn=true;
  auto swayAt=[&](float distance)->float{float from[3]={object.position.x/65536.f-distance,object.position.y/65536.f,object.position.z/65536.f};
   SceneryPack_SetEye(from,nullptr);captured.clear();drawn=drawn&&SceneryPack_Draw(&object,(float*)&billboard);Gfx_Present(FALSE);
   drawn=drawn&&captured.size()==restTree.size();return drawn?captured[top].x-restTree[top].x:9e9f;};
  CHECK(std::fabs(swayAt(10)-full)<1e-5f);CHECK(std::fabs(swayAt(120)-full*.5f)<1e-4f);CHECK(swayAt(200)==0);CHECK(drawn);
  SceneryPack_SetEye(nullptr,nullptr);}
 // A swaying tree stays in its vertex buffer: once the buffer has settled, no vertex is copied into the frame, however it moves.
 for(int i=0;i<8;i++){SceneryPack_Advance(65536);CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);}
 CHECK(streamedBytes==0);CHECK(captured.size()==restTree.size()&&memcmp(captured.data(),movedTree.data(),captured.size()*sizeof(GfxVertex)));
 windEnabled=false;CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(!memcmp(captured.data(),restTree.data(),captured.size()*sizeof(GfxVertex)));windEnabled=true;
 // Distance LOD (5.9 fps forest run, 1.85M tree tris): past video.tree_3d_radius (default 250 world units)
 // a tree declines the 3D shell replacement so the original card draws instead; hysteresis 0.8x/1.2x per tree.
 float eye[3]={0,0,0};
 auto place=[&](int x){object.position.x=x*65536;object.position.z=0;object.matrix.position.x=x*65536;};
 auto settle=[&](){Gfx_Present(FALSE);};
 unsigned readsBefore=lodOptionReads;
 SceneryPack_SetEye(eye,nullptr);CHECK(lodOptionReads==readsBefore+1);
 place(3);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();CHECK(world._41==3);CHECK(lodOptionReads==readsBefore+1); // near: 3D shell
 SceneryPack_SetEye(eye,nullptr);place(275);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();CHECK(world._41==275); // latched near inside 1.2x band
 unsigned farBefore=0,farAfter=0;SceneryPack_GetTreeStatus(nullptr,nullptr,nullptr,&farBefore);
 SceneryPack_SetEye(eye,nullptr);place(1000);{bool far=SceneryPack_Draw(&object,(float*)&billboard);settle();CHECK(!far||world._41==99);}
 SceneryPack_GetTreeStatus(nullptr,nullptr,nullptr,&farAfter);CHECK(farAfter==farBefore+1); // far: never the shell
 SceneryPack_SetEye(eye,nullptr);place(225);{bool far=SceneryPack_Draw(&object,(float*)&billboard);settle();CHECK(!far||world._41==99);}
 {unsigned n=0;SceneryPack_GetTreeStatus(nullptr,nullptr,nullptr,&n);CHECK(n==farAfter+1);} // latched far inside 0.8x band declines again
 SceneryPack_SetEye(eye,nullptr);place(150);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();CHECK(world._41==150); // back inside 0.8x: shell again
 SceneryPack_SetEye(nullptr,nullptr);place(1000);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();CHECK(world._41==1000); // no eye: ungated
 SceneryPack_SetEye(nullptr,nullptr);place(3);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();
 // Split-screen (Devin review on #382): the near/far latch is per camera, so player two's far
 // draw must not flip player one's latched-near tree to a card inside the hysteresis band.
 int camera1=1,camera2=2;float eye2[3]={1000,0,0};
 SceneryPack_SetEye(eye,&camera1);place(150);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();CHECK(world._41==150); // cam1 latches near
 SceneryPack_SetEye(eye,&camera1);place(275);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();CHECK(world._41==275); // cam1 near, inside 1.2x band
 SceneryPack_SetEye(eye2,&camera2);place(275);{bool p2=SceneryPack_Draw(&object,(float*)&billboard);settle();CHECK(!p2||world._41==99);} // cam2 first sight at 725: far card
 SceneryPack_SetEye(eye,&camera1);place(275);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();CHECK(world._41==275); // cam1 latch survives cam2's far draw
 SceneryPack_SetEye(eye2,&camera2);place(275);{bool p2=SceneryPack_Draw(&object,(float*)&billboard);settle();CHECK(!p2||world._41==99);} // cam2 still far, unaffected by cam1
 SceneryPack_SetEye(nullptr,nullptr);place(3);CHECK(SceneryPack_Draw(&object,(float*)&billboard));settle();
 Mesh cropped=mesh;MeshVertexF cropverts[3];memcpy(cropverts,verts,sizeof verts);
 for(auto &v:cropverts)v.textureCoordinates[0][0]=v.textureCoordinates[0][0]*.5f;
 cropped.pVertexData=(DWORD*)cropverts;object.pMesh=&cropped;CHECK(!SceneryPack_Draw(&object,(float*)&billboard));object.pMesh=&mesh;CHECK(logs.find("cropped, nonplanar or invalid")!=std::string::npos);
 strcpy(source.name,"spc_mn9a.dds");draws=0;CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(draws==1&&world._41==99);auto first=bound;
 for(int i=0;i<10;i++)CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(bound==first);
 for(int i=0;i<5;i++)SceneryPack_Advance(65536);CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);CHECK(bound!=first);
 std::ifstream manifest(base+"/manifest.tsv");std::string line;unsigned entries=0;
 while(std::getline(manifest,line)){SceneryFormat::Entry e;if(!SceneryFormat::ParseEntry(line,e))continue;
  SceneryPack_RegisterArchive(&archive,e.archive.c_str());strcpy(source.name,(e.source+".dds").c_str());
  CHECK(SceneryPack_Draw(&object,(float*)&billboard));Gfx_Present(FALSE);entries++;}
 printf("loaded/drawn%u actualmanifestentries\n",entries);
 SceneryPack_Clear();CHECK(!SceneryPack_Draw(&object,(float*)&billboard));Gfx_Shutdown();CHECK(cutValid&&cutDraws>0);puts("actual pack runtime draw, matrix, frames, clear: pass");
}

bool France1Textures_IsVerifiedCutout(Texture*){return fixedMode&&verifiedFixed;}
bool France1Textures_StageAllows(unsigned f){return fixedMode&&f&&(stageMask&f)==f;}
bool France1Textures_IsStripCutout(Texture*){return fixedMode&&verifiedFixed&&stripCutout;}
bool France1Textures_CutoutAlpha(Texture*,const unsigned char**a,int*w,int*h){if(!fixedMode)return false;++alphaReads;*a=fixedAlpha;*w=64;*h=32;return true;}
