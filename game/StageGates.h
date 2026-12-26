#ifndef OPENCMR2_STAGE_GATES_H
#define OPENCMR2_STAGE_GATES_H
// Per-stage exact-source gates for load-time visual mods. One row per stage:
// the original archive member hashes a mod accepts, and (for curved roads) the
// reviewed generated output each original render model maps to. A stage that
// has no row, or whose live members differ, keeps its original data.
// Hashes are pinned in source, never taken from a prepared pack's manifest.
#include <cstring>
#include <cctype>
namespace StageGates {

// The live id can be a bare code ("swe01") or the stage path the attract demo
// passes (".\\Game\\Tracks\\SWEDEN\\SWE01"); only the last component counts.
// Texture rows only: curved-road contact keeps the exact id, so demo replays
// keep their original contact.
inline const char*StageLeaf(const char*s){
 if(!s)return s;const char*leaf=s;for(const char*p=s;*p;p++)if(*p=='\\'||*p=='/')leaf=p+1;return leaf;
}
inline bool SameStage(const char*a,const char*b){
 if(!a||!b)return false;
 for(;*a&&*b;a++,b++)if(std::tolower((unsigned char)*a)!=std::tolower((unsigned char)*b))return false;
 return !*a&&!*b;
}

// Curved roads. A variant is one original temp.c3d (hi/lo detail archives
// differ); renderFile is the prepared render model in the road pack.
struct RoadVariant{const char*c3d;const char*renderFile;const char*renderHash;};
struct RoadStage{
 const char*stage;
 // paired: the prepared contact (HPC) replaces the original and the exact
 // research edge test is enabled. Otherwise visual-only: original contact,
 // FIN barriers, route and physics are kept and only the render model changes.
 bool paired;
 const char*hpc,*fin,*srf;            // original <stage>.hpc, <stage>fin.dat, <stage>.srf
 const char*contactFile,*contactHash; // paired only
 int variantCount;RoadVariant variants[2];
};
inline const RoadStage roadStages[]={
 {"fin01",false,
  "caf5e507b037c67d1c62819256c63dcb355733979240c959b4487803fc02c2a0",
  "0f1efdc2d7ad5e7fe9ddeefed0c6fdba5cf4b6086fcda452a675837edfc2761d",
  "799256fe97aac42b5b7a197fd3b03af4cf4065e4141ba05ad91eb1cbfb572adb",
  nullptr,nullptr,2,{
  {"ecfd29aac42deb799d798fa8ce2a5db840147f77a3d49c80276f93d0e8a3157b","hi-curved.c3d","e922df379b293a31f5f96de4ee9d58b6c854b485e6a776d50d3181a4fb4be94d"},
  {"b613c03d3c3cd7e0e6cf14c99be09e9ace96863af520e350f0cf215176a89c35","lo-curved.c3d","2f932e4b3a6e94b4490c2afab111b809bd5ba402edca20915b17a211efacd001"}}},
 {"fra01",true,
  "2d262119d5b768b2517dc7c2b7f66968bfe1a5becf0964e9ed2691316040fa3e",
  "5e99cc9e3f9eced8ee6f27de89cd79db0eeae0b30ca01463b06ebf9f0fbf4532",
  "d087dd073fc11f11f35886cc2d436d0228ae834c1678a9f5e0c6363ca0b80565",
  "curved.hpc","5b051ddd0cc7749e1ef70f7e8da902ade7fbe039ee82cf8edc877ad09f6d5a18",1,{
  {"a78fbf25efcecb20a0cd7360c2bfc28e24ba040a028f6225a0d1f690f9eed8d0","curved.c3d","b694283293c0f9bbfbfcd1dbeaf3fba974dd23d632fc5d2d7dbf7e39a0c617a7"},
  {nullptr,nullptr,nullptr}}},
};
inline const RoadStage*FindRoadStage(const char*stage){
 for(auto&row:roadStages)if(SameStage(stage,row.stage))return &row;
 return nullptr;
}
inline const RoadVariant*FindRoadVariant(const RoadStage*row,const char*c3dHash){
 if(!row||!c3dHash)return nullptr;
 for(int i=0;i<row->variantCount;i++)if(!strcmp(row->variants[i].c3d,c3dHash))return &row->variants[i];
 return nullptr;
}

// Load-time scenery features a stage row may enable. A feature runs only on a
// stage whose row lists it AND whose live temp.c3d matches one of the row's
// hashes; everything else keeps the original draw.
enum Feature:unsigned{
 kTextures=1u<<0,    // exact-source texture filtering (france1 / uprez sources)
 kFixedStrips=1u<<1, // hashed fixed-part strip relief (FixedStripSources.inc), uprez only
 kStripHedge=1u<<2,  // tresh strip hedge body (video.strip_hedge), uprez only
 kTreeRows=1u<<3,    // reconstructed tree rows (video.tree_rows), uprez only
 kBrushWalls=1u<<4,  // gre01 brush-wall relief/volume (Gre01BrushSources.inc), uprez only
 kGenericStrips=1u<<5, // strip cutouts (StripCutoutSources.inc) + StripVolume body (video.generic_strips), uprez only
};
// Exact-source ground texture filtering (France1Textures). uprezOnly rows are
// accepted only with video.texture_uprez; fra01 is also the plain france1 mode.
// features: what the row enables with uprez; without uprez only kTextures.
struct TextureStage{const char*stage;bool uprezOnly;const char*c3d[2];unsigned features;};
inline const TextureStage textureStages[]={
 {"fra01",false,{"a78fbf25efcecb20a0cd7360c2bfc28e24ba040a028f6225a0d1f690f9eed8d0","f5331c231abc299df2b2a42c9b0c2bb8e69ac79526a5c21f5550ed7311157c36"},kTextures|kGenericStrips},
 {"fin01",true,{"ecfd29aac42deb799d798fa8ce2a5db840147f77a3d49c80276f93d0e8a3157b","b613c03d3c3cd7e0e6cf14c99be09e9ace96863af520e350f0cf215176a89c35"},kTextures|kFixedStrips|kStripHedge|kTreeRows},
 // gre01: the 38 hashed brush walls keep their own path (video.brush_volume); every other
 // bsh_sh1/tre_s1 strip there (about 700 parts) gets the generic body (video.generic_strips).
 {"gre01",true,{"f07641014a56442aae606f6148d5f9575005e1fd460c562ef751f79db42e2aed","5d07fa23a2454bbe950233d61b4378144a47dc247c3e6f659f52b91a113e19c5"},kTextures|kFixedStrips|kBrushWalls|kGenericStrips},
#include "StageGenericRows.inc"
};
inline const TextureStage*FindTextureStage(const char*stage,bool uprez){
 for(auto&row:textureStages)if(SameStage(StageLeaf(stage),row.stage)&&(uprez||!row.uprezOnly))return &row;
 return nullptr;
}
inline bool TextureStageKnown(const char*stage,bool uprez){return FindTextureStage(stage,uprez)!=nullptr;}
inline bool TextureSourceAccepted(const char*stage,bool uprez,const char*c3dHash){
 const TextureStage*row=FindTextureStage(stage,uprez);if(!row||!c3dHash)return false;
 for(const char*h:row->c3d)if(h&&!strcmp(h,c3dHash))return true;
 return false;
}
// Feature mask for the live stage: 0 unless the row exists for this mode and the
// live temp.c3d hash is one of its recorded sources.
inline unsigned StageFeatures(const char*stage,bool uprez,const char*c3dHash){
 if(!TextureSourceAccepted(stage,uprez,c3dHash))return 0;
 unsigned f=FindTextureStage(stage,uprez)->features;
 return uprez?f:(f&kTextures);
}
}
#endif
