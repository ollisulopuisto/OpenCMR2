#include "SceneryMotion.h"
#include "SpectatorReact.h"
#include "SceneryMip.h"
#include "ParallelFor.h"
#include "OrderedBatch.h"
#include "CrowdMesh.h"
#include "SceneryPack.h"
#include "RoadCrestDraw.h"
#include <cmath>
#include "CrowdSelection.h"
#include "ScenerySHA256.h"
#include "SceneryPackFormat.h"
#include "ScenerySourceFit.h"
#include "SceneryTreeShade.h"
#include "SceneryAtlas.h"
#include "SceneryCull.h"
#include "FixedStrip.h"
#include "StripHedge.h"
#include "StripVolume.h"
#include "StripSite.h"
#include "TreeRowFit.h"
#include <array>
#include "France1Textures.h"
#include "StageGates.h"
#ifndef OPENCMR2_FIXED_STRIP_SOURCE_HEADER
#define OPENCMR2_FIXED_STRIP_SOURCE_HEADER "FixedStripSources.inc"
#endif
#include OPENCMR2_FIXED_STRIP_SOURCE_HEADER
#include "Gre01BrushSources.inc"
#include "RallyRoute.h"
#include "BrushRelief.h"
#include "Graphics.h"
#include "Texture.h"
#include "Mesh.h"
#include "MeshVertex.h"
#include "Sector.h"
#include "port/sys.h"
#include "port/gfx.h"
#include <map>
#include <unordered_map>
#include <memory>
#include <set>
#ifdef rand
#undef rand
#endif
#pragma push_macro("rand")
#undef rand
#include <algorithm>
#pragma pop_macro("rand")
#include <cstring>
#include <limits>
using namespace SceneryFormat;
namespace {
std::map<GenericFile*,std::string> archives;
std::map<const Texture*,std::string> sourceIdentities;
struct Identity {std::string archive,source,hash;};
std::vector<Identity> identities;
std::map<std::string,std::set<std::string>> windIdentities;
std::set<std::string> windLogged,treeOriginalLogged;
std::set<std::string> unmatched;
struct PackTexture { GfxTexture *surface=nullptr; int width=0,height=0; };
std::vector<GfxTexture*> ownedTextures;
uint64_t animationTime=0;
const StageObject *diagnosticObject=nullptr;
bool diagnosticArticulated=false;
unsigned diagnosticFrame=0,diagnosticChanges=0;uint64_t diagnosticTime=0;
static unsigned long long timeWindMathNs=0,timeSubmitNs=0;
static unsigned long long windBatchSmall=0,windBatchLarge=0,windBatchTrees=0;
// Timers. depth counters keep a flush that runs inside a draw from being counted twice.
static unsigned long long timeReplacementNs=0,timeOtherNs=0,timeCalls=0;static int drawDepth=0,replacementDepth=0;static std::vector<GfxVertex> windScratch;
unsigned long long crowdDrawsTotal=0,crowdTrianglesTotal=0,treeTrianglesTotal=0,treeRustledVerticesTotal=0;
unsigned loggedSecond=0,treeReplacementDraws=0,treeWindDraws=0,crowdDraws=0;unsigned long long crowdTriangles=0;
// Distance LOD latch for the 3D tree replacement (video.tree_3d_radius): per-tree near/far state
// with a hysteresis band so a tree hovering at the boundary does not flicker card/shell.
// Stage-scoped cache: stage objects live in one arena (Sector.cpp:144-161, g_stageObjects), so
// addresses are stable until sector unload, where Sector.cpp:312 calls SceneryPack_Clear and drops it.
static std::unordered_map<const void*,std::unordered_map<StageObject*,bool>> treeLodNear;
static int treeLodRadius=250;static bool treeViewCull=true;static unsigned treeViewCulled=0;static unsigned treeLodCardDraws=0;static bool treeLodLogged=false;
std::unordered_map<const Mesh*,CrowdMesh::Template<GfxVertex>> crowdMeshes;

// vb: GPU-resident copy of `vertices` for trees drawn without wind (past video.tree_wind_radius),
// created on first such draw and destroyed in SceneryPack_Clear. Static trees used to copy every
// vertex into the frame's streaming buffer each frame (tens of MB per frame on France1, held once
// per frame in flight by the SDL_GPU cycling).
struct Part { int rowTree=-1;std::vector<GfxVertex> vertices; PackTexture *texture=nullptr; std::vector<SceneryMotion::WindVertex> wind; float windBottom=0,windHeight=0; GfxVertexBuffer *vb=nullptr; };
// Card lighting (SceneryTreeShade.h): shade = multiply by the card's colour cardColour; litCard = keep the pass's
// lighting state as the card does instead of drawing unlit.
struct CardLight{bool shade=false,litCard=false;DWORD cardColour=0xffffffff;};
struct PendingTree{GfxMatrix m;std::vector<Part> *parts;SceneryMotion::WindFrame frame;CardLight light;};
static OrderedBatch<PendingTree,std::vector<std::vector<GfxVertex>>> pendingTrees;
// fitted: per stage mesh, the parts mapped onto that mesh's card. The fit is a pure function of the
// card's vertex bytes (Build/Map read positions and UVs; bottom/height come from the same bytes), and
// stages repeat identical cards in many sector meshes, so meshes with byte-identical cards share one
// vector (fittedByCard). Before, every mesh held its own copy of the parts plus its own wind cache:
// ~150 MB of copies after 75 s of France1, growing with every new sector driven into.
// A fitted tree: its parts in mesh units plus their bounding sphere (for the view cull).
struct Fitted { std::vector<Part> parts; float centre[3]={0,0,0}; float radius=0; };
struct Asset { std::map<const Mesh*,std::shared_ptr<Fitted>> fitted; std::map<std::string,std::shared_ptr<Fitted>> fittedByCard; int sourceWidth=0,sourceHeight=0; SceneryFormat::Entry entry; std::string failure; std::set<std::string> loggedFailures; bool attempted=false,ready=false; bool shade=false; float shadeMean=1; std::vector<Part> parts; std::vector<PackTexture*> frames; PackTexture *raised=nullptr;
 // Placed trees (SceneryAtlas.h), kept on the card's first placed row: the rows each stage mesh's billboard selects
 // (usually one; every tree of a card shown whole), none when it selects none (the original card draws). Dropped
 // with the assets at stage unload.
 struct Route{Asset *trees[4]={};int count=0;};
 std::unordered_map<const Mesh*,Route> routes; bool routeLogged=false; };
std::vector<Asset> assets;
std::unordered_map<const Mesh*,bool> stackedMeshes; // per stage mesh: do its two cards stand as one tree (Stacked)
unsigned atlasRouted=0,atlasDeclined=0; // placed-tree routes since the pack was loaded (SceneryPack_GetAtlasStatus)
struct RowDraw {PackTexture*texture=nullptr;unsigned short ids[4]={};std::vector<GfxVertex>vertices;std::vector<std::array<float,2>>weights;};
struct RowPart {bool ready=false;Asset*asset=nullptr;const RallyRouteNode*route=nullptr;int routeCount=0;std::string hash;size_t count=0;std::vector<RowDraw>draws;};
std::map<const MeshPart*,RowPart>rowParts;size_t rowVertexCount=0;bool rowLogged=false;
// A part's copy of its relief vertices: the cube render it was filled for and its box (lo xyz, hi xyz).
struct ReliefCopy {unsigned epoch=0;float box[6]={};std::vector<GfxVertex> vertices;};
struct FixedPart {bool ready=false;int hedgeOption=0;const RallyRouteNode*route=nullptr;int routeCount=0;float world[16]={};std::vector<FixedStrip::Vertex> vertices;ReliefCopy scratch;};
struct BrushPart {bool ready=false;float world[16]={};std::vector<BrushRelief::Vertex> vertices;std::vector<unsigned short> indices;ReliefCopy scratch;MeshVertexF corners[4]={};};
std::map<const MeshPart*,FixedPart> fixedParts;
std::map<const MeshPart*,BrushPart> brushParts;
// Generic strip volume (StripVolume.h): one template per verified texture; per part the fitted
// quads and one static vertex buffer. Colours are compared with the live card on every draw:
// a relit card is drawn from the shared scratch until its colours settle, then written once.
struct StripTemplate {const unsigned char*alpha=nullptr;bool ok=false;StripVolume::Template tpl;};
struct GenericPart {bool ready=false;size_t fringe=0;const RallyRouteNode*route=nullptr;int routeCount=0;std::vector<StripVolume::Quad> quads;std::vector<std::array<DWORD,8>> colours;unsigned settled=0;GfxVertexBuffer*vb=nullptr;float center[3]={},radius=0;};
std::map<const MeshPart*,GenericPart> genericParts;
std::map<const Texture*,StripTemplate> stripTemplates;
std::vector<GfxVertex> stripScratch;std::vector<WORD> stripIndices;
// Free ends, shared posts and the ground behind the strips of this stage (StripSite.h).
StripSite::Site stripSite;const RallyRouteNode*stripSiteRoute=nullptr;int stripSiteCount=0;std::vector<float> stripRoute;
unsigned stripsPlaced=0,stripsOpen=0;size_t stripsFringe=0;
unsigned genericQuadsDrawn=0;bool genericLogged=false;
bool loaded=false,identityContract=false;
bool treeLogged=false,spectatorLogged=false;
std::string root;
std::map<std::string,PackTexture> textures;
bool Read(const std::string &path,std::string &out) {
    SysFile *f=nullptr;
    if(Sys_HasSceneryDirectory()){
        // Paths already carry the configured relative pack prefix. Remove only
        // that exact prefix when reading from the independently selected root.
        std::string prefix=Sys_GetOptionText("video.scenery_pack","scenery-pack");if(!prefix.empty()&&prefix.back()!='/')prefix+='/';
        if(path.compare(0,prefix.size(),prefix)!=0)return false;
        std::string relative=path.substr(prefix.size());if(!SafePath(relative))return false;
        f=Sys_OpenSceneryFile(relative.c_str());
    }else f=Sys_OpenFile(path.c_str(),SYS_FILE_READ);
    if(!f)return false;
    DWORD n=Sys_GetFileSize(f);if(n>16*1024*1024){Sys_CloseFile(f);return false;}
    out.resize(n);bool ok=Sys_ReadFile(f,out.data(),n)==n;Sys_CloseFile(f);return ok;
}
// The pack tools write text with the system's own line ends: \r\n on Windows. A left-over \r made every source hash one
// character too long there, so no pack entry was accepted and the scenery stayed flat.
bool ReadText(const std::string &path,std::string &out) {
    if(!Read(path,out))return false;
    out.erase(std::remove(out.begin(),out.end(),'\r'),out.end());return true;
}
std::string Dir(const std::string &s){auto at=s.find_last_of('/');return at==s.npos?"":s.substr(0,at+1);}
PackTexture *Load(const std::string &relative,bool tree=false){
    const std::string cacheKey=(tree?"tree:":"atlas:")+relative;
    auto cached=textures.find(cacheKey);if(cached!=textures.end())return &cached->second;
    if(!SafePath(relative))return nullptr;
    std::string bytes,path=root+relative;if(!Read(path,bytes)||bytes.size()<18)return nullptr;
    // Decoder accepts uncompressed truecolour only. Validate dimensions/size first.
    const unsigned char *b=(const unsigned char*)bytes.data();unsigned w=b[12]|b[13]<<8,h=b[14]|b[15]<<8;
    if(b[1]!=0||b[2]!=2||b[16]!=32||w==0||h==0||w>4096||h>4096||bytes.size()<18u+b[0]+size_t(w)*h*4)return nullptr;
    if(b[4]||b[5]||b[6]||b[7]||b[8]||b[9]||b[10]||b[11]||b[17]!=8)return nullptr;
    unsigned levels=1;if(tree)for(unsigned x=w,y=h;x>1||y>1;x=std::max(1u,x/2),y=std::max(1u,y/2))++levels;
    GfxTexture *surface=Gfx_CreateTexture(w,h,GFX_FORMAT_BGRA8,levels,0);if(!surface)return nullptr;
    std::vector<uint8_t> pixels(size_t(w)*h*4);
    // TGA rows begin at bottom; renderer UV v=0 is top, as native TGA path.
    for(unsigned y=0;y<h;y++)memcpy(pixels.data()+y*w*4,b+18+b[0]+(h-1-y)*w*4,w*4);
    unsigned opaque=0;for(size_t i=3;i<pixels.size();i+=4)opaque+=pixels[i]>=128;
    double coverage=double(opaque)/(w*h);unsigned mw=w,mh=h;
    for(unsigned level=0;level<levels;level++){
        GfxLockedRect lock={};if(!Gfx_LockTexture(surface,0,level,&lock)){Gfx_DestroyTexture(surface);return nullptr;}
        for(unsigned y=0;y<mh;y++)memcpy((char*)lock.pixels+y*lock.pitch,pixels.data()+y*mw*4,mw*4);
        Gfx_UnlockTexture(surface,0,level);
        if(level+1<levels){pixels=SceneryMip::Down(pixels,mw,mh,coverage);mw=std::max(1u,mw/2);mh=std::max(1u,mh/2);}
    }
    ownedTextures.push_back(surface);
    auto &t=textures[cacheKey];t={surface,(int)w,(int)h};return &t;
}
void Init(){
    if(loaded)return;loaded=true;atlasRouted=atlasDeclined=0;
    root=Sys_GetOptionText("video.scenery_pack","scenery-pack");if(!root.empty()&&root.back()!='/')root+='/';
    std::string text;if(!ReadText(root+"manifest.tsv",text))return;
    std::istringstream in(text);std::string line;
    while(std::getline(in,line)) { SceneryFormat::Entry e;if(ParseEntry(line,e)){
        // A multi-tree card has one tree-atlas row per tree; any other repeat of a card is a duplicate.
        bool duplicate=false;for(auto &a:assets)if(a.entry.archive==e.archive&&a.entry.source==e.source&&(a.entry.kind!="tree-atlas"||e.kind!="tree-atlas"))duplicate=true;
        if(duplicate){Sys_Log("scenery pack: duplicate mapping rejected %s/%s",e.archive.c_str(),e.source.c_str());assets.clear();return;}
        if(assets.size()>=2048)return;Asset a;a.entry=e;assets.push_back(std::move(a));
    }}
    if(ReadText(root+"source-identities.tsv",text)) {
        identityContract=true;
        std::istringstream rows(text);
        while(std::getline(rows,line)) {auto p=Split(line,'\t');
            if(p.size()!=3||p[0].find('/')==p[0].npos||p[2].size()!=64||identities.size()>=2048)continue;
            if(p[2].find_first_not_of("0123456789abcdef")!=p[2].npos)continue;
            auto slash=p[0].find('/');identities.push_back({p[0].substr(0,slash),Stem(p[0].substr(slash+1)),p[2]});
        }
    }
    if(ReadText(root+"tree-wind-identities.tsv",text)){
        std::istringstream rows(text);while(std::getline(rows,line)){auto p=Split(line,'\t');
            if(p.size()!=3||p[2].size()!=64||p[2].find_first_not_of("0123456789abcdef")!=p[2].npos)continue;
            auto slash=p[0].find('/');if(slash!=p[0].npos)windIdentities[Stem(p[0].substr(slash+1))].insert(p[2]);
        }
    }
    Sys_Log("scenery pack: %u mappings, %u verified-byte identity routes",(unsigned)assets.size(),(unsigned)identities.size());
}
bool Reject(Asset &a,const char *reason){a.failure=reason;return false;}
// The placed trees this card shows: every placed row of the same card competes on its alpha box. verts/count: the
// card's vertices (the whole mesh, or one card of a stacked billboard).
Asset::Route RouteAtlas(Asset &first,const MeshVertexF *verts,int count){
    Asset::Route route;ScenerySourceFit::Fit fit;
    if(!ScenerySourceFit::Build(verts,count,fit,false))return route;
    Asset *candidates[16];SceneryAtlas::Rect boxes[16];int n=0;
    for(auto &a:assets)if(a.entry.placed&&a.entry.archive==first.entry.archive&&a.entry.source==first.entry.source&&n<16){candidates[n]=&a;boxes[n++]=a.entry.placement.box;}
    SceneryAtlas::Rect card{fit.u0,fit.v0,fit.u1,fit.v1};
    int picked[4];int count2=SceneryAtlas::SelectAll(card,boxes,n,picked,4);
    if(!count2){++atlasDeclined;
        if(!first.routeLogged){first.routeLogged=true;Sys_Log("options: tree atlas %s: billboard UV %.3f,%.3f-%.3f,%.3f shows no whole converted tree; keeping original card",first.entry.source.c_str(),card.u0,card.v0,card.u1,card.v1);}
        return route;}
    ++atlasRouted;for(int k=0;k<count2;k++)route.trees[route.count++]=candidates[picked[k]];
    return route;
}
void LogRejection(Asset &a){
    if(!a.loggedFailures.insert(a.failure).second)return;
    Sys_Log("options: scenery rejected %s/%s asset=%s: %s; keeping original",a.entry.archive.c_str(),
        a.entry.source.c_str(),a.entry.asset.c_str(),a.failure.c_str());
}
bool Prepare(Asset &a){
    if(a.attempted)return a.ready;a.attempted=true;
    if(a.entry.kind=="spectator"){
        int w=0,h=0;for(auto &path:a.entry.frames){PackTexture *t=Load(path);if(!t)return Reject(a,"spectator frame missing, invalid TGA or texture allocation failed");
            if(w&&(t->width!=w||t->height!=h))return Reject(a,"spectator frame dimensions disagree");w=t->width;h=t->height;a.frames.push_back(t);}
        // Optional raised-arm cheer frame (video.spectator_react). A missing or mismatched one rejects the atlas,
        // the same as any other frame of a corrupt pack.
        if(!a.entry.raised.empty()){PackTexture *t=Load(a.entry.raised);if(!t)return Reject(a,"spectator raised frame missing, invalid TGA or texture allocation failed");
            if(t->width!=w||t->height!=h)return Reject(a,"spectator raised frame dimensions disagree");a.raised=t;}
        return a.ready=!a.frames.empty();
    }
    std::string text;if(!ReadText(root+a.entry.asset,text))return Reject(a,"tree OBJ missing or unreadable");
    // Legacy cylindrical/repeat assets are deliberately rejected: they must
    // be regenerated with the source-canvas contract, not silently distorted.
    { std::istringstream header(text);std::string hash,version;
      if(!(header>>hash>>version>>a.sourceWidth>>a.sourceHeight)||hash!="#"||version!="opencmr2-source-canvas-1"||
         a.sourceWidth<1||a.sourceHeight<1||a.sourceWidth>4096||a.sourceHeight>4096)return Reject(a,"missing/invalid source-canvas-1 header; regenerate pack with current converter into a NEW folder"); }
    std::vector<Group> groups;if(!ParseOBJ(text,groups))return Reject(a,"tree OBJ geometry invalid");
    std::istringstream obj(text);std::string line,tag,mtl;
    while(std::getline(obj,line)){std::istringstream in(line);in>>tag;if(tag=="mtllib")in>>mtl;}
    if(!SafePath(mtl)||!ReadText(root+Dir(a.entry.asset)+mtl,text))return Reject(a,"tree material missing, unreadable or unsafe path");
    std::map<std::string,std::string> maps;std::string material;
    std::istringstream input(text);
    while(std::getline(input,line)){std::istringstream in(line);in>>tag;
        if(tag=="newmtl")in>>material;else if(tag=="map_Kd"){std::string p;in>>p;if(!SafePath(p))return Reject(a,"unsafe material texture path");maps[material]=Dir(a.entry.asset)+Dir(mtl)+p;}}
    for(auto &g:groups){auto it=maps.find(g.material);if(it==maps.end())return Reject(a,"tree material has no texture mapping");
        Part p;
        if(a.entry.kind=="tree-row"){if(g.material.size()<3||g.material[0]<'0'||g.material[0]>'4'||g.material[1]!='_')return Reject(a,"row material lacks placement id");p.rowTree=g.material[0]-'0';}
        p.texture=Load(it->second,true);if(!p.texture)return Reject(a,"tree texture missing, invalid TGA or texture allocation failed");
        for(auto &v:g.vertices)p.vertices.push_back({v.x,v.y,v.z,v.nx,v.ny,v.nz,0xffffffff,0,v.u,v.v,0,0});
        a.parts.push_back(std::move(p));}
    // video.tree_match_lighting (default 1): converted trees take the card's lighting. The crown shading
    // (SceneryTreeShade.h) is a property of the tree, so it is baked here, once, as a grey vertex colour;
    // the card's own colour multiplies it in per draw. Read when the asset loads: a change takes effect at
    // the next stage load.
    a.shade=(a.entry.kind=="tree"||a.entry.kind=="tree-atlas")&&Sys_GetOption("video.tree_match_lighting",1)!=0;
    if(a.shade){
        std::vector<float> xyz;for(auto &p:a.parts)for(auto &q:p.vertices){xyz.push_back(q.x);xyz.push_back(q.y);xyz.push_back(q.z);}
        auto crown=SceneryTreeShade::Measure(xyz.data(),xyz.size()/3,3);
        a.shadeMean=SceneryTreeShade::MeanOcclusion(crown,xyz.data(),xyz.size()/3,3);
        for(auto &p:a.parts)for(auto &q:p.vertices)q.diffuse=SceneryTreeShade::Scale(0xffffffffu,SceneryTreeShade::Occlusion(crown,q.x,q.y,q.z));
    }
    return a.ready=true;
}
void State(const GfxMatrix &m,bool tree=false,const CardLight &light=CardLight()){
    // litCard keeps the current lighting state: the deferred object pass draws the cards (mesh flag 0x20) with it.
    Gfx_PushState();Gfx_SetTransform(GFX_TRANSFORM_WORLD,&m);if(!light.litCard)Gfx_SetLighting(FALSE);
    Gfx_SetDepthTest(TRUE);Gfx_SetDepthWrite(TRUE);Gfx_SetCullMode(GFX_CULL_NONE);
    Gfx_SetAlphaBlend(TRUE);Gfx_SetSrcBlend(GFX_BLEND_SRCALPHA);Gfx_SetDestBlend(GFX_BLEND_INVSRCALPHA);
    Gfx_SetAlphaTest(TRUE);Gfx_SetAlphaFunc(GFX_CMP_GREATER);Gfx_SetAlphaRef(127);
    Gfx_SetStageColorOp(0,GFX_TOP_MODULATE);Gfx_SetStageColorArg1(0,GFX_TA_TEXTURE);Gfx_SetStageColorArg2(0,GFX_TA_DIFFUSE);
    Gfx_SetStageAlphaOp(0,GFX_TOP_MODULATE);Gfx_SetStageAlphaArg1(0,GFX_TA_TEXTURE);Gfx_SetStageAlphaArg2(0,GFX_TA_DIFFUSE);
    Gfx_SetStageMinFilter(0,GFX_FILTER_POINT);Gfx_SetStageMagFilter(0,GFX_FILTER_POINT);Gfx_SetStageMipFilter(0,GFX_MIPFILTER_NONE);
    if(tree){Gfx_SetStageMinFilter(0,GFX_FILTER_LINEAR);Gfx_SetStageMagFilter(0,GFX_FILTER_LINEAR);Gfx_SetStageMipFilter(0,GFX_MIPFILTER_LINEAR);}
    Gfx_SetStageTexCoordIndex(0,0);Gfx_SetStageTextureTransform(0,0);Gfx_SetStageAddress(0,GFX_ADDRESS_WRAP);
    Gfx_SetStageColorOp(1,GFX_TOP_DISABLE);Gfx_SetStageAlphaOp(1,GFX_TOP_DISABLE);
    // The card's colour is relit at run time (Scene_RelightSector rewrites it per sector/object), so it is applied
    // per draw as the texture factor, not baked into the shared fitted vertices. Alpha stays the texture's.
    if(light.shade){Gfx_SetTextureFactor(light.cardColour);Gfx_SetTexture(1,nullptr);
        Gfx_SetStageColorOp(1,GFX_TOP_MODULATE);Gfx_SetStageColorArg1(1,GFX_TA_CURRENT);Gfx_SetStageColorArg2(1,GFX_TA_TFACTOR);
        Gfx_SetStageAlphaOp(1,GFX_TOP_SELECTARG1);Gfx_SetStageAlphaArg1(1,GFX_TA_CURRENT);}
}
}
void SceneryPack_LogStatus(){
    if(!Sys_GetOption("video.scenery_overrides",1)){
        Sys_Log("options: scenery=original (overrides disabled)");return;
    }
    std::string folder=Sys_GetOptionText("video.scenery_pack","scenery-pack");
    if(!Sys_HasSceneryDirectory()&&!SceneryFormat::SafePath(folder)){
        Sys_Log("options: scenery=original (invalid relative pack root)");return;
    }
    std::string text;
    if(!ReadText(folder+"/manifest.tsv",text)){
        Sys_Log("options: scenery=original (manifest missing/unreadable)");return;
    }
    std::istringstream input(text);std::string line;unsigned count=0;
    while(std::getline(input,line)){SceneryFormat::Entry entry;if(ParseEntry(line,entry))count++;}
    Sys_Log("options: scenery manifest=%u parsed mappings; NOT active yet, resources checked lazily at stage draw",count);
}
void SceneryPack_RegisterSource(Texture *texture,const void *bytes,unsigned size){
    if(!texture)return;
    sourceIdentities.erase(texture); // allocator may reuse a released texture address
    if(!bytes||size<1||size>16*1024*1024||!Sys_GetOption("video.scenery_overrides",1))return;
    Init();std::string stem=Stem(texture->name);bool candidate=false;
    for(auto &a:assets)if(a.entry.source==stem){candidate=true;break;}
    if(windIdentities.count(stem))candidate=true;
    if(candidate)sourceIdentities[texture]=SceneryIdentity::SHA256(bytes,size);
}
void SceneryPack_RegisterArchive(GenericFile *file,const char *path){if(file&&path)archives[file]=Leaf(path);}
struct ReactCar{float x=0,z=0,speed=0;bool valid=false;uint64_t at=0;};static ReactCar reactCars[8];
static void DestroyPartBuffers(){
    for(auto &g:genericParts)if(g.second.vb){Gfx_DestroyVertexBuffer(g.second.vb);g.second.vb=nullptr;}
    for(auto &a:assets){
        for(auto &p:a.parts)if(p.vb){Gfx_DestroyVertexBuffer(p.vb);p.vb=nullptr;}
        for(auto &f:a.fittedByCard)if(f.second)for(auto &p:f.second->parts)if(p.vb){Gfx_DestroyVertexBuffer(p.vb);p.vb=nullptr;}
    }
}
static void LogGenericSummary(){
 if(genericParts.empty())return;size_t parts=0,quads=0;for(auto&g:genericParts)if(g.second.ready){parts++;quads+=g.second.quads.size();}
 Sys_Log("scenery: generic strip volume stage summary: %zu of %zu strip parts drawn with volume, %zu quads extruded, %u quad draws; %zu textures",parts,genericParts.size(),quads,genericQuadsDrawn,stripTemplates.size());
 Sys_Log("scenery: strip bodies placed in the stage: %u of their cards known, %u free ends closed (%zu strips, %zu ground triangles kept), ragged ends %zu vertices",stripsPlaced,stripsOpen,stripSite.Strips().size(),stripSite.Land().Size(),stripsFringe);
 genericQuadsDrawn=stripsPlaced=stripsOpen=0;stripsFringe=0;
}
static void LogStackedSummary(){
    if(stackedMeshes.empty())return;unsigned n=0;for(auto &m:stackedMeshes)n+=m.second;
    Sys_Log("scenery: stacked tree billboards this stage: %u of %zu two-card meshes stand as one tree",n,stackedMeshes.size());
}
void SceneryPack_Clear(){LogGenericSummary();LogStackedSummary();DestroyPartBuffers();genericParts.clear();stripTemplates.clear();stripSite.Clear();stripRoute.clear();std::vector<GfxVertex>().swap(stripScratch);std::vector<GfxVertex>().swap(windScratch);std::vector<WORD>().swap(stripIndices);genericLogged=false;rowParts.clear();rowVertexCount=0;rowLogged=false;pendingTrees.Clear();fixedParts.clear();brushParts.clear();crowdMeshes.clear();assets.clear();windIdentities.clear();windLogged.clear();treeOriginalLogged.clear();archives.clear();sourceIdentities.clear();identities.clear();unmatched.clear();for(auto t:ownedTextures)Gfx_DestroyTexture(t);ownedTextures.clear();textures.clear();loaded=false;identityContract=false;treeLogged=false;spectatorLogged=false;root.clear();animationTime=0;for(auto &c:reactCars)c=ReactCar();diagnosticObject=nullptr;diagnosticArticulated=false;diagnosticFrame=diagnosticChanges=loggedSecond=treeReplacementDraws=treeWindDraws=0;diagnosticTime=0;treeLodNear.clear();treeLodCardDraws=0;treeLodLogged=false;treeViewCulled=0;stackedMeshes.clear();}
// Reflection faces (SceneryPack.h): 0 outside them, else the cube render's number, which a part's
// copy carries once it holds that render's vertices.
static unsigned reflectionEpoch=0,reflectionRenders=0;static bool reflectionCheck=false;
static unsigned long long reflectionReused=0,reflectionChecked=0,reflectionMismatched=0;
void SceneryPack_BeginReflectionFaces(bool check){reflectionEpoch=++reflectionRenders;if(!reflectionEpoch)reflectionEpoch=reflectionRenders=1;reflectionCheck=check;}
void SceneryPack_EndReflectionFaces(){reflectionEpoch=0;reflectionCheck=false;}
void SceneryPack_GetReflectionFaceStatus(unsigned long long *reused,unsigned long long *checked,unsigned long long *mismatched){
 if(reused)*reused=reflectionReused;if(checked)*checked=reflectionChecked;if(mismatched)*mismatched=reflectionMismatched;}
