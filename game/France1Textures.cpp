#include "port/types.h"
#include "port/msvcrt.h"
#include "France1Textures.h"
#include "CutoutEdge.h"
#include "StageGates.h"
#include "Texture.h"
#include "Graphics.h"
#include <map>
#include <set>
#include "ScenerySHA256.h"
#include "GenericFileLoader.h"
#include "port/sys.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstring>
#include <sstream>
namespace {
bool active=false,uprez=false;unsigned stageFeatures=0;
std::map<Texture*,GfxTexture*> originals;
std::map<Texture*,GfxTexture*> verifiedCutouts;
std::map<Texture*,std::vector<unsigned char>> cutoutAlpha;
std::set<Texture*> stripCutouts;
struct Source{const char *hash;const char *file;const char *output;};
const Source sources[]={
{"a57557d985545afa97514b5aa331484d77f30b666d2bf4e5e27f55755197c3ef","t_1a-frahit.rgba","051308909c3ca51c24e4928010967a7b65acf3cd3bafd88c31b3edd0ca38e1f8"},
{"662720d7930feaf071d6082a63cecf0d3fd5aebbdbebf7ce6de3d351f2a0393c","t_1b-frahit.rgba","3f1eb6dcaa51a8b937f48234bcd2ee38a252d2677930e772ff51b24b9990ec32"},
{"a78262840120f54a633e4e1896660da1065d0b70b58b0c246664f30f99087e98","t_1a-fralot.rgba","b3516788fd0b1298f61b79735a3213edbe33257b4abef7f08776bd30ed134082"},
{"91cac6cd95bbe2a726a19185d894732fa8553afa095a44bf6385a76ea91c4690","t_1b-fralot.rgba","37b14fe40da04bc88cb023c3d073ed275c1e5d95c9d919411f9b47654c41c522"}};
#include "UprezSources.inc"
#include "StripCutoutSources.inc"
bool Read(const std::filesystem::path&p,std::vector<char>&b,unsigned limit){
 std::error_code ec;if(std::filesystem::is_symlink(p,ec)||!std::filesystem::is_regular_file(p,ec))return false;
 auto n=std::filesystem::file_size(p,ec);if(ec||!n||n>limit)return false;
 b.resize(n);std::ifstream f(p,std::ios::binary);return bool(f.read(b.data(),n));
}
unsigned U32(const std::vector<char>&b,unsigned p){return (unsigned char)b[p]|((unsigned char)b[p+1]<<8)|((unsigned char)b[p+2]<<16)|((unsigned char)b[p+3]<<24);}
}
void France1Textures_Clear(){
 active=false;stageFeatures=0;
 // Check current live records before dereferencing a retained pointer. Texture
 // allocations may have been released/reused during stage unwind.
 for(unsigned i=0;i<CGraphics::m_textureCount;i++){
  Texture*t=CGraphics::m_pTextureManager->textureBuffer[i];auto found=originals.find(t);
  if(found!=originals.end() && t && t->pSurface==found->second)Gfx_SetTextureReplacement(t->pSurface,nullptr);
 }
 originals.clear();verifiedCutouts.clear();cutoutAlpha.clear();stripCutouts.clear();
}
void France1Textures_Begin(GenericFile *archive,const char *stage){
 France1Textures_Clear();
 if(!stage||!Sys_GetTextureDirectory()||!*Sys_GetTextureDirectory())return;
 uprez=Sys_GetOption("video.texture_uprez",0)!=0;
 // Per-stage exact-source table (StageGates.h): fra01 in both modes,
 // uprez-only rows (fin01, gre01) need video.texture_uprez.
 if(!StageGates::TextureStageKnown(stage,uprez)){Sys_Log("textures: stage %s has no %s source row; originals kept",stage,uprez?"uprez":"france1");return;}
 DWORD n=0;const void*p=CGenericFileLoader::FindFile(archive,(char*)"temp.c3d",nullptr,&n,0);
 if(!p||n>4*1024*1024)return;
 stageFeatures=StageGates::StageFeatures(stage,uprez,SceneryIdentity::SHA256(p,n).c_str());
 active=(stageFeatures&(StageGates::kTextures|StageGates::kGenericStrips))!=0;
 Sys_Log("textures: exact-source stage texture test %s; source2x filter, no new detail; native unverified",active?"source verified":"refused");
}
bool France1Textures_Apply(Texture *texture,const void*bytes,unsigned size){
 verifiedCutouts.erase(texture);cutoutAlpha.erase(texture);stripCutouts.erase(texture);
 if(!active||!texture||!texture->pSurface||!bytes||(size<128||size>1024*1024))return false;
 auto hash=SceneryIdentity::SHA256(bytes,size);const Source*source=nullptr;bool strip=false;
 // A stage row with kTextures filters every listed source; a generic-strip row
 // only the full-canvas strip cutouts (StripCutoutSources.inc), never ground.
 const bool ground=(stageFeatures&StageGates::kTextures)!=0,generic=uprez&&(stageFeatures&StageGates::kGenericStrips)!=0;
 if(uprez&&ground){for(auto&s:uprezSources)if(hash==s.hash){source=&s;break;}}
 else if(!uprez&&ground)for(auto&s:sources)if(hash==s.hash){source=&s;break;}
 if(!source&&generic)for(auto&s:stripCutoutSources)if(hash==s.hash){source=&s;strip=true;break;}
 // gre01 has both rows: its own brush/shrub cutouts are ground-row sources and strip cutouts too.
 if(source&&!strip&&generic)for(auto&s:stripCutoutSources)if(hash==s.hash&&!strcmp(s.file,source->file)){strip=true;break;}
 if(!source)return false;
 std::filesystem::path root(Sys_GetTextureDirectory());std::vector<char> manifest,raw;
 if(!Read(root/(uprez?"uprez-textures.tsv":"france1-textures.tsv"),manifest,131072))return false;
 std::istringstream in(std::string(manifest.begin(),manifest.end()));std::string line;if(!std::getline(in,line)||line!=(uprez?"OPENCMR2-UPREZ-TEXTURES-1":"OPENCMR2-FRANCE1-TEXTURES-1"))return false;
 std::string expected;while(std::getline(in,line)){
  std::istringstream row(line);std::string h,file,digest;if(!std::getline(row,h,'\t')||!std::getline(row,file,'\t')||!std::getline(row,digest))return false;
  if(h==hash&&file==source->file){if(!expected.empty())return false;expected=digest;}
 }
 if(expected!=source->output||!Read(root/source->file,raw,2*1024*1024)||SceneryIdentity::SHA256(raw.data(),raw.size())!=expected||raw.size()<20||memcmp(raw.data(),"OCMRRGBA",8))return false;
 if(size<128||memcmp(bytes,"DDS ",4))return false;
 const auto*dds=(const unsigned char*)bytes;
 auto dim=[&](unsigned p){return unsigned(dds[p])|(unsigned(dds[p+1])<<8)|(unsigned(dds[p+2])<<16)|(unsigned(dds[p+3])<<24);};
 unsigned w=U32(raw,8),h=U32(raw,12),levels=U32(raw,16);
 if(!dim(12)||!dim(16)||dim(12)>1024||dim(16)>1024||w!=dim(16)*2||h!=dim(12)*2)return false;
 unsigned wantLevels=1;for(unsigned a=w,b=h;a>1||b>1;a=std::max(1u,a/2),b=std::max(1u,b/2))++wantLevels;
 if(levels!=wantLevels)return false;
 size_t total=20;unsigned a=w,b=h;for(unsigned i=0;i<levels;i++){total+=a*b*4;a=std::max(1u,a/2);b=std::max(1u,b/2);}if(total!=raw.size())return false;
 // The largest picture only: from the second on a step is no larger than a pixel on the screen.
 const bool smoothed=uprez&&Sys_GetOption("video.smooth_cutouts",0)!=0&&CutoutEdge::Smooth((unsigned char*)raw.data()+20,(int)w,(int)h);
 GfxTexture *replacement=Gfx_CreateTexture(w,h,GFX_FORMAT_BGRA8,levels,0);if(!replacement)return false;
 size_t offset=20;a=w;b=h;
 for(unsigned i=0;i<levels;i++){
  GfxLockedRect lock={};if(!Gfx_LockTexture(replacement,0,i,&lock)){Gfx_DestroyTexture(replacement);return false;}
  if(lock.pitch<int(a*4)){Gfx_UnlockTexture(replacement,0,i);Gfx_DestroyTexture(replacement);return false;}
  for(unsigned y=0;y<b;y++){
   auto*dst=(unsigned char*)lock.pixels+y*lock.pitch;auto*src=(const unsigned char*)raw.data()+offset+y*a*4;
   for(unsigned x=0;x<a;x++){dst[x*4]=src[x*4+2];dst[x*4+1]=src[x*4+1];dst[x*4+2]=src[x*4];dst[x*4+3]=src[x*4+3];}
  }
  Gfx_UnlockTexture(replacement,0,i);offset+=a*b*4;a=std::max(1u,a/2);b=std::max(1u,b/2);
 }
 originals[texture]=texture->pSurface;
 if(uprez){std::string file=source->file;
  if(strip||file.find("tresh")==0||file.find("tre_w2")==0||file.find("tre_wl")==0||file.find("bsh_st1")==0||file.find("bsh_sh1")==0||file.find("tre_s1")==0)verifiedCutouts[texture]=texture->pSurface;
  if(strip)stripCutouts.insert(texture);
  if(strip||file.find("bsh_sh1")==0||file.find("tresh")==0){
   // Keep a small CPU alpha grid of the verified sheet for brush relief/strip extrusion.
   const int GW=64,GH=32;std::vector<unsigned char>agrid(GW*GH);
   const unsigned char*top=(const unsigned char*)raw.data()+20;
   for(int gy=0;gy<GH;gy++)for(int gx=0;gx<GW;gx++){
    unsigned sx=(unsigned)((gx+0.5)*w/GW),sy=(unsigned)((gy+0.5)*h/GH);
    agrid[gy*GW+gx]=top[(sy*w+sx)*4+3];
   }
   cutoutAlpha[texture]=std::move(agrid);
  }
 }
 Gfx_SetTextureReplacement(texture->pSurface,replacement); // original dimensions/UVs survive rollback
 Sys_Log("textures: source2x applied %s (%ux%u, %u mips%s)",source->file,w,h,levels,smoothed?", smooth outline":"");return true;
}

// Feature mask of the live verified stage row (StageGates.h); 0 when refused.
bool France1Textures_StageAllows(unsigned feature){return active&&feature&&(stageFeatures&feature)==feature;}

// A verified full-canvas forest-strip / hedge-row cutout on a generic-strip stage.
bool France1Textures_IsStripCutout(Texture*t){return France1Textures_IsVerifiedCutout(t)&&stripCutouts.count(t)!=0;}

bool France1Textures_IsVerifiedCutout(Texture*t){auto i=verifiedCutouts.find(t);return active&&uprez&&i!=verifiedCutouts.end()&&t&&t->pSurface==i->second;}

// 64x32 alpha grid of a verified bsh_sh1/tresh sheet, sampled from the same
// hash-verified RGBA the GPU upload used. False when not a cached cutout sheet.
bool France1Textures_CutoutAlpha(Texture*t,const unsigned char**alpha,int*aw,int*ah){
 auto i=cutoutAlpha.find(t);if(i==cutoutAlpha.end())return false;
 *alpha=i->second.data();*aw=64;*ah=32;return true;
}
