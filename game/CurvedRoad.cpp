#include "port/types.h"
#include "CurvedRoad.h"
#include "StageGates.h"
#include "RoadRounding.h"
#include "RoadCrestDraw.h"
#include "ScenerySHA256.h"
#include "GenericFileLoader.h"
#include "FileBuffer.h"
#include "Game.h"
#include "port/sys.h"
#pragma push_macro("rand")
#undef rand
#include <algorithm>
#pragma pop_macro("rand")
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstring>
#include <string>
extern void Track_ResearchExactEdges(bool);
namespace {
void *render=nullptr,*contact=nullptr;unsigned renderSize=0;
bool selected=false;
void Clear(){
 selected=false;Track_ResearchExactEdges(false);RoadCrest_Clear();
 CFileBuffer::FreeGenericFileBuffer(render);CFileBuffer::FreeGenericFileBuffer(contact);
 render=contact=nullptr;
}
bool Original(GenericFile*a,const char*name,const char*hash){
 DWORD n=0;auto*p=CGenericFileLoader::FindFile(a,const_cast<char*>(name),nullptr,&n,0);
 return p&&n<16*1024*1024&&SceneryIdentity::SHA256(p,n)==hash;
}
bool Read(const std::filesystem::path &path,const char*hash,std::vector<char>&out){
 std::error_code ec;if(std::filesystem::is_symlink(path,ec)||!std::filesystem::is_regular_file(path,ec))return false;
 auto n=std::filesystem::file_size(path,ec);if(ec||n==0||n>16*1024*1024)return false;
 std::ifstream f(path,std::ios::binary);out.resize(n);f.read(out.data(),n);
 return f&&SceneryIdentity::SHA256(out.data(),out.size())==hash;
}
}
void CurvedRoad_Begin(GenericFile *a,const char*stage){
 selected=false;Track_ResearchExactEdges(false);
 // Prior session must have been released by the stage's LIFO callbacks.
 // Never free an active render attachment while its sector parts still exist.
 if(render||contact){Sys_Log("roads: active session not released; keeping original new stage");return;}
 const char*dir=Sys_GetRoadDirectory();
 if(!dir||!*dir){
  // --roads round: generic load-time rounding of this stage's own render
  // model (RoadRounding.h), and --road-crest-rounding on top of it or alone
  // (RoadCrest.h). Visual only: contact/FIN/route never replaced.
  const bool round=Sys_GetOption("video.road_round",0)!=0,crest=Sys_GetOption("video.road_crest_rounding",0)!=0,banks=Sys_GetOption("video.bank_rounding",0)!=0;
  if(!round&&!crest&&!banks)return;
  DWORD n=0;auto*p=(const uint8_t*)CGenericFileLoader::FindFile(a,const_cast<char*>("temp.c3d"),nullptr,&n,0);
  std::vector<uint8_t> out;RoadRounding::Stats st;RoadRounding::Options opt;
  // Shoulder/verge/grass edges next to the road are rounded too; variation
  // makes every corner a little different (deterministic per stage).
  opt.variation=std::max(0,std::min(100,Sys_GetOption("video.road_round_variation",60)));
  if(!p||n>=16*1024*1024){Sys_Log("roads: round: %s has no usable render model; original render kept",stage?stage:"?");return;}
  const bool rounded=round&&RoadRounding::Apply(p,n,stage,out,&st,opt);
  if(round&&!rounded)Sys_Log("roads: round: %s has no road outline to round (or unsupported layout); original outline kept",stage?stage:"?");
  bool crested=false;
  if(crest||banks){
   const char*id=stage;for(const char*c=stage;c&&*c;c++)if(*c=='\\'||*c=='/')id=c+1;
   DWORD rn=0;const auto*route=(const uint8_t*)CGenericFileLoader::FindFile(a,const_cast<char*>((std::string(id?id:"")+".cat").c_str()),nullptr,&rn,0);
   std::vector<uint8_t> model=rounded?out:std::vector<uint8_t>(p,p+n);
   crested=RoadCrest_Load(p,n,stage,route,rn,model,crest,banks);if(crested)out.swap(model);
   if(crested)for(const char*name:{"temp.obj","temp.sht"}){DWORD sn=0;const auto*file=(const uint8_t*)CGenericFileLoader::FindFile(a,const_cast<char*>(name),nullptr,&sn,0);RoadCrest_AddScenery(file,sn);}
  }
  if(!rounded&&!crested)return;
  auto*rp=CFileBuffer::AllocateLockedBuffer(out.size());
  if(!rp){RoadCrest_Clear();Sys_Log("roads: round: allocation failed; original render kept");return;}
  if(CGame::RegisterCallback((void*)Clear,nullptr)<0){CFileBuffer::FreeGenericFileBuffer(rp);RoadCrest_Clear();Sys_Log("roads: round: no lifecycle callback slot; original render kept");return;}
  memcpy(rp,out.data(),out.size());render=rp;renderSize=(unsigned)out.size();contact=nullptr;selected=true;
  if(rounded)Sys_Log("roads: round: %s VISUAL-ONLY rounded %d/%d road outline edges and %d/%d shoulder/verge edges (variation %d, %d wobbling, %d strip pairs; %d outside corners cut inward, max %.2fm, %d verge ledges on the road surface; visible road inside the original; +%d vertices, %d->%d triangles, max %.2fm); ORIGINAL contact/FIN/route/physics; native appearance unverified",
   stage,st.roundedEdges,st.outlineEdges,st.corridorRounded,st.corridorEdges,opt.variation,st.wobbleEdges,st.mergedPairs,st.cutCorners,st.maxCut,st.ledges,st.addedVertices,st.trianglesBefore,st.trianglesAfter,st.maxOffset);
  return;
 }
 if(Sys_GetOption("video.road_crest_rounding",0))Sys_Log("roads: crests: not applied with a road pack (--roads finland1/curved); use --roads round or original roads");
 // Per-stage exact-source table (StageGates.h): unknown stages keep originals.
 const StageGates::RoadStage*row=StageGates::FindRoadStage(stage);
 const StageGates::RoadVariant*variant=nullptr;
 if(row){
  DWORD n=0;auto*p=CGenericFileLoader::FindFile(a,const_cast<char*>("temp.c3d"),nullptr,&n,0);
  if(p&&n<16*1024*1024)variant=StageGates::FindRoadVariant(row,SceneryIdentity::SHA256(p,n).c_str());
 }
 const std::string id=row?row->stage:"";
 const bool identity=variant&&Original(a,(id+".hpc").c_str(),row->hpc)&&
 Original(a,(id+"fin.dat").c_str(),row->fin)&&Original(a,(id+".srf").c_str(),row->srf);
 if(!identity){Sys_Log("roads: unsupported stage/source; BOTH original render and contact retained");return;}
 // Visual-only rows never load, allocate or publish a contact replacement.
 const bool paired=row->paired&&row->contactFile&&row->contactHash;
 std::vector<char>r,h;
 if(!Read(std::filesystem::path(dir)/variant->renderFile,variant->renderHash,r)||(paired&&!Read(std::filesystem::path(dir)/row->contactFile,row->contactHash,h))){
 Sys_Log("roads: missing/changed pair; BOTH originals retained");return;}
 auto*rp=CFileBuffer::AllocateLockedBuffer(r.size());auto*hp=paired?CFileBuffer::AllocateLockedBuffer(h.size()):nullptr;
 if(!rp||(paired&&!hp)){CFileBuffer::FreeGenericFileBuffer(rp);CFileBuffer::FreeGenericFileBuffer(hp);Sys_Log("roads: pair allocation failed; BOTH originals retained");return;}
 if(CGame::RegisterCallback((void*)Clear,nullptr)<0){CFileBuffer::FreeGenericFileBuffer(rp);CFileBuffer::FreeGenericFileBuffer(hp);Sys_Log("roads: no lifecycle callback slot; BOTH originals retained");return;}
 memcpy(rp,r.data(),r.size());if(hp)memcpy(hp,h.data(),h.size());render=rp;renderSize=(unsigned)r.size();contact=hp;selected=true;
 // Registered before mesh/sector callbacks, released after them by LIFO unwind.
 Track_ResearchExactEdges(paired);
 if(paired)Sys_Log("roads: experimental %s paired render/contact; FIN unchanged; native handling unverified",row->stage);
 else Sys_Log("roads: %s VISUAL-ONLY render active; ORIGINAL contact/FIN/route/physics preserved; native appearance unverified",row->stage);
}
unsigned CurvedRoad_RenderSize(){return selected&&render?renderSize:0;}
void *CurvedRoad_Render(){return selected?render:nullptr;}
void *CurvedRoad_Contact(){return selected?contact:nullptr;}