// Fills copy.vertices through fill(out) unless it holds this cube render's copy, then draws it. In the
// faces the box goes with it, so the offscreen test (Gfx_SetOffscreenCull) does not read the vertices six
// times. In checking mode a repeat is filled again into a spare buffer and compared.
template<class Fill> static void FillOnceAndDraw(ReliefCopy &copy,Fill fill){
 if(reflectionEpoch&&copy.epoch==reflectionEpoch){
  ++reflectionReused;
  if(reflectionCheck){static std::vector<GfxVertex> spare;fill(spare);++reflectionChecked;
   if(spare.size()!=copy.vertices.size()||memcmp(spare.data(),copy.vertices.data(),copy.vertices.size()*sizeof(GfxVertex))!=0)++reflectionMismatched;}
 }else{
  fill(copy.vertices);copy.epoch=reflectionEpoch;
  if(reflectionEpoch&&!copy.vertices.empty()){
   const GfxVertex &f=copy.vertices[0];float b[6]={f.x,f.y,f.z,f.x,f.y,f.z};
   for(const GfxVertex &v:copy.vertices){b[0]=std::min(b[0],v.x);b[1]=std::min(b[1],v.y);b[2]=std::min(b[2],v.z);b[3]=std::max(b[3],v.x);b[4]=std::max(b[4],v.y);b[5]=std::max(b[5],v.z);}
   memcpy(copy.box,b,sizeof b);
  }
 }
 if(reflectionEpoch&&!copy.vertices.empty())Gfx_DrawPrimitiveInBox(GFX_TRIANGLELIST,copy.vertices.data(),copy.vertices.size(),copy.box);
 else Gfx_DrawPrimitive(GFX_TRIANGLELIST,copy.vertices.data(),copy.vertices.size());
}
void SceneryPack_Advance(int step){if(step>0)animationTime+=(unsigned)step;}
void SceneryPack_SetReactionSource(int slot,int x,int z,int speed,bool valid){if(slot<0||slot>=8)return;reactCars[slot]={x/65536.f,z/65536.f,speed/65536.f,valid,animationTime};}
static bool treeBatch=false;
static float batchEye[4]={0,0,0,0}; // xyz + valid flag, set by SceneryPack_BeginBatch(eye)
static const void *batchEyeKey=nullptr; // active camera identity: the near/far latch is per camera (split-screen)
static void FlushTrees();
static ParallelWork::Pool &treePool(){
    // video.tree_threads: 0 = automatic (cores, at most 8), 1 = no worker threads. Read once.
    static ParallelWork::Pool pool((unsigned)std::max(0,Sys_GetOption("video.tree_threads",0)));return pool;
}
// The vertices a stage mesh is drawn from: its slot of the shared vertex buffers (D3DTextureManager::pVertexBuffers,
// SHARED_VERTEX_BUFFERS), or nullptr (no buffers, range outside). Stage objects with the same card share pVertexData but each has its
// own slot, which Scene_RelightSector writes with that object's colour, so pVertexData holds the colour of whichever
// object was relit last (native Sweden 3:0: a9b2af there, c1c4bc and acb4b1 in two slots). Read colours here.
static const GfxVertex *DrawnVertices(GfxVertexBuffer *const *vertexBuffers,const Mesh *mesh,int count){
    if(!vertexBuffers||!mesh||mesh->vertexBufferIndex<0||mesh->vertexBufferIndex>=SHARED_VERTEX_BUFFERS||mesh->vertexOffset<0||count<1)return nullptr;
    return Gfx_PeekVertexBuffer(vertexBuffers[mesh->vertexBufferIndex],(DWORD)mesh->vertexOffset,(DWORD)count);
}
// The asset a stage texture routes to: exact original DDS bytes (source identities), or, in legacy packs without
// identity records, the runtime archive and stem. nullptr (logged once per stem) keeps the original.
static Asset *FindAsset(Texture *source){
    auto archive=archives.find((GenericFile*)source->pArchive);
    Asset *asset=nullptr;std::string stem=Stem(source->name);
    auto identity=sourceIdentities.find(source);
    // Source-index archives are preparation containers, not necessarily the
    // runtime stage archive. Loose textures have no pArchive at all. Route
    // these only by exact original DDS bytes, never by an ambiguous filename.
    if(identity!=sourceIdentities.end())for(auto &id:identities)if(id.source==stem&&id.hash==identity->second)
        for(auto &a:assets)if(a.entry.archive==id.archive&&a.entry.source==stem){asset=&a;break;}
    // Legacy packs retain their strict archive+stem contract, but new packs
    // with identity records never bypass a failing byte check.
    if(!identityContract&&archive!=archives.end())
        for(auto &a:assets)if(a.entry.archive==archive->second&&a.entry.source==stem){asset=&a;break;}
    if(!asset)
        for(auto &a:assets)if(a.entry.source==stem&&unmatched.insert(stem).second)
            Sys_Log("options: scenery source unmatched %s runtime archive=%s; source bytes unverified or pack lacks matching identity; keeping original",stem.c_str(),archive==archives.end()?"loose/unregistered":archive->second.c_str());
    return asset;
}
// One card of a billboard mesh: the triangles that use one texture and the vertices they use. A single-card mesh
// is the whole mesh, unchanged (its vertex bytes are the shared-copy key, as before). A stacked billboard (Sweden
// tre_sd2a crown quad on a tre_sd2c trunk quad) has two, each with its own vertices and triangles renumbered.
struct CardGroup{int texture=-1;Asset *asset=nullptr;const MeshVertexF *verts=nullptr;int count=0;
    unsigned short meshIndex[64];MeshVertexF own[64];unsigned short triangles[64*3];int triangleCount=0;};
static bool GroupCard(const Mesh *mesh,int texture,CardGroup &g){
    const auto *v=(const MeshVertexF*)mesh->pVertexData;signed char local[64];memset(local,-1,sizeof local);
    g.texture=texture;g.count=0;g.triangleCount=0;
    for(int i=0;i<mesh->triangleCount;i++){if(mesh->pTriangles[i].textures[0]!=texture)continue;
        if(g.triangleCount>=64)return false;
        for(int j=0;j<3;j++){unsigned ix=mesh->pTriangles[i].vertexIndex[j];if(ix>=(unsigned)mesh->field_0x10||ix>=64)return false;
            if(local[ix]<0){local[ix]=(signed char)g.count;g.meshIndex[g.count]=(unsigned short)ix;g.own[g.count++]=v[ix];}
            g.triangles[g.triangleCount*3+j]=(unsigned short)local[ix];}
        ++g.triangleCount;}
    g.verts=g.own;return g.count>=3;
}
// Stacked cards make one tree only when the quads stand in one plane and touch along the card's up axis: the crown
// quad's bottom edge lies on the trunk quad's top edge (Swe02: crown 2.72 wide over y 2.72..8.17, trunk 1.36 wide
// over 0..2.72), and the two overlap side to side. Otherwise they are two cards that share a mesh: original mesh.
static bool Stacked(const CardGroup &a,const CardGroup &b,float height){
    ScenerySourceFit::Fit fa,fb;
    if(!ScenerySourceFit::Build(a.verts,a.count,fa,false)||!ScenerySourceFit::Build(b.verts,b.count,fb,false))return false;
    float dot=fa.normal[0]*fb.normal[0]+fa.normal[1]*fb.normal[1]+fa.normal[2]*fb.normal[2];if(!(std::fabs(dot)>.99f))return false;
    // a's card axes, unit length: right (du) and up (-dv: v grows downwards on the card).
    float right[3],up[3],lr=0,lu=0;
    for(int k=0;k<3;k++){right[k]=fa.du[k];up[k]=-fa.dv[k];lr+=right[k]*right[k];lu+=up[k]*up[k];}
    lr=std::sqrt(lr);lu=std::sqrt(lu);if(!(lr>1e-6f)||!(lu>1e-6f))return false;
    for(int k=0;k<3;k++){right[k]/=lr;up[k]/=lu;}
    // Extents along right, up and the normal, relative to a's origin.
    auto extent=[&](const CardGroup &g,float lo[3],float hi[3]){
        for(int k=0;k<3;k++){lo[k]=INFINITY;hi[k]=-INFINITY;}
        for(int i=0;i<g.count;i++){float d[3]={g.verts[i].x-fa.origin[0],g.verts[i].y-fa.origin[1],g.verts[i].z-fa.origin[2]};
            float c[3]={d[0]*right[0]+d[1]*right[1]+d[2]*right[2],d[0]*up[0]+d[1]*up[1]+d[2]*up[2],d[0]*fa.normal[0]+d[1]*fa.normal[1]+d[2]*fa.normal[2]};
            for(int k=0;k<3;k++){lo[k]=std::min(lo[k],c[k]);hi[k]=std::max(hi[k],c[k]);}}
    };
    float alo[3],ahi[3],blo[3],bhi[3];extent(a,alo,ahi);extent(b,blo,bhi);
    const float eps=height*.01f;
    if(!(std::fabs(blo[2])<=eps&&std::fabs(bhi[2])<=eps))return false;                       // one plane
    if(!(std::fabs(alo[1]-bhi[1])<=eps||std::fabs(blo[1]-ahi[1])<=eps))return false;        // edge on edge
    float overlap=std::min(ahi[0],bhi[0])-std::max(alo[0],blo[0]);
    return overlap>.5f*std::min(ahi[0]-alo[0],bhi[0]-blo[0]);                               // side by side: no
}
// vertexBuffers: the stage meshes' shared vertex buffers (D3DTextureManager::pVertexBuffers), or nullptr.
static bool DrawReplacement(StageObject *object,const float *billboard,unsigned textureCount,Texture **textureBuffer,GfxVertexBuffer *const *vertexBuffers){
    if(!object||!object->pMesh||!billboard||Sys_GetOption("video.scenery_overrides",1)==0)return false;
    Mesh *mesh=object->pMesh;
    // Only replace single-source cutouts, or a crown card stacked on a trunk card (two cards), never a composite
    // stage mesh.
    if(!(mesh->flags&2)||!mesh->pTriangles||mesh->triangleCount<1||!mesh->pVertexData||mesh->field_0x10<1)return false;
    int texture=mesh->pTriangles[0].textures[0];if(texture<0||(unsigned)texture>=textureCount)return false;
    int second=-1;
    for(int i=1;i<mesh->triangleCount;i++){int t=mesh->pTriangles[i].textures[0];if(t==texture||t==second)continue;
        if(second>=0||t<0||(unsigned)t>=textureCount)return false;second=t;}
    Texture *source=textureBuffer[texture];if(!source)return false;
    Texture *secondSource=second>=0?textureBuffer[second]:nullptr;if(second>=0&&!secondSource)return false;
    Init();Asset *asset=FindAsset(source);
    if(!asset)return false;
    Asset *secondAsset=nullptr;
    if(second>=0){
        // Stacked: both cards must be converted trees (verified bytes) and stand as one billboard.
        if(!(secondAsset=FindAsset(secondSource))||secondAsset==asset)return false;
        for(Asset *a:{asset,secondAsset})if(a->entry.kind!="tree"&&a->entry.kind!="tree-atlas")return false;
    }
    if(asset->entry.kind=="tree-row")return false;
    if((asset->entry.kind=="tree"||asset->entry.kind=="tree-atlas")&&Sys_GetOption("video.tree_overrides",1)==0)return false;
    if(asset->entry.kind=="spectator"&&Sys_GetOption("video.spectator_overrides",1)==0)return false;
    auto v=(MeshVertexF*)mesh->pVertexData;
    float bottom=v[0].y,top=v[0].y;
    for(int i=1;i<mesh->field_0x10;i++){bottom=std::min(bottom,v[i].y);top=std::max(top,v[i].y);}
    float height=top-bottom;if(!std::isfinite(height)||height<=0)return false;
    // Cards: the whole mesh for a single card; one group per card for a stacked pair.
    static CardGroup groups[2];int groupCount=1;
    if(second<0){groups[0].texture=texture;groups[0].verts=v;groups[0].count=mesh->field_0x10;groups[0].triangleCount=0;}
    else{
        if(mesh->field_0x10>64||!GroupCard(mesh,texture,groups[0])||!GroupCard(mesh,second,groups[1]))return false;
        groupCount=2;
        auto verdict=stackedMeshes.find(mesh);
        if(verdict==stackedMeshes.end()){
            verdict=stackedMeshes.emplace(mesh,Stacked(groups[0],groups[1],height)).first;
            unsigned n=0;for(auto &m:stackedMeshes)n+=m.second;
            if(n==1&&verdict->second)Sys_Log("options: stacked tree billboard %s+%s: one plane, edge on edge; drawn as one converted tree when both cards resolve",asset->entry.source.c_str(),secondAsset->entry.source.c_str());
            if(n==1&&!verdict->second)Sys_Log("options: two-card billboard %s+%s: cards not stacked; keeping original mesh",asset->entry.source.c_str(),secondAsset->entry.source.c_str());
        }
        if(!verdict->second)return false;
    }
    groups[0].asset=asset;if(groupCount>1)groups[1].asset=secondAsset;
    groups[0].texture=texture;if(groupCount>1)groups[1].texture=second;
    // Placed trees: pick, once per stage mesh and card, the trees whose alpha boxes this card's UV rectangle shows
    // (one of several on a multi-tree card, a single tree on a cropped card, or every tree of a card shown whole).
    // Nothing matches: original card. For a stacked pair, either card not matching keeps the whole original mesh.
    struct Item{Asset *asset;int group;};Item items[8];int itemCount=0;
    for(int g=0;g<groupCount;g++){
        Asset *a=groups[g].asset;
        if(a->entry.placed){
            auto route=a->routes.find(mesh);
            if(route==a->routes.end())route=a->routes.emplace(mesh,RouteAtlas(*a,groups[g].verts,groups[g].count)).first;
            if(!route->second.count)return false;
            for(int k=0;k<route->second.count&&itemCount<8;k++)items[itemCount++]={route->second.trees[k],g};
        }else items[itemCount++]={a,g};
    }
    for(int k=0;k<itemCount;k++)if(!Prepare(*items[k].asset)){
        LogRejection(*items[k].asset);
        return false;
    }
    asset=items[0].asset;
    if(asset->entry.kind=="spectator"){
        // The stage-effects update owns time. Drawing and reflection passes never
        // advance it. Stable placement phase does not consume physics RNG.
        unsigned phase=((unsigned)object->position.x*1664525u)^(unsigned)object->position.z;
        unsigned frame=Frame(animationTime,asset->entry.ticks,(unsigned)asset->frames.size(),phase);
        // Every identity-verified supported card moves, including neighbours on
        // multi-person atlases. Authored limb poses remain in addition to sway.
        bool selected=true; // Requested full supported placement coverage.
        if(!selected)frame=0;
        // Any nearby rally car excites the crowd. A car stops counting after ~2s of authored
        // time without a live-race refresh (menus, pauses, replays that do not update).
        float excitement=0;
        if(Sys_GetOption("video.reactive_spectators",1)!=0)for(const auto &c:reactCars)if(c.valid&&animationTime-c.at<65536ull*50)
            excitement=std::max(excitement,SceneryMotion::Excitement(object->position.x/65536.f-c.x,object->position.z/65536.f-c.z,c.speed));
        // Heads follow the car, hands up and hops on fast close passes (video.spectator_react, default off).
        // Reads only the replayed car slots (every ordered car, so split screen reacts to both) and the
        // stage clock; card right axis = first row of this card's world matrix.
        // Car::speed/65536 is world units per 25 Hz stage tick (native France 2:0 demo: 0.85..1.4 per tick
        // while the car covers 20..31 units a second); the model's cheer gate is in units per second.
        const float kReactTicksPerSecond=25.f;
        SpectatorReact::Card react{0,0,0};
        if(Sys_GetOption("video.spectator_react",0)!=0){
            SpectatorReact::Car cars[8];int n=0;
            for(const auto &c:reactCars)cars[n++]={c.x,c.z,c.speed*kReactTicksPerSecond,c.valid&&animationTime-c.at<65536ull*50};
            react=SpectatorReact::Evaluate(object->position.x/65536.f,object->position.z/65536.f,billboard[0],billboard[2],cars,n);
        }
        PackTexture *t=asset->frames[frame];
        // Cheering placements hold a raised-arm frame. With the atlas's own raised-arm frame the arm art
        // replaces the upper-body reach (reach 0); an authored forearm atlas without one holds its peak
        // pose (frame 2 of 0,a,2a,a) and keeps the reach. Other atlases keep the reach only.
        float reach=1.f;
        if(SpectatorReact::HoldRaised(react.cheer,phase)){
            if(asset->raised){t=asset->raised;reach=0.f;}
            else if(asset->frames.size()==4)t=asset->frames[2];
        }
        bool irregular=Sys_GetOption("video.spectator_irregular",1)!=0;
        float left=v[0].x,right=v[0].x;for(int i=1;i<mesh->field_0x10;i++){left=std::min(left,v[i].x);right=std::max(right,v[i].x);}
        float span=right-left;
        // Reused across draws and passes (reflections draw the same card): no allocation once warm.
        static std::vector<GfxVertex> vertices;vertices.clear();
        if(!irregular){
            for(int i=0;i<mesh->triangleCount;i++)for(int j=0;j<3;j++){
                unsigned ix=mesh->pTriangles[i].vertexIndex[j];if(ix>=(unsigned)mesh->field_0x10)return false;
                auto &p=v[ix];float rx,ry;SpectatorReact::Offset(p.y,bottom,height,.5f,animationTime,phase,react,&rx,&ry,reach);
                vertices.push_back({p.x+SceneryMotion::ReactiveOffset(p.y,bottom,height,animationTime,phase,excitement)+rx,p.y+ry,p.z,p.nx,p.ny,p.nz,p.diffuseColour,p.specularColour,p.textureCoordinates[0][0],p.textureCoordinates[0][1],0,0});}
        }else{
            // Each source triangle is cut into 16 once per mesh (silhouette and texture mapping unchanged) so the sway can
            // differ along the card: one card carries several people, one tempo for all looks like unison.
            auto &tpl=crowdMeshes[mesh];
            if(!tpl.Matches(mesh->triangleCount,mesh->field_0x10,bottom,height,left,span)){
                tpl=CrowdMesh::Template<GfxVertex>();tpl.verts.reserve((size_t)mesh->triangleCount*48);
                for(int i=0;i<mesh->triangleCount;i++){
                    GfxVertex tri[3];
                    for(int j=0;j<3;j++){
                        unsigned ix=mesh->pTriangles[i].vertexIndex[j];if(ix>=(unsigned)mesh->field_0x10){crowdMeshes.erase(mesh);return false;}
                        auto &p=v[ix];tri[j]={p.x,p.y,p.z,p.nx,p.ny,p.nz,p.diffuseColour,p.specularColour,p.textureCoordinates[0][0],p.textureCoordinates[0][1],0,0};
                    }
                    CrowdMesh::Tessellate16(tri[0],tri[1],tri[2],tpl.verts);
                }
                tpl.triangles=mesh->triangleCount;tpl.sourceVertices=mesh->field_0x10;tpl.bottom=bottom;tpl.height=height;tpl.left=left;tpl.span=span;
            }
            vertices.resize(tpl.verts.size());
            for(size_t k=0;k<tpl.verts.size();k++){
                GfxVertex g=tpl.verts[k];
                float u=span>0?(g.x-left)/span:0;
                float rx,ry;SpectatorReact::Offset(g.y,bottom,height,u,animationTime,phase,react,&rx,&ry,reach);
                g.x+=SceneryMotion::ReactivePersonOffset(g.y,bottom,height,u,animationTime,phase,excitement)+rx;g.y+=ry;
                vertices[k]=g;
            }
        }
        ++crowdDraws;crowdTriangles+=vertices.size()/3;++crowdDrawsTotal;crowdTrianglesTotal+=vertices.size()/3;
        if(!spectatorLogged){Sys_Log("options: spectator sidecar active (first successful override draw)");spectatorLogged=true;}
        FlushTrees();State(*(const GfxMatrix*)billboard);Gfx_SetTexture(0,t->surface);Gfx_DrawPrimitive(GFX_TRIANGLELIST,vertices.data(),vertices.size());Gfx_PopState();
        if(selected&&(!diagnosticObject||(asset->frames.size()==4&&!diagnosticArticulated))){diagnosticObject=object;diagnosticFrame=frame;diagnosticChanges=0;diagnosticArticulated=asset->frames.size()==4;}
        if(diagnosticObject==object){
            if(diagnosticFrame!=frame)++diagnosticChanges;
            diagnosticFrame=frame;diagnosticTime=animationTime;
            unsigned second=(unsigned)(animationTime/(25ull*65536));
            if(second!=loggedSecond&&second<=5){
                Sys_Log("options: spectator animation tick=%llu frame=%u/%u bound-frame-changes=%u texture=%s crowd-draws=%u crowd-triangles=%llu (counted since the previous log line; counts, not timing)",(unsigned long long)(animationTime/65536),frame,(unsigned)asset->frames.size(),diagnosticChanges,asset->entry.frames[frame].c_str(),crowdDraws,crowdTriangles);
                loggedSecond=second;crowdDraws=0;crowdTriangles=0;
            }
        }
        return true;
    }
    // Distance LOD (video.tree_3d_radius, world units, default 250, 0 = unlimited): past the
    // radius a tree declines the 3D shell replacement and the original card draws instead. Forest
    // depth was ~98% of frame triangles (1.85M of 1.9M) at double-sided shell cost in the 5.9 fps
    // run; far cards restore the original look where a tree is a few dozen pixels tall. First
    // sight uses the plain radius; afterwards a 0.8x/1.2x hysteresis band prevents flicker.
    {
        int lodRadius=treeLodRadius;
        if(lodRadius>0&&batchEye[3]>0.5f){
            float dx=object->position.x/65536.f-batchEye[0],dy=object->position.y/65536.f-batchEye[1],dz=object->position.z/65536.f-batchEye[2];
            float d2=dx*dx+dy*dy+dz*dz,r=(float)lodRadius;
            auto slot=treeLodNear[batchEyeKey].try_emplace(object,d2<=r*r);
            bool &near=slot.first->second;
            if(near){if(d2>(r*1.2f)*(r*1.2f))near=false;}
            else if(d2<(r*0.8f)*(r*0.8f))near=true;
            if(!near){
                ++treeLodCardDraws;
                if(!treeLodLogged){Sys_Log("options: tree 3D radius %d: far trees draw as original cards (video.tree_3d_radius, 0 = unlimited)",lodRadius);treeLodLogged=true;}
                return false;
            }
        }
    }
    // Fit every tree to its card (phase one): nothing draws unless all of them fit.
    std::shared_ptr<Fitted> fittedTrees[8];
    for(int k=0;k<itemCount;k++){
        Asset *tree=items[k].asset;const CardGroup &group=groups[items[k].group];Texture *card=textureBuffer[group.texture];
        const bool placed=tree->entry.placed;const SceneryAtlas::Placement &place=tree->entry.placement;
        // A placed tree's OBJ canvas is its crop of the card: the card has the placement size, the crop the OBJ size.
        if(placed?(card->width!=place.width||card->height!=place.height||
                   std::lround((place.canvas.u1-place.canvas.u0)*place.width)!=tree->sourceWidth||std::lround((place.canvas.v1-place.canvas.v0)*place.height)!=tree->sourceHeight)
                 :(card->width!=tree->sourceWidth||card->height!=tree->sourceHeight)){
            Reject(*tree,"source texture dimensions differ from tree header");LogRejection(*tree);return false;
        }
        auto fitted=tree->fitted.find(mesh);
        if(fitted==tree->fitted.end()){
            const MeshVertexF *cv=group.verts;const int cn=group.count;
            std::string key((const char*)cv,sizeof(MeshVertexF)*(size_t)std::max(0,cn));
            // Lit fits sample specular and normals through the card's triangles. Equal vertex bytes
            // alone do not imply equal interpolation (a quad can use either diagonal), so the key
            // includes the triangles for lit trees (#465).
            if(tree->shade){
                key.insert(0,reinterpret_cast<const char*>(&cn),sizeof(cn));
                if(group.triangleCount)key.append(reinterpret_cast<const char*>(group.triangles),sizeof(*group.triangles)*(size_t)group.triangleCount*3);
                else for(int i=0;i<mesh->triangleCount;i++){const auto &indices=mesh->pTriangles[i].vertexIndex;key.append(reinterpret_cast<const char*>(indices),sizeof(indices));}
            }
            auto shared=tree->fittedByCard.find(key);
            if(shared!=tree->fittedByCard.end())fitted=tree->fitted.emplace(mesh,shared->second).first;
            else{
                auto empty=std::make_shared<Fitted>();
                ScenerySourceFit::Fit fit;
                if(!ScenerySourceFit::Build(cv,cn,fit,!placed)){
                    tree->fitted.emplace(mesh,empty);tree->fittedByCard.emplace(key,empty);Reject(*tree,"source card is cropped, nonplanar or invalid for full-canvas fit");LogRejection(*tree);return false;
                }
                auto parts=std::make_shared<Fitted>();parts->parts=tree->parts;
                // Card lighting (SceneryTreeShade.h): the card's specular (its fog factor) and normal, sampled where each
                // tree vertex sits on the card. Both are part of the key (the card bytes). The diffuse colour is not baked:
                // it is applied per draw.
                std::vector<float> cardUv;std::vector<uint32_t> cardSpecular;std::vector<unsigned short> cardTriangles;int cardTriangleCount=0;
                if(tree->shade){
                    for(int i=0;i<cn;i++){cardUv.push_back(cv[i].textureCoordinates[0][0]);cardUv.push_back(cv[i].textureCoordinates[0][1]);
                        cardSpecular.push_back(cv[i].specularColour);}
                    if(group.triangleCount){cardTriangles.assign(group.triangles,group.triangles+group.triangleCount*3);cardTriangleCount=group.triangleCount;}
                    else{for(int i=0;i<mesh->triangleCount;i++)for(int j=0;j<3;j++)cardTriangles.push_back(mesh->pTriangles[i].vertexIndex[j]);cardTriangleCount=mesh->triangleCount;}
                }
                for(auto &part:parts->parts)for(auto &q:part.vertices){float xyz[3];
                    float u=.5f+q.x*tree->sourceHeight/tree->sourceWidth;
                    float sv=1.f-q.y,depth=q.z;
                    // Placed: canvas to card UVs; depth is in canvas heights, the fit's in card heights.
                    if(placed){SceneryAtlas::Canvas(place,u,sv,u,sv);depth*=place.canvas.v1-place.canvas.v0;}
                    fit.Map(u,sv,depth,xyz);
                    if(!std::isfinite(xyz[0])||!std::isfinite(xyz[1])||!std::isfinite(xyz[2])){
                        tree->fitted.emplace(mesh,empty);tree->fittedByCard.emplace(key,empty);Reject(*tree,"source-fit produced nonfinite geometry");LogRejection(*tree);return false;
                    }
                    if(tree->shade){
                        SceneryTreeShade::Sample at;uint32_t specular;float n[3]={0,0,0};
                        if(SceneryTreeShade::Locate((const float(*)[2])cardUv.data(),cn,cardTriangles.data(),cardTriangleCount,u,sv,at)){
                            specular=SceneryTreeShade::Blend(cardSpecular.data(),at);
                            for(int k2=0;k2<3;k2++){const auto &c=cv[at.index[k2]];n[0]+=c.nx*at.weight[k2];n[1]+=c.ny*at.weight[k2];n[2]+=c.nz*at.weight[k2];}
                        }else{
                            specular=SceneryTreeShade::Average(cardSpecular.data(),cn);
                            for(int i=0;i<cn;i++){n[0]+=cv[i].nx;n[1]+=cv[i].ny;n[2]+=cv[i].nz;}
                        }
                        q.specular=specular; // diffuse keeps the crown shading baked in Prepare
                        float length=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
                        if(std::isfinite(length)&&length>1e-6f){q.nx=n[0]/length;q.ny=n[1]/length;q.nz=n[2]/length;}
                    }
                    q.x=xyz[0];q.y=xyz[1];q.z=xyz[2];
                }
                {   // Bounding sphere: box centre, farthest vertex.
                    float lo[3]={INFINITY,INFINITY,INFINITY},hi[3]={-INFINITY,-INFINITY,-INFINITY};
                    for(auto &part:parts->parts)for(auto &q:part.vertices){const float c[3]={q.x,q.y,q.z};for(int k2=0;k2<3;k2++){lo[k2]=std::min(lo[k2],c[k2]);hi[k2]=std::max(hi[k2],c[k2]);}}
                    if(lo[0]<=hi[0]){for(int k2=0;k2<3;k2++)parts->centre[k2]=(lo[k2]+hi[k2])*.5f;
                        float r2=0;for(auto &part:parts->parts)for(auto &q:part.vertices){float dx=q.x-parts->centre[0],dy=q.y-parts->centre[1],dz=q.z-parts->centre[2];r2=std::max(r2,dx*dx+dy*dy+dz*dz);}
                        parts->radius=std::sqrt(r2);}
                }
                tree->fittedByCard.emplace(key,parts);
                fitted=tree->fitted.emplace(mesh,std::move(parts)).first;
            }
        }
        if(fitted->second->parts.empty())return false;
        fittedTrees[k]=fitted->second;
    }
    ++treeReplacementDraws;
    // Apply placement basis exactly once. Source-fit positions are already in
    // original mesh units, not normalized geometry multiplied by height again.
    const FixMatrix &f=object->matrix;
    GfxMatrix m={f.right.x/65536.f,f.right.y/65536.f,f.right.z/65536.f,0,
        f.up.x/65536.f,f.up.y/65536.f,f.up.z/65536.f,0,
        f.forward.x/65536.f,f.forward.y/65536.f,f.forward.z/65536.f,0,
        f.position.x/65536.f,f.position.y/65536.f,f.position.z/65536.f,1};
    // View cull (video.tree_view_cull, default 1): a shell whose bounding sphere is entirely outside
    // the current perspective view draws nothing, so skip its wind rebuild, vertex streaming and
    // draw. Returning true keeps the original card from drawing in its place.
    bool visible[8];int visibleCount=itemCount;for(int k=0;k<itemCount;k++)visible[k]=true;
    if(treeViewCull){
        GfxMatrix view,proj;Gfx_GetTransform(GFX_TRANSFORM_VIEW,&view);Gfx_GetTransform(GFX_TRANSFORM_PROJECTION,&proj);
        float sc=std::sqrt(std::max({m._11*m._11+m._12*m._12+m._13*m._13,m._21*m._21+m._22*m._22+m._23*m._23,m._31*m._31+m._32*m._32+m._33*m._33}));
        visibleCount=0;
        for(int k=0;k<itemCount;k++){
            const Fitted &ft=*fittedTrees[k];
            float cx=ft.centre[0]*m._11+ft.centre[1]*m._21+ft.centre[2]*m._31+m._41;
            float cy=ft.centre[0]*m._12+ft.centre[1]*m._22+ft.centre[2]*m._32+m._42;
            float cz=ft.centre[0]*m._13+ft.centre[1]*m._23+ft.centre[2]*m._33+m._43;
            visible[k]=!SceneryCull::SphereOutside(view,proj,cx,cy,cz,ft.radius*sc);visibleCount+=visible[k];
        }
        if(!visibleCount){++treeViewCulled;return true;}
    }
    if(!treeLogged){Sys_Log("options: tree sidecar active (source-fitted successful override draw)");treeLogged=true;}
    unsigned phase=((unsigned)object->position.x*1664525u)^(unsigned)object->position.z;
    // Distance falloff (video.tree_wind_radius, world units, default 150, 0 =
    // unlimited): wind amplitude fades from full at 60% of the radius to zero
    // at the radius, where the tree draws STATIC - the per-vertex wind math is
    // skipped entirely. At forest depth most trees sit past the radius, which
    // is where the user-visible 14-22 fps replays spent ~11 ms/frame of wind
    // math (todo: rainy replay slowdown). The fade band avoids a sway pop.
    float windScale=1.f;
    if(batchEye[3]>0.5f){
        int radius=Sys_GetOption("video.tree_wind_radius",150);
        if(radius>0){
            float dx=object->position.x/65536.f-batchEye[0],dy=object->position.y/65536.f-batchEye[1],dz=object->position.z/65536.f-batchEye[2];
            float d=std::sqrt(dx*dx+dy*dy+dz*dz);
            float full=radius*0.6f;
            if(d>=radius)windScale=0.f;
            else if(d>full)windScale=(radius-d)/(radius-full);
        }
    }
    const bool windOn=Sys_GetOption("video.tree_wind",0)!=0&&windScale>0.005f;
    // One frame for the whole billboard: a stacked crown and trunk sway as one tree (the wind terms below use the
    // whole mesh's bottom and height, so the crown's base moves with the trunk's top).
    SceneryMotion::WindFrame windFrame={};
    if(windOn){double t0=Sys_GetTicksPrecise();windFrame=SceneryMotion::MakeWindFrame(height,animationTime,phase,Sys_GetOption("video.tree_rustle",100)/100.f);windFrame.ampScale=windScale;timeWindMathNs+=(unsigned long long)((Sys_GetTicksPrecise()-t0)*1e6);}
    // The card keeps the pass's lighting state when its mesh says so (flag 0x20, every stage billboard seen);
    // otherwise it would switch to a stage lighting mode, which the tree does not reproduce: drawn unlit.
    // Each card has its own colour (a stacked crown and trunk card are relit separately).
    CardLight lights[8];
    bool anyShade=false;for(int k=0;k<itemCount;k++)anyShade|=items[k].asset->shade;
    if(anyShade){
        // Card average: the relight writes one colour per object mesh (per vertex only for flag 0x80 meshes).
        // Read from the mesh's slot of the vertex buffer, which is what the card draws (DrawnVertices).
        int n=std::min(mesh->field_0x10,64);
        const GfxVertex *drawn=DrawnVertices(vertexBuffers,mesh,n);
        uint32_t cardColour[2];
        for(int g=0;g<groupCount;g++){uint32_t colours[64];int c=0;
            if(groupCount==1)for(int i=0;i<n;i++)colours[c++]=drawn?drawn[i].diffuse:v[i].diffuseColour;
            else for(int i=0;i<groups[g].count;i++){int ix=groups[g].meshIndex[i];if(ix<n)colours[c++]=drawn?drawn[ix].diffuse:v[ix].diffuseColour;}
            cardColour[g]=SceneryTreeShade::Average(colours,c);
        }
        for(int k=0;k<itemCount;k++){Asset *tree=items[k].asset;if(!tree->shade)continue;
            lights[k].shade=true;lights[k].litCard=(mesh->flags&0x20)!=0;
            // Divided by the tree's mean crown shade: on average the tree is as bright as the card.
            lights[k].cardColour=SceneryTreeShade::Scale(cardColour[items[k].group],1.f/tree->shadeMean);
        }
    }
    if(!windOn){
        FlushTrees(); // keep the recorded order: anything deferred before this tree goes first
        for(int k=0;k<itemCount;k++){if(!visible[k])continue;
            State(m,true,lights[k]);
            for(auto &p:fittedTrees[k]->parts){
                treeTrianglesTotal+=p.vertices.size()/3;
                Gfx_SetTexture(0,p.texture->surface);
                if(!p.vb&&!p.vertices.empty()&&(p.vb=Gfx_CreateVertexBuffer((DWORD)p.vertices.size()))){
                    GfxVertex *dst=Gfx_LockVertexBuffer(p.vb);
                    if(dst){memcpy(dst,p.vertices.data(),p.vertices.size()*sizeof(GfxVertex));Gfx_UnlockVertexBuffer(p.vb);}
                    else{Gfx_DestroyVertexBuffer(p.vb);p.vb=nullptr;}
                }
                if(p.vb)Gfx_DrawPrimitiveVB(GFX_TRIANGLELIST,p.vb,0,(DWORD)p.vertices.size());
                else Gfx_DrawPrimitive(GFX_TRIANGLELIST,p.vertices.data(),p.vertices.size());
            }
            Gfx_PopState();
        }
        return true;
    }
    // Wind: the vertex math of every part is a pure function of the part, the per-tree frame and the cached
    // per-vertex terms. Build the caches here, on the render thread, then either run the math now or defer
    // it to FlushTrees so a batch of trees can be computed on several threads. The draws are always recorded
    // on the render thread, in the order the trees were drawn.
    for(int k=0;k<itemCount;k++){if(!visible[k])continue;
        std::vector<Part> &fittedParts=fittedTrees[k]->parts;
        for(auto &p:fittedParts){
            treeTrianglesTotal+=p.vertices.size()/3;
            if(p.wind.size()!=p.vertices.size()||p.windBottom!=bottom||p.windHeight!=height){
                FlushTrees(); // no pending job may read a cache that is about to change
                double t0=Sys_GetTicksPrecise();
                p.wind.resize(p.vertices.size());
                for(size_t q=0;q<p.vertices.size();q++)p.wind[q]=SceneryMotion::MakeWindVertex(p.vertices[q].u0,p.vertices[q].v0,p.vertices[q].y,bottom,height);
                p.windBottom=bottom;p.windHeight=height;
                timeWindMathNs+=(unsigned long long)((Sys_GetTicksPrecise()-t0)*1e6);
            }
            treeRustledVerticesTotal+=p.vertices.size();
        }
        pendingTrees.Push({m,&fittedParts,windFrame,lights[k]});
    }
    if(!treeBatch)FlushTrees();
    return true;
}

void FlushTrees(){
    if(pendingTrees.Empty())return;
    const size_t batchSize=pendingTrees.Size();
    if(batchSize<8)++windBatchSmall;else ++windBatchLarge;windBatchTrees+=batchSize;
    double t0=Sys_GetTicksPrecise();
    // Workers touch only their own output slot and read the shared, now immutable, part data.
    pendingTrees.ComputeAll(treePool(),[](const PendingTree &t,std::vector<std::vector<GfxVertex>> &out){
        out.resize(t.parts->size());
        for(size_t k=0;k<t.parts->size();k++){
            const Part &p=(*t.parts)[k];out[k].resize(p.vertices.size());
            SceneryMotion::WindPart(p.vertices.data(),out[k].data(),p.wind.data(),p.vertices.size(),t.frame);
        }
    },8); // Keep tiny batches on caller: no worker wake/wait for 1..7 trees.
    double t1=Sys_GetTicksPrecise();
    pendingTrees.RecordAll([](const PendingTree &t,std::vector<std::vector<GfxVertex>> &out){
        State(t.m,true,t.light);
        for(size_t k=0;k<t.parts->size();k++){Gfx_SetTexture(0,(*t.parts)[k].texture->surface);Gfx_DrawPrimitive(GFX_TRIANGLELIST,out[k].data(),out[k].size());}
        Gfx_PopState();
    });
    timeWindMathNs+=(unsigned long long)((t1-t0)*1e6);timeSubmitNs+=(unsigned long long)((Sys_GetTicksPrecise()-t1)*1e6);
    // A flush from inside a draw is already inside that draw's timers; one from the batch loop is not.
    unsigned long long dt=(unsigned long long)((Sys_GetTicksPrecise()-t0)*1e6);
    if(replacementDepth==0)timeReplacementNs+=dt;
    if(drawDepth==0)timeOtherNs+=dt;
}
void SceneryPack_BeginBatch(const float *eye, const void *eyeKey){
    // Read once per viewport batch, not thousands of string lookups per forest frame.
    // Nonpositive radius means unlimited; promote to float before squared thresholds.
    treeLodRadius=std::max(0,Sys_GetOption("video.tree_3d_radius",250));treeViewCull=Sys_GetOption("video.tree_view_cull",1)!=0;
    batchEyeKey=eyeKey;
    treeBatch=true;
    if(eye){batchEye[0]=eye[0];batchEye[1]=eye[1];batchEye[2]=eye[2];batchEye[3]=1.f;}
    else batchEye[3]=0.f;
}
void SceneryPack_BeginBatch(){SceneryPack_BeginBatch(nullptr,nullptr);}
void SceneryPack_FlushBatch(){FlushTrees();}
void SceneryPack_EndBatch(){
    FlushTrees();treeBatch=false;
    static uint64_t loggedAt=0;static unsigned long long small=0,large=0,trees=0;
    if(animationTime<loggedAt){loggedAt=animationTime;small=windBatchSmall;large=windBatchLarge;trees=windBatchTrees;}
    if(animationTime-loggedAt>=65536ull*25){
        if(windBatchTrees!=trees)Sys_Log("tree wind batches: %llu small(serial), %llu large(pool), %llu trees since last log",windBatchSmall-small,windBatchLarge-large,windBatchTrees-trees);
        loggedAt=animationTime;small=windBatchSmall;large=windBatchLarge;trees=windBatchTrees;
    }
}

bool SceneryPack_GetAnimationStatus(unsigned long long *tick,unsigned *frame,unsigned *changes){
    if(!diagnosticObject)return false;
    if(tick)*tick=(unsigned long long)(diagnosticTime/65536);
    if(frame)*frame=diagnosticFrame;
    if(changes)*changes=diagnosticChanges;
    return true;
}

extern "C" double Sys_GetTicksPrecise(void);
void SceneryPack_GetTimeSplit(unsigned long long *windMathNs,unsigned long long *submitNs){if(windMathNs)*windMathNs=timeWindMathNs;if(submitNs)*submitNs=timeSubmitNs;}
void SceneryPack_GetTimeTotals(unsigned long long *replacementNs,unsigned long long *totalNs,unsigned long long *calls){
 if(replacementNs)*replacementNs=timeReplacementNs;if(totalNs)*totalNs=timeOtherNs;if(calls)*calls=timeCalls;
}
// Diagnostics: wall-clock time spent inside the scenery sidecar draws (whole-tree and card paths), nanoseconds since launch.
// The clock reads are themselves a small cost; this build is for measuring, not for the final default.
struct DrawTimer{double t0=Sys_GetTicksPrecise();DrawTimer(){++drawDepth;}~DrawTimer(){--drawDepth;timeOtherNs+=(unsigned long long)((Sys_GetTicksPrecise()-t0)*1e6);++timeCalls;}};
bool SceneryPack_Draw(StageObject *object,const float *billboard){
    DrawTimer drawTimer;
    {double t0=Sys_GetTicksPrecise();++replacementDepth;bool done=DrawReplacement(object,billboard,CGraphics::m_textureCount,CGraphics::GetTextureBuffer(),CGraphics::m_pTextureManager?CGraphics::m_pTextureManager->pVertexBuffers:nullptr);--replacementDepth;timeReplacementNs+=(unsigned long long)((Sys_GetTicksPrecise()-t0)*1e6);if(done)return true;}
    if(!object||!object->pMesh||!billboard||!Sys_GetOption("video.scenery_overrides",1))return false;
    auto mesh=object->pMesh;
    if(!(mesh->flags&2)||!mesh->pTriangles||mesh->triangleCount<1||mesh->triangleCount>64||!mesh->pVertexData||mesh->field_0x10<3||mesh->field_0x10>64)return false;
    int index=mesh->pTriangles[0].textures[0];if(index<0||(unsigned)index>=CGraphics::m_textureCount)return false;
    for(int i=1;i<mesh->triangleCount;i++)if(mesh->pTriangles[i].textures[0]!=index)return false;
    auto source=CGraphics::GetTextureBuffer()[index];if(!source||!source->pSurface)return false;
    Init();auto stem=Stem(source->name);auto wind=windIdentities.find(stem);
    if(wind==windIdentities.end()){
        if(stem.compare(0,4,"tre_")==0&&treeOriginalLogged.insert(stem).second)Sys_Log("options: tree original %s: not covered by verified replacement/wind routes",stem.c_str());
        return false;
    }
    auto id=sourceIdentities.find(source);
    if(!Sys_GetOption("video.tree_wind",0)||id==sourceIdentities.end()||!wind->second.count(id->second))return false;
    auto vertices=(MeshVertexF*)mesh->pVertexData;float bottom=vertices[0].y,top=bottom;
    for(int i=0;i<mesh->field_0x10;i++){bottom=std::min(bottom,vertices[i].y);top=std::max(top,vertices[i].y);}
    float height=top-bottom;if(!std::isfinite(height)||height<=0)return false;
    float phase=((unsigned)object->position.x^(unsigned)object->position.z)%6283*.001f;

    // Colours from the mesh's own vertex buffer slot, as the card draws them (DrawnVertices), not pVertexData.
    const GfxVertex *drawn=DrawnVertices(CGraphics::m_pTextureManager?CGraphics::m_pTextureManager->pVertexBuffers:nullptr,mesh,mesh->field_0x10);
    // Reused across draws (render thread only; at most 64 triangles): no allocation once warm.
    auto &out=windScratch;out.clear();
    for(int i=0;i<mesh->triangleCount;i++)for(int j=0;j<3;j++){
        unsigned ix=mesh->pTriangles[i].vertexIndex[j];if(ix>=(unsigned)mesh->field_0x10)return false;
        auto &v=vertices[ix];float motion=SceneryMotion::Offset(v.y,bottom,height,animationTime,(unsigned)(phase*1000),true);
        out.push_back({v.x+motion,v.y,v.z,v.nx,v.ny,v.nz,drawn?drawn[ix].diffuse:v.diffuseColour,drawn?drawn[ix].specular:v.specularColour,v.textureCoordinates[0][0],v.textureCoordinates[0][1],0,0});
    }
    FlushTrees();State(*(const GfxMatrix*)billboard);Gfx_SetTexture(0,source->pSurface);Gfx_DrawPrimitive(GFX_TRIANGLELIST,out.data(),out.size());Gfx_PopState();
    ++treeWindDraws;
    if(windLogged.insert(stem).second)Sys_Log("options: tree wind active %s (original2Dcard, fixed base; NOT3Dreplacement)",stem.c_str());
    return true;
}

void SceneryPack_GetFrameTotals(unsigned long long *crowdDraws,unsigned long long *crowdTris,unsigned long long *treeTris,unsigned long long *treeUvVertices){
 if(crowdDraws)*crowdDraws=crowdDrawsTotal;if(crowdTris)*crowdTris=crowdTrianglesTotal;if(treeTris)*treeTris=treeTrianglesTotal;if(treeUvVertices)*treeUvVertices=treeRustledVerticesTotal;
}

void SceneryPack_GetTreeStatus(unsigned *replacements,unsigned *wind,unsigned *originalSources,unsigned *farCards){
 if(replacements)*replacements=treeReplacementDraws;
 if(wind)*wind=treeWindDraws;
 if(originalSources)*originalSources=(unsigned)treeOriginalLogged.size();
 if(farCards)*farCards=treeLodCardDraws;
}
unsigned SceneryPack_GetTreeViewCulled(){return treeViewCulled;}
void SceneryPack_GetFitStatus(unsigned *meshes,unsigned *fits,unsigned *buffers){
 unsigned m=0,f=0,b=0;for(auto &e:assets){m+=(unsigned)e.fitted.size();f+=(unsigned)e.fittedByCard.size();
  for(auto &x:e.fittedByCard)if(x.second)for(auto &p:x.second->parts)b+=p.vb!=nullptr;}
 if(meshes)*meshes=m;if(fits)*fits=f;if(buffers)*buffers=b;}
void SceneryPack_GetAtlasStatus(unsigned *routed,unsigned *declined){if(routed)*routed=atlasRouted;if(declined)*declined=atlasDeclined;}

// Called AFTER the original material/state binding. No world transform, material,
// culling, lighting, alpha mode, collision pointer or source vertex is changed.
// Fixed-card row path. All eligibility decisions precede drawing, so a mixed
// or invalid material run cannot lose half its original quads.
static bool DrawTreeRow(Mesh *mesh,MeshPart *part,Texture *source){
 if(!Sys_GetOption("video.tree_rows",0))return false;
 GfxMatrix world;Gfx_GetTransform(GFX_TRANSFORM_WORLD,&world);const float*W=&world._11;
 for(int i=0;i<16;i++)if(!std::isfinite(W[i])||std::abs(W[i]-(i%5==0?1.f:0.f))>1e-3f)return false;
 if(!g_routeNodes||g_routeNodeCount<2||g_routeNodeCount>100000)return false;
 auto ident=sourceIdentities.find(source);if(ident==sourceIdentities.end())return false;
 Init();Asset*asset=nullptr;const auto stem=Stem(source->name);
 for(auto&id:identities)if(id.source==stem&&id.hash==ident->second)
  for(auto&a:assets)if(a.entry.kind=="tree-row"&&a.entry.source==stem&&a.entry.archive==id.archive)asset=&a;
 if(!asset||!Prepare(*asset))return false;
 // The high-source row recipe is normalized to a square canvas. Low-source
 // originals have their own exact DDS identities but share that reconstruction.
 if(asset->sourceWidth!=256||asset->sourceHeight!=256)return false;
 if(part->indexCount<6||part->indexCount>12000||part->indexCount%6||part->minIndex<0||mesh->field_0x10<4||mesh->field_0x10>65536)return false;
 auto*v=(const MeshVertexF*)mesh->pVertexData;
 std::vector<unsigned short> indices;std::string original;
 for(int i=0;i<part->indexCount;i++){
  unsigned j=unsigned(part->pData[i])+unsigned(part->minIndex);if(j>=unsigned(mesh->field_0x10))return false;
  indices.push_back(j);original.append((const char*)&v[j].x,12);original.append((const char*)v[j].textureCoordinates[0],8);
 }
 auto hash=SceneryIdentity::SHA256(original.data(),original.size());bool known=false;
 for(auto h:fixedStripSources)if(hash==h){known=true;break;}if(!known)return false;
 // Cache is bounded across parts. Reaching the budget retains the existing
 // relief, never mutates source geometry or the collision structures.
 auto cached=rowParts.find(part);
 if(cached!=rowParts.end()&&(cached->second.asset!=asset||cached->second.route!=g_routeNodes||cached->second.routeCount!=g_routeNodeCount||cached->second.hash!=hash)){
  rowVertexCount-=cached->second.count;rowParts.erase(cached);cached=rowParts.end();
 }
 if(cached==rowParts.end()){
  RowPart data;data.asset=asset;data.route=g_routeNodes;data.routeCount=g_routeNodeCount;data.hash=hash;
  size_t perRow=0;float front=.5f;float lo[5]={.5,.5,.5,.5,.5},hi[5]={-.5,-.5,-.5,-.5,-.5};
  for(auto&p:asset->parts){perRow+=p.vertices.size();for(auto&q:p.vertices){front=std::min(front,q.z);if(p.rowTree<0||p.rowTree>4)return false;lo[p.rowTree]=std::min(lo[p.rowTree],q.x);hi[p.rowTree]=std::max(hi[p.rowTree],q.x);}}
  const size_t total=perRow*size_t(part->indexCount/6);
  if(!perRow||total>1000000||rowVertexCount+total>2000000)return false;
  std::vector<float>route;route.reserve(size_t(g_routeNodeCount)*2);
  for(int i=0;i<g_routeNodeCount;i++){route.push_back(g_routeNodes[i].position.x/65536.f);route.push_back(g_routeNodes[i].position.z/65536.f);}
  auto build=[&](){
  for(int at=0;at<part->indexCount;at+=6){
   MeshVertexF c[4];unsigned short ids[4];unsigned mask=0;
   for(int i=0;i<6;i++){
    auto j=indices[at+i];float u=v[j].textureCoordinates[0][0],t=v[j].textureCoordinates[0][1];
    if((u!=0&&u!=1)||(t!=0&&t!=1))return false;
    int k=int(u)+2*int(t);if((mask&(1u<<k))&&ids[k]!=j)return false;c[k]=v[j];ids[k]=j;mask|=1u<<k;
   }
   if(mask!=15)return false;
   // Reject degenerate or duplicate triangles despite having all four corners.
   for(int i=0;i<6;i+=3)if(indices[at+i]==indices[at+i+1]||indices[at+i]==indices[at+i+2]||indices[at+i+1]==indices[at+i+2])return false;
   TreeRowFit::Frame fit;if(!TreeRowFit::Build(c,route.data(),g_routeNodeCount,fit))return false;fit.front=front;
   for(auto&p:asset->parts){
    if(!fit.SetTree(lo[p.rowTree],hi[p.rowTree]))return false;
    RowDraw draw;draw.texture=p.texture;
    for(int k=0;k<4;k++)draw.ids[k]=ids[k];
    draw.vertices.reserve(p.vertices.size());draw.weights.reserve(p.vertices.size());
    for(auto&q:p.vertices){float xyz[3];if(!fit.Map(q.x,q.y,q.z,xyz))return false;
     // Conservative local route guard, tested at each actual vertex against
     // all route segments. No row vertex may move closer to the route than
     // its position on the original card plane.
     float base[3];fit.Base(q.x,base);
     if(!TreeRowFit::AwaySafe(base,xyz,route.data(),g_routeNodeCount))return false;
     GfxVertex out=q;out.x=xyz[0];out.y=xyz[1];out.z=xyz[2];
     float nx=q.nx;
     out.nx=nx*fit.fit.du[0]/fit.width+q.nz*fit.away[0];out.ny=q.ny;out.nz=nx*fit.fit.du[2]/fit.width+q.nz*fit.away[2];
     float nl=std::sqrt(out.nx*out.nx+out.ny*out.ny+out.nz*out.nz);if(!std::isfinite(nl)||nl<1e-6f)return false;out.nx/=nl;out.ny/=nl;out.nz/=nl;
     draw.vertices.push_back(out);draw.weights.push_back({fit.anchor+(q.x-fit.center)*fit.scale/fit.width,1-q.y*fit.scale/fit.fit.height});
     if(const float*crest=RoadCrest_MeshOffsets(mesh)){const float cu=draw.weights.back()[0],ct=draw.weights.back()[1];draw.vertices.back().y+=(crest[ids[0]]*(1-cu)+crest[ids[1]]*cu)*(1-ct)+(crest[ids[2]]*(1-cu)+crest[ids[3]]*cu)*ct;}   // rounded crests: with the card
    }
    data.draws.push_back(std::move(draw));
   }
  }
  return true;};
  data.ready=build();if(data.ready){data.count=total;rowVertexCount+=total;}else data.draws.clear();cached=rowParts.emplace(part,std::move(data)).first;
 }
 if(!cached->second.ready)return false;
 if(!rowLogged){Sys_Log("options: reconstructed tree rows active %s (%zu triangles in first run; visual only, hand reconstructed)",stem.c_str(),cached->second.count/3);rowLogged=true;}
 // Refresh source lighting/fog colours, not stale cached daylight values.
 FlushTrees();State(world,true);
 for(auto&draw:cached->second.draws){
  for(size_t i=0;i<draw.vertices.size();i++){
   auto&q=draw.vertices[i];float u=draw.weights[i][0],t=draw.weights[i][1];float w[]={ (1-u)*(1-t),u*(1-t),(1-u)*t,u*t };
   for(int col=0;col<2;col++){
    unsigned char *dst=(unsigned char*)&q.diffuse+col*4;
    for(int k=0;k<4;k++){float value=0;for(int b=0;b<4;b++)value+=((const unsigned char*)&v[draw.ids[b]].diffuseColour)[col*4+k]*w[b];dst[k]=(unsigned char)(value+.5f);}
   }
  }
  Gfx_SetTexture(0,draw.texture->surface);Gfx_DrawPrimitive(GFX_TRIANGLELIST,draw.vertices.data(),draw.vertices.size());treeTrianglesTotal+=draw.vertices.size()/3;
 }
 Gfx_PopState();return true;
}


// Generic strip volume: StageGates::kGenericStrips stages, verified strip cutouts
// (StripCutoutSources.inc) only. Draws the body BEHIND the card, which the game
// has just drawn itself, so the road-facing edge and every source vertex,
// collision record and render state stay as they were.
// The stage's route as x, z pairs in world units; empty without one.
static const std::vector<float> &RouteXZ(){
 auto&xz=stripRoute;if(!g_routeNodes||g_routeNodeCount<1||g_routeNodeCount>100000){xz.clear();return xz;}
 if(xz.empty()||stripSiteRoute!=g_routeNodes||stripSiteCount!=g_routeNodeCount){
  stripSiteRoute=g_routeNodes;stripSiteCount=g_routeNodeCount;xz.clear();xz.reserve(size_t(g_routeNodeCount)*2);
  for(int i=0;i<g_routeNodeCount;i++){xz.push_back(g_routeNodes[i].position.x/65536.f);xz.push_back(g_routeNodes[i].position.z/65536.f);}
  if(xz.size()>=4&&stripSite.Ready())stripSite.Join(xz.data(),(int)xz.size()/2);
 }
 return xz;
}
void SceneryPack_SetStripStage(const void*scene,size_t sceneSize,const void*scenery,size_t scenerySize){
 stripSite.Clear();stripRoute.clear();
 if(!Sys_GetOption("video.generic_strips",0)&&!Sys_GetOption("video.strip_hedge",0)&&!Sys_GetOption("video.brush_volume",0))return;
 stripSite.Load((const uint8_t*)scene,sceneSize,(const uint8_t*)scenery,scenerySize,[](float x,float y,float z){return RoadCrest_SceneryOffset(x,y,z);});
}
// Shape of the body behind one card (UV-corner order) in this stage; not placed when the card is unknown.
static StripVolume::Body PlaceStrip(const MeshVertexF c[4],float depth,bool match){
 StripVolume::Body body;const auto&route=RouteXZ();if(!stripSite.Joined()||route.size()<4)return body;
 if(stripSite.Shape(c,depth,match,route.data(),(int)route.size()/2,body)){stripsPlaced++;stripsOpen+=body.open[0]+body.open[1];}
 return body;
}

static void DrawGenericStrip(Mesh *mesh,MeshPart *part,Texture *source,bool bothFaces){
 if(reflectionEpoch)return;   // car reflections (small, 80 m) show the card alone
 GfxMatrix world;Gfx_GetTransform(GFX_TRANSFORM_WORLD,&world);const float*W=&world._11;
 for(int i=0;i<16;i++)if(!std::isfinite(W[i])||std::abs(W[i]-(i%5==0?1.f:0.f))>1e-3f)return;   // temp.sht strips are world-space
 if(!g_routeNodes||g_routeNodeCount<2||g_routeNodeCount>100000)return;
 const unsigned char*alpha=nullptr;int aw=0,ah=0;if(!France1Textures_CutoutAlpha(source,&alpha,&aw,&ah))return;
 auto&st=stripTemplates[source];
 if(st.alpha!=alpha){st.alpha=alpha;st.ok=StripVolume::BuildTemplate(alpha,aw,ah,st.tpl);}
 if(!st.ok||st.tpl.v.empty()||st.tpl.v.size()>4096)return;
 auto found=genericParts.find(part);
 if(found!=genericParts.end()&&(found->second.route!=g_routeNodes||found->second.routeCount!=g_routeNodeCount)){if(found->second.vb)Gfx_DestroyVertexBuffer(found->second.vb);genericParts.erase(found);found=genericParts.end();}
 const auto*v=(const MeshVertexF*)mesh->pVertexData;
 if(found==genericParts.end()){
  GenericPart data;data.route=g_routeNodes;data.routeCount=g_routeNodeCount;
  if(part->indexCount>=6&&part->indexCount<=12000&&part->indexCount%6==0&&part->minIndex>=0&&mesh->field_0x10>=4&&mesh->field_0x10<=65536){
   const auto&route=RouteXZ();
   float lo[3]={1e30f,1e30f,1e30f},hi[3]={-1e30f,-1e30f,-1e30f};
   for(int at=0;at<part->indexCount;at+=6){
    unsigned short ids[4];MeshVertexF c[4];unsigned mask=0;bool ok=true;
    for(int k=0;k<6&&ok;k++){
     unsigned j=unsigned(part->pData[at+k])+unsigned(part->minIndex);if(j>=unsigned(mesh->field_0x10)){ok=false;break;}
     float u=v[j].textureCoordinates[0][0],t=v[j].textureCoordinates[0][1];if((u!=0&&u!=1)||(t!=0&&t!=1)){ok=false;break;}
     int slot=int(u)+2*int(t);if(mask&(1u<<slot)){if(ids[slot]!=j)ok=false;continue;}
     mask|=1u<<slot;ids[slot]=(unsigned short)j;c[slot]=v[j];
    }
    StripVolume::Quad q;
    if(!ok||mask!=15||!StripVolume::FitQuad(c,ids,route.data(),g_routeNodeCount,q))continue;   // that card keeps its flat original
    const auto body=PlaceStrip(c,q.depth,true);if(body.placed)q.body=body;
    data.quads.push_back(q);
    for(int k=0;k<4;k++){const float*p=&c[k].x;for(int a=0;a<3;a++){lo[a]=std::min(lo[a],p[a]);hi[a]=std::max(hi[a],p[a]);}}
   }
   if(!data.quads.empty()){
    float r2=0;for(int a=0;a<3;a++){data.center[a]=(lo[a]+hi[a])*.5f;r2+=(hi[a]-lo[a])*(hi[a]-lo[a])*.25f;}
    data.radius=std::sqrt(r2)+StripVolume::kDepthMax*2;data.ready=true;
    // Ragged ends, unless this part would outgrow its 16-bit indices with them.
    for(auto&k:data.quads)data.fringe+=StripVolume::FringeCount(st.tpl,k);
    if(data.quads.size()*st.tpl.v.size()+data.fringe>65535){data.fringe=0;for(auto&k:data.quads)for(auto&end:k.body.fringe)end[0]=end[1]=0;}
    stripsFringe+=data.fringe;
   }
  }
  found=genericParts.emplace(part,std::move(data)).first;
  if(found->second.ready&&!genericLogged){genericLogged=true;Sys_Log("scenery: generic strip volume active %s (%zu quads, %s, %d trees; road edge fixed, visual only)",Stem(source->name).c_str(),found->second.quads.size(),st.tpl.dense?"dense hedge body":"sparse per-tree blades",st.tpl.trees);}
 }
 auto&gp=found->second;if(!gp.ready)return;
 GfxMatrix view,proj;Gfx_GetTransform(GFX_TRANSFORM_VIEW,&view);Gfx_GetTransform(GFX_TRANSFORM_PROJECTION,&proj);
 if(SceneryCull::SphereOutside(view,proj,gp.center[0],gp.center[1],gp.center[2],gp.radius))return;
 // Camera from the (rigid) view matrix; far cards stay flat like far trees (video.tree_3d_radius).
 float eye[3]={-(view._41*view._11+view._42*view._12+view._43*view._13),-(view._41*view._21+view._42*view._22+view._43*view._23),-(view._41*view._31+view._42*view._32+view._43*view._33)};
 const float radius=(float)treeLodRadius,r2=radius*radius;
 const auto&tpl=st.tpl;const size_t nv=tpl.v.size();const float*crest=RoadCrest_MeshOffsets(mesh);
 auto expand=[&](GfxVertex*out){
  for(auto&q:gp.quads){
   if(crest){   // rounded crests: the body moves with its card
    MeshVertexF moved[4];StripVolume::Quad at=q;for(int k=0;k<4;k++){moved[k]=v[q.ids[k]];moved[k].y+=crest[q.ids[k]];at.ids[k]=(unsigned short)k;}
    StripVolume::Expand(tpl,at,moved,out);StripVolume::ExpandFringe(tpl,at,moved,out+nv);
   }else{StripVolume::Expand(tpl,q,v,out);StripVolume::ExpandFringe(tpl,q,v,out+nv);}
   out+=nv+StripVolume::FringeCount(tpl,q);
  }
 };
 // Relit since the buffer was written? Then this draw uses the scratch; settled colours are written again.
 if(gp.colours.size()!=gp.quads.size()){gp.colours.assign(gp.quads.size(),{});gp.settled=0;}
 bool relit=false;
 for(size_t i=0;i<gp.quads.size();i++)for(int k=0;k<4;k++){const auto&c=v[gp.quads[i].ids[k]];auto*w=&gp.colours[i][k*2];if(w[0]!=c.diffuseColour||w[1]!=c.specularColour){w[0]=c.diffuseColour;w[1]=c.specularColour;relit=true;}}
 const size_t total=gp.quads.size()*nv+gp.fringe;if(total>65535)return;
 if(relit)gp.settled=gp.vb?1:0;
 if(!gp.vb||(gp.settled&&++gp.settled>8)){
  if(!gp.vb)gp.vb=Gfx_CreateVertexBuffer((DWORD)total);
  GfxVertex*out=gp.vb?Gfx_LockVertexBuffer(gp.vb):nullptr;if(!out)return;
  expand(out);Gfx_UnlockVertexBuffer(gp.vb);gp.settled=0;
 }
 stripIndices.clear();size_t base=0;
 for(auto&q:gp.quads){
  const MeshVertexF&a=v[q.ids[0]],&d=v[q.ids[3]];const float dx=(a.x+d.x)*.5f-eye[0],dy=(a.y+d.y)*.5f-eye[1],dz=(a.z+d.z)*.5f-eye[2],away2=dx*dx+dy*dy+dz*dz;
  if(!(radius>0)||away2<=r2){const float thin=std::max(StripVolume::kLayerView*q.depth,q.width);StripVolume::Emit(tpl,q,base,away2>thin*thin,bothFaces,stripIndices);StripVolume::EmitFringe(tpl,q,base+nv,away2>thin*thin,bothFaces,stripIndices);++genericQuadsDrawn;}
  base+=nv+StripVolume::FringeCount(tpl,q);
 }
 if(stripIndices.empty())return;
 if(gp.settled){stripScratch.resize(total);expand(stripScratch.data());Gfx_DrawIndexedPrimitive(GFX_TRIANGLELIST,stripScratch.data(),(DWORD)total,stripIndices.data(),(DWORD)stripIndices.size());}
 else Gfx_DrawIndexedPrimitiveVB(GFX_TRIANGLELIST,gp.vb,0,(DWORD)total,stripIndices.data(),(DWORD)stripIndices.size());
}

// After the card: strips are alpha tested with depth writes and no blending, so the picture is the
// same as with the body first, and what the card hides of the body is never shaded.
void SceneryPack_DrawBehindPart(Mesh *mesh,MeshPart *part){
 if(!mesh||!part||!Sys_GetOption("video.generic_strips",0)||!Sys_GetOption("video.scenery_overrides",1)||!Sys_GetOption("video.tree_overrides",1)||
    !Sys_GetOption("video.texture_uprez",0)||!(mesh->flags&0x800)||mesh->flags&2||part->texture<0||unsigned(part->texture)>=CGraphics::m_textureCount)return;
 Texture*source=CGraphics::GetTextureBuffer()[part->texture];if(!source||!source->pSurface||!mesh->pVertexData||!part->pData)return;
 if(France1Textures_StageAllows(StageGates::kGenericStrips)&&France1Textures_IsStripCutout(source))DrawGenericStrip(mesh,part,source,CGraphics::m_cullMode!=GFX_CULL_NONE);
}

bool SceneryPack_DrawFixedPart(Mesh *mesh,MeshPart *part){
 if(!mesh||!part||!Sys_GetOption("video.scenery_overrides",1)||!Sys_GetOption("video.tree_overrides",1)||
    !Sys_GetOption("video.texture_uprez",0)||!(mesh->flags&0x800)||mesh->flags&2||part->texture<0||unsigned(part->texture)>=CGraphics::m_textureCount)return false;
 Texture*source=CGraphics::GetTextureBuffer()[part->texture];if(!source||!source->pSurface||!mesh->pVertexData||!part->pData)return false;
 // Generic-strip stages run nothing here: the game draws the card, SceneryPack_DrawBehindPart its body.
 // gre01 also has its brush-wall path; there the generic body takes what that path leaves.
 if(France1Textures_StageAllows(StageGates::kGenericStrips)&&!France1Textures_StageAllows(StageGates::kBrushWalls))return false;
 auto name=Stem(source->name);if(name.compare(0,5,"tresh")&&name.compare(0,6,"tre_w2")&&name.compare(0,6,"tre_wl")&&name.compare(0,7,"bsh_st1")&&name.compare(0,7,"bsh_sh1")&&name.compare(0,6,"tre_s1"))return false;
 // DDS identities are added by the private texture helper, independently of the
 // individual billboard pack. A same-named modified source never enters here.
 if(!France1Textures_IsVerifiedCutout(source))return false;
 // A valid explicitly selected individual-tree row takes priority. The
 // separately opt-in hedge remains fallback only, never layered on a row.
 if(name.compare(0,5,"tresh")==0&&France1Textures_StageAllows(StageGates::kTreeRows)&&DrawTreeRow(mesh,part,source))return true;
 // Greece1 brush walls (gre01 temp.sht stage-object bsh_sh1* parts): the flat card gets
 // draw-time depth - interior alpha relief plus a taller darkened back layer
 // ("skybreak"). Exact-source only: part hash + verified cutout + live dial.
 if(!name.compare(0,7,"bsh_sh1")&&France1Textures_StageAllows(StageGates::kBrushWalls)){
  int reliefDial=Sys_GetOption("video.brush_relief",100);
  if(reliefDial>0){
   GfxMatrix wmat;Gfx_GetTransform(GFX_TRANSFORM_WORLD,&wmat);const float*W=&wmat._11;
   auto bfound=brushParts.find(part);
   if(bfound!=brushParts.end()&&Sys_GetOption("video.brush_volume",0)!=0&&memcmp(bfound->second.world,W,sizeof(float)*16)!=0){brushParts.erase(bfound);bfound=brushParts.end();}   // shared mesh drawn under another node: rebuild for this placement
   if(bfound==brushParts.end()){
    BrushPart data;
    if(part->indexCount<6||part->indexCount>12000||part->minIndex<0)return false;
    auto*v=(const MeshVertexF*)mesh->pVertexData;
    std::vector<unsigned short>indices;std::string original;
    for(int i=0;i<part->indexCount;i++){
     unsigned j=unsigned(part->pData[i])+part->minIndex;if(j>=unsigned(mesh->field_0x10))return false;
     indices.push_back(j);original.append((const char*)&v[j].x,12);original.append((const char*)v[j].textureCoordinates[0],8);
    }
    auto hash=SceneryIdentity::SHA256(original.data(),original.size());bool known=false;for(auto h:gre01BrushSources)if(hash==h){known=true;break;}
    if(known){
     // One flat quad (2 triangles, 4 corners in UV-corner order) per part.
     unsigned uniq[4];int used=0;
     for(auto j:indices){bool f=false;for(int k=0;k<used;k++)if(uniq[k]==j)f=true;if(!f){if(used==4){used=-1;break;}uniq[used++]=j;}}
     if(used==4){
      MeshVertexF c[4];bool ok=true;
      for(int k=0;k<4;k++){
       float tu=v[uniq[k]].textureCoordinates[0][0],tv=v[uniq[k]].textureCoordinates[0][1];
       if((tu!=0&&tu!=1)||(tv!=0&&tv!=1)){ok=false;break;}
       c[(int(tu)+2*int(tv))]=v[uniq[k]];   // slot by UV corner
      }
      if(ok){
       float e1[3]={c[1].x-c[0].x,c[1].y-c[0].y,c[1].z-c[0].z},e2[3]={c[2].x-c[0].x,c[2].y-c[0].y,c[2].z-c[0].z};
       float n[3]={e1[1]*e2[2]-e1[2]*e2[1],e1[2]*e2[0]-e1[0]*e2[2],e1[0]*e2[1]-e1[1]*e2[0]};
       float nl=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
       const unsigned char*alpha=nullptr;int aw=0,ah=0;
       if(nl>1e-5f&&France1Textures_CutoutAlpha(source,&alpha,&aw,&ah)){
        n[0]/=nl;n[1]/=nl;n[2]/=nl;
        // Road-facing edge stays fixed; all depth (relief, back card, volume
        // slices) goes AWAY from the route. Side comes from the stage route
        // polyline, never from the quad's winding. No route match = no volume.
        static const RallyRouteNode*routeKey=nullptr;static int routeKeyCount=0;static std::vector<float>routeXZ;
        if(g_routeNodes&&g_routeNodeCount>0&&(routeKey!=g_routeNodes||routeKeyCount!=g_routeNodeCount)){
         routeXZ.clear();for(int i=0;i<g_routeNodeCount;i++){routeXZ.push_back(g_routeNodes[i].position.x/65536.f);routeXZ.push_back(g_routeNodes[i].position.z/65536.f);}
         routeKey=g_routeNodes;routeKeyCount=g_routeNodeCount;
        }
        static int volumeLogs=0;
        bool volumeOn=Sys_GetOption("video.brush_volume",0)!=0;   // experimental, off by default
        float qaL[3]={c[0].x,c[0].y,c[0].z},qbL[3]={c[1].x,c[1].y,c[1].z},qa[3],qb[3],nW[3],awayW[3]={0,0,0},away[3]={0,0,0};
        // The recovered stage data has vertices already in world space with an identity record matrix, and
        // the static stage draw (Game.cpp Game_DrawStaticStageObjects) sets no world matrix: the ambient WORLD
        // is the identity set by Game_DrawCulledSectorShadows. Any other ambient matrix is an unverified frame: decline.
        bool rigid=BrushRelief::RigidWorld(W);
        for(int wi=0;wi<16&&rigid;wi++)if(std::fabs(W[wi]-((wi%5)==0?1.f:0.f))>1e-3f)rigid=false;
        bool routeOk=false;
        if(volumeOn&&rigid&&g_routeNodes&&g_routeNodeCount>0){
         // Wall quads are object-local: take them to world space (the route's space) first.
         BrushRelief::PointToWorld(W,qaL,qa);BrushRelief::PointToWorld(W,qbL,qb);BrushRelief::DirToWorld(W,n,nW);
         routeOk=BrushRelief::AwayFromRoadClear(qa,qb,nW,routeXZ.data(),g_routeNodeCount,awayW);   // far / side-on walls too, never toward any road
         if(routeOk)BrushRelief::DirToLocal(W,awayW,away);   // back to local so Build() offsets are along away-from-road
        }
        static unsigned extruded=0,declined=0;
        if(volumeOn&&volumeLogs<4){volumeLogs++;Sys_Log("scenery: gre01 brush wall local mid (%.1f,%.1f,%.1f) world mid (%.1f,%.1f) rigid=%d world normal (%.2f,%.2f) away world (%.2f,%.2f) -> %s",(qaL[0]+qbL[0])*.5f,(qaL[1]+qbL[1])*.5f,(qaL[2]+qbL[2])*.5f,(qa[0]+qb[0])*.5f,(qa[2]+qb[2])*.5f,(int)rigid,nW[0],nW[2],awayW[0],awayW[2],routeOk?"extruded":"declined");}
        if(routeOk){
         data.ready=BrushRelief::Build(c,away,alpha,aw,ah,reliefDial,true,data.vertices,BrushRelief::kVolumeSlices);
         BrushRelief::Indices(true,data.indices,BrushRelief::kVolumeSlices);
         if(data.ready)StripSite::FitWall(c,away,PlaceStrip(c,BrushRelief::kVolumeStep*BrushRelief::kVolumeSlices,false),BrushRelief::kVolumeSlices,data.vertices,data.indices);
         for(int k=0;k<4;k++)data.corners[k]=c[k];memcpy(data.world,W,sizeof(float)*16);
         if(++extruded==1)Sys_Log("scenery: gre01 brush volume active (road-facing edge fixed, extruded away from route; visual only)");
        }else if(!volumeOn&&Sys_GetOption("video.brush_relief_legacy",0)!=0){   // legacy relief + back card along the UNVERIFIED quad-winding normal (may point toward the road); opt-in only
         data.ready=BrushRelief::Build(c,n,alpha,aw,ah,reliefDial,true,data.vertices);
         BrushRelief::Indices(true,data.indices);
         for(int k=0;k<4;k++)data.corners[k]=c[k];
        }else if(!volumeOn){/* default: original flat wall, nothing drawn differently */}else if(++declined==1)Sys_Log("scenery: gre01 brush volume declined for a wall (no route nodes, none within 60 units, wall not vertical, ambiguous side, or non-identity ambient world matrix; %d route nodes); keeping the flat original",g_routeNodeCount);
       }
      }
     }
    }
    if(const float*crest=RoadCrest_MeshOffsets(mesh)){   // rounded crests: with the wall's own card
     float dy[4]={0,0,0,0};for(auto j:indices)dy[int(v[j].textureCoordinates[0][0])+2*int(v[j].textureCoordinates[0][1])&3]=crest[j];
     for(auto&q:data.vertices)q.y+=dy[0]*q.bary[0]+dy[1]*q.bary[1]+(dy[2]*(1-q.u)+dy[3]*q.u)*q.bary[2];
    }
    memcpy(data.world,W,sizeof(float)*16);
    bfound=brushParts.emplace(part,std::move(data)).first;
   }
   auto&bdata=bfound->second;
   if(bdata.ready){
    FillOnceAndDraw(bdata.scratch,[&](std::vector<GfxVertex> &scratch){
    scratch.resize(bdata.indices.size());
    for(size_t i=0;i<bdata.indices.size();i++){
     auto&q=bdata.vertices[bdata.indices[i]];
     // Live diffuse bilinear from the quad's four corner vertices (runtime
     // lighting/fog rewrites original colours; read them live, FixedStrip pattern).
     float r=0,g=0,b=0,a=0;
     const MeshVertexF*corners=bdata.corners;
     float wC[4]={q.bary[0],q.bary[1],(1-q.u)*q.bary[2],q.u*q.bary[2]};
     for(int k=0;k<4;k++){
      auto*cb=(const unsigned char*)&corners[k].diffuseColour;
      b+=cb[0]*wC[k];g+=cb[1]*wC[k];r+=cb[2]*wC[k];a+=cb[3]*wC[k];
     }
     r*=q.shade;g*=q.shade;b*=q.shade;
     DWORD col=((DWORD)(a+.5f)<<24)|((DWORD)(r+.5f)<<16)|((DWORD)(g+.5f)<<8)|(DWORD)(b+.5f);
     scratch[i]={q.x,q.y,q.z,0,1,0,col,0,q.u,q.v,0,0};
    }});
    return true;
   }
  }
 }
 GfxMatrix fixedWorld;Gfx_GetTransform(GFX_TRANSFORM_WORLD,&fixedWorld);
 const float*fixedW=&fixedWorld._11;
 // Stage row (StageGates.h) decides which fixed-part features this stage may run.
 const int hedgeOption=Sys_GetOption("video.strip_hedge",0)!=0&&France1Textures_StageAllows(StageGates::kStripHedge);
 auto found=fixedParts.find(part);
 if(found!=fixedParts.end()&&(found->second.hedgeOption!=hedgeOption||found->second.route!=g_routeNodes||found->second.routeCount!=g_routeNodeCount||memcmp(found->second.world,fixedW,sizeof(float)*16)!=0)){
  fixedParts.erase(found);found=fixedParts.end();
 }
 if(found==fixedParts.end()){
  FixedPart data;data.hedgeOption=hedgeOption;data.route=g_routeNodes;data.routeCount=g_routeNodeCount;memcpy(data.world,fixedW,sizeof(float)*16);std::vector<unsigned short>indices;std::string original;
  if(part->indexCount<6||part->indexCount>12000||part->minIndex<0)return false;
  auto*v=(const MeshVertexF*)mesh->pVertexData;
  for(int i=0;i<part->indexCount;i++){
   unsigned j=unsigned(part->pData[i])+part->minIndex;if(j>=unsigned(mesh->field_0x10))return false;
   indices.push_back(j);original.append((const char*)&v[j].x,12);original.append((const char*)v[j].textureCoordinates[0],8);
  }
  auto hash=SceneryIdentity::SHA256(original.data(),original.size());bool known=false;
  if(France1Textures_StageAllows(StageGates::kFixedStrips))for(auto h:fixedStripSources)if(hash==h){known=true;break;}
  if(known)data.ready=FixedStrip::Build(v,mesh->field_0x10,indices.data(),indices.size(),data.vertices,name.compare(0,5,"tresh")!=0);
  if(data.ready&&name.compare(0,5,"tresh")==0&&hedgeOption){
   // Owner-picked hedge body for the multi-tree strip cards: back card +
   // stepped alpha-contour top cap + side caps, all extruded AWAY from the
   // route. Same frame rules as the brush volume: decline unless the ambient
   // world matrix is the identity (vertices already world-space) and the
   // stage route fixes the away side; winding never decides the side.
   const unsigned char*alpha=nullptr;int aw=0,ah=0;
   GfxMatrix wmat;Gfx_GetTransform(GFX_TRANSFORM_WORLD,&wmat);const float*W=&wmat._11;
   bool rigid=BrushRelief::RigidWorld(W);
   for(int wi=0;wi<16&&rigid;wi++)if(std::fabs(W[wi]-((wi%5)==0?1.f:0.f))>1e-3f)rigid=false;
   std::vector<float>stripRouteXZ;
   if(g_routeNodes&&g_routeNodeCount>0){
    stripRouteXZ.reserve(size_t(g_routeNodeCount)*2);
    for(int i=0;i<g_routeNodeCount;i++){stripRouteXZ.push_back(g_routeNodes[i].position.x/65536.f);stripRouteXZ.push_back(g_routeNodes[i].position.z/65536.f);}
   }
   if(rigid&&France1Textures_CutoutAlpha(source,&alpha,&aw,&ah)&&!stripRouteXZ.empty()){
    unsigned appended=0;
    for(int p=0;p+6<=part->indexCount;p+=6){
     unsigned short qids[4];int used=0;
     for(int j=0;j<6;j++){unsigned short t=indices[p+j];bool f=false;for(int k=0;k<used;k++)if(qids[k]==t)f=true;if(!f){if(used==4){used=-1;break;}qids[used++]=t;}}
     if(used!=4)continue;
     MeshVertexF c[4];unsigned short sids[4];bool ok=true;unsigned slots=0;
     for(int k=0;k<4;k++){
      float tu=v[qids[k]].textureCoordinates[0][0],tv=v[qids[k]].textureCoordinates[0][1];
      if((tu!=0&&tu!=1)||(tv!=0&&tv!=1)){ok=false;break;}
      int slot=int(tu)+2*int(tv);if(slots&(1u<<slot)){ok=false;break;}slots|=1u<<slot;c[slot]=v[qids[k]];sids[slot]=qids[k];
     }
     if(!ok||slots!=15)continue;
     float e1[3]={c[1].x-c[0].x,c[1].y-c[0].y,c[1].z-c[0].z},e2[3]={c[2].x-c[0].x,c[2].y-c[0].y,c[2].z-c[0].z};
     float n[3]={e1[1]*e2[2]-e1[2]*e2[1],e1[2]*e2[0]-e1[0]*e2[2],e1[0]*e2[1]-e1[1]*e2[0]};
     float nl=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);if(nl<1e-5f)continue;
     for(int k=0;k<3;k++)n[k]/=nl;
     float qa[3]={c[0].x,c[0].y,c[0].z},qb[3]={c[1].x,c[1].y,c[1].z},awayW[3]={0,0,0};
     // Every-card side test: far and side-on strips too (Finland1 leftovers), never nearer any road.
     if(!BrushRelief::AwayFromRoadClear(qa,qb,n,stripRouteXZ.data(),g_routeNodeCount,awayW))continue;
     const auto body=PlaceStrip(c,StripHedge::Depth(c),true);
     if(StripHedge::Build(c,sids,awayW,alpha,aw,ah,data.vertices,&body))appended++;
    }
    static unsigned stripLogs=0;
    if(appended&&stripLogs++<4)Sys_Log("scenery: tresh strip hedge active %s (%u quads extruded away from route; visual only)",name.c_str(),appended);
   }
  }
  if(data.ready&&fixedParts.empty())Sys_Log("scenery: fixed source strip relief active %s (%zu triangles in first part); visual only, not individual3Dtrees",name.c_str(),data.vertices.size()/3);
  if(const float*crest=RoadCrest_MeshOffsets(mesh))for(auto&q:data.vertices)for(int b=0;b<4;b++)q.source.y+=q.bary[b]*crest[q.indices[b]];   // rounded crests: with the card
  found=fixedParts.emplace(part,std::move(data)).first;
 }
 auto&data=found->second;
 if(!data.ready)return false;
 FillOnceAndDraw(data.scratch,[&](std::vector<GfxVertex> &scratch){
 scratch.resize(data.vertices.size());float wind=Sys_GetOption("video.tree_wind",0)?std::sin(float(animationTime%(65536ull*25*3600))/(65536.f*25.f)*1.2f)*.05f:0;
 for(size_t i=0;i<data.vertices.size();i++){auto&q=data.vertices[i];auto v=q.source;
  // Runtime lighting/fog updates rewrite original colours. Read them live.
  auto*live=(const MeshVertexF*)mesh->pVertexData;
  for(int colour=0;colour<2;colour++){auto*dst=(unsigned char*)&v.diffuseColour+colour*4;for(int k=0;k<4;k++){float value=0;for(int b=0;b<4;b++)value+=((const unsigned char*)&live[q.indices[b]].diffuseColour)[colour*4+k]*q.bary[b];if(k<3)value*=q.shade;dst[k]=(unsigned char)(value+.5f);}}
 scratch[i]={std::max(q.lo[0],std::min(q.hi[0],v.x+wind*q.weight)),v.y,v.z,v.nx,v.ny,v.nz,v.diffuseColour,v.specularColour,v.textureCoordinates[0][0],v.textureCoordinates[0][1],v.textureCoordinates[1][0],v.textureCoordinates[1][1]};}});
 return true;
}
