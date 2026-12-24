// Per-stage exact-source gate tables (game/StageGates.h). Pure lookups, no game
// data: pins the stages accepted before the tables existed and that unknown,
// mixed-case or empty stage ids stay refused.
#include "StageGates.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(){
 // Curved roads: fin01 visual-only (no contact file), fra01 paired render+contact.
 const StageGates::RoadStage*fin=StageGates::FindRoadStage("fin01");
 CHECK(fin&&!fin->paired&&fin->variantCount==2);
 CHECK(!strcmp(fin->hpc,"caf5e507b037c67d1c62819256c63dcb355733979240c959b4487803fc02c2a0"));
 CHECK(!strcmp(fin->fin,"0f1efdc2d7ad5e7fe9ddeefed0c6fdba5cf4b6086fcda452a675837edfc2761d"));
 CHECK(!strcmp(fin->srf,"799256fe97aac42b5b7a197fd3b03af4cf4065e4141ba05ad91eb1cbfb572adb"));
 const StageGates::RoadVariant*hi=StageGates::FindRoadVariant(fin,"ecfd29aac42deb799d798fa8ce2a5db840147f77a3d49c80276f93d0e8a3157b");
 const StageGates::RoadVariant*lo=StageGates::FindRoadVariant(fin,"b613c03d3c3cd7e0e6cf14c99be09e9ace96863af520e350f0cf215176a89c35");
 CHECK(hi&&!strcmp(hi->renderFile,"hi-curved.c3d")&&!strcmp(hi->renderHash,"e922df379b293a31f5f96de4ee9d58b6c854b485e6a776d50d3181a4fb4be94d"));
 CHECK(lo&&!strcmp(lo->renderFile,"lo-curved.c3d")&&!strcmp(lo->renderHash,"2f932e4b3a6e94b4490c2afab111b809bd5ba402edca20915b17a211efacd001"));
 CHECK(!fin->contactFile&&!fin->contactHash);
 CHECK(!StageGates::FindRoadVariant(fin,"a78fbf25efcecb20a0cd7360c2bfc28e24ba040a028f6225a0d1f690f9eed8d0"));
 const StageGates::RoadStage*fra=StageGates::FindRoadStage("FRA01");
 CHECK(fra&&fra->paired&&fra->variantCount==1);
 const StageGates::RoadVariant*ballon=StageGates::FindRoadVariant(fra,"a78fbf25efcecb20a0cd7360c2bfc28e24ba040a028f6225a0d1f690f9eed8d0");
 CHECK(ballon&&!strcmp(ballon->renderFile,"curved.c3d")&&!strcmp(ballon->renderHash,"b694283293c0f9bbfbfcd1dbeaf3fba974dd23d632fc5d2d7dbf7e39a0c617a7"));
 CHECK(!strcmp(fra->contactFile,"curved.hpc")&&!strcmp(fra->contactHash,"5b051ddd0cc7749e1ef70f7e8da902ade7fbe039ee82cf8edc877ad09f6d5a18"));
 CHECK(!strcmp(fra->hpc,"2d262119d5b768b2517dc7c2b7f66968bfe1a5becf0964e9ed2691316040fa3e"));
 CHECK(!StageGates::FindRoadVariant(fra,"f5331c231abc299df2b2a42c9b0c2bb8e69ac79526a5c21f5550ed7311157c36"));
 CHECK(!StageGates::FindRoadVariant(nullptr,"x"));
 for(const char*s:{"fin10","fra02","gre01","","fin0","fin011",(const char*)nullptr})CHECK(!StageGates::FindRoadStage(s));

 // Ground textures: fra01 in both modes, fin01/gre01 only with uprez.
 CHECK(StageGates::TextureSourceAccepted("fra01",false,"a78fbf25efcecb20a0cd7360c2bfc28e24ba040a028f6225a0d1f690f9eed8d0"));
 CHECK(StageGates::TextureSourceAccepted("fra01",true,"f5331c231abc299df2b2a42c9b0c2bb8e69ac79526a5c21f5550ed7311157c36"));
 CHECK(!StageGates::TextureSourceAccepted("fra01",false,"ecfd29aac42deb799d798fa8ce2a5db840147f77a3d49c80276f93d0e8a3157b"));
 CHECK(StageGates::TextureStageKnown("fra01",false)&&!StageGates::TextureStageKnown("fin01",false)&&!StageGates::TextureStageKnown("gre01",false));
 CHECK(StageGates::TextureStageKnown("fin01",true)&&StageGates::TextureStageKnown("GRE01",true));
 CHECK(StageGates::TextureSourceAccepted("fin01",true,"ecfd29aac42deb799d798fa8ce2a5db840147f77a3d49c80276f93d0e8a3157b"));
 CHECK(StageGates::TextureSourceAccepted("fin01",true,"b613c03d3c3cd7e0e6cf14c99be09e9ace96863af520e350f0cf215176a89c35"));
 CHECK(!StageGates::TextureSourceAccepted("fin01",false,"ecfd29aac42deb799d798fa8ce2a5db840147f77a3d49c80276f93d0e8a3157b"));
 CHECK(!StageGates::TextureSourceAccepted("fin01",true,"a78fbf25efcecb20a0cd7360c2bfc28e24ba040a028f6225a0d1f690f9eed8d0"));
 CHECK(StageGates::TextureSourceAccepted("gre01",true,"f07641014a56442aae606f6148d5f9575005e1fd460c562ef751f79db42e2aed"));
 CHECK(StageGates::TextureSourceAccepted("gre01",true,"5d07fa23a2454bbe950233d61b4378144a47dc247c3e6f659f52b91a113e19c5"));
 for(const char*s:{"fin1","swe99","",(const char*)nullptr}){CHECK(!StageGates::TextureStageKnown(s,true));CHECK(!StageGates::TextureSourceAccepted(s,true,"f07641014a56442aae606f6148d5f9575005e1fd460c562ef751f79db42e2aed"));}
 // Generic strip rows (StageGenericRows.inc): uprez only, nothing but kGenericStrips,
 // and only for their own recorded temp.c3d.
 // UK stages have a two-letter country code (uk01..uk11) and were missed by the first rollout.
 for(const char*s:{"fin10","swe01","aus05","ita01","ken03","jap11","cha08","fra02","gre11","uk01","uk11","UK07"}){
  CHECK(StageGates::TextureStageKnown(s,true)&&!StageGates::TextureStageKnown(s,false));
  const StageGates::TextureStage*row=StageGates::FindTextureStage(s,true);CHECK(row->features==StageGates::kGenericStrips&&row->c3d[0]);
  CHECK(StageGates::StageFeatures(s,true,row->c3d[0])==StageGates::kGenericStrips);
  CHECK(StageGates::StageFeatures(s,false,row->c3d[0])==0&&StageGates::StageFeatures(s,true,"f07641014a56442aae606f6148d5f9575005e1fd460c562ef751f79db42e2aed")==0);
 }
 // fin01 keeps only its own rows; fra01 uses the shared body, as nearly every stage does. gre01 keeps its reviewed brush walls and adds the
 // generic body for the strips those leave (SceneryPack.cpp gives the reviewed paths priority).
 CHECK(!(StageGates::FindTextureStage("fin01",true)->features&StageGates::kGenericStrips));
 CHECK((StageGates::FindTextureStage("fra01",true)->features&(StageGates::kGenericStrips|StageGates::kFixedStrips))==StageGates::kGenericStrips);
 {const auto*g=StageGates::FindTextureStage("gre01",true);CHECK((g->features&(StageGates::kBrushWalls|StageGates::kGenericStrips))==(StageGates::kBrushWalls|StageGates::kGenericStrips));
  CHECK(StageGates::StageFeatures("gre01",true,g->c3d[0])&StageGates::kGenericStrips);CHECK(!(StageGates::StageFeatures("gre01",false,g->c3d[0])&StageGates::kGenericStrips));}
 // The attract demo passes the stage path, not the bare code.
 CHECK(StageGates::TextureStageKnown(".\\Game\\Tracks\\SWEDEN\\SWE01",true)&&!StageGates::FindRoadStage("Game/Tracks/Finland/FIN01"));
 CHECK(!StageGates::TextureStageKnown(".\\Game\\Tracks\\SWEDEN\\",true)&&!StageGates::TextureStageKnown("SWE01\\x",true));
 int rows=0;for(auto&r:StageGates::textureStages){rows++;for(auto&o:StageGates::textureStages)CHECK(&r==&o||!StageGates::SameStage(r.stage,o.stage));}
 CHECK(rows>=91);   // 80 generic rows + 11 UK stages
 CHECK(!StageGates::TextureSourceAccepted("gre01",true,nullptr));
 // Per-stage feature masks (#424 table): what each recorded stage may enable.
 // No behaviour change: the masks are exactly the features that were wired to
 // fin01/fra01/gre01 before; unknown stages and foreign sources get nothing.
 using namespace StageGates;
 const char*fraHi="a78fbf25efcecb20a0cd7360c2bfc28e24ba040a028f6225a0d1f690f9eed8d0",*finHi="ecfd29aac42deb799d798fa8ce2a5db840147f77a3d49c80276f93d0e8a3157b",*greHi="f07641014a56442aae606f6148d5f9575005e1fd460c562ef751f79db42e2aed";
 CHECK(StageFeatures("fra01",false,fraHi)==kTextures);
 CHECK(StageFeatures("fra01",true,fraHi)==(kTextures|kGenericStrips));
 CHECK(StageFeatures("fin01",true,finHi)==(kTextures|kFixedStrips|kStripHedge|kTreeRows));
 CHECK(StageFeatures("FIN01",true,"b613c03d3c3cd7e0e6cf14c99be09e9ace96863af520e350f0cf215176a89c35")==(kTextures|kFixedStrips|kStripHedge|kTreeRows));
 CHECK(StageFeatures("gre01",true,greHi)==(kTextures|kFixedStrips|kBrushWalls|kGenericStrips));
 CHECK(StageFeatures("fin01",false,finHi)==0&&StageFeatures("gre01",false,greHi)==0);
 CHECK(StageFeatures("fin01",true,fraHi)==0&&StageFeatures("fin01",true,nullptr)==0);
 for(const char*s:{"fin10","swe01","",(const char*)nullptr})CHECK(StageFeatures(s,true,finHi)==0);
 // Every mask bit is distinct, so a later generic-strip row cannot alias an old feature.
 unsigned bits[]={kTextures,kFixedStrips,kStripHedge,kTreeRows,kBrushWalls,kGenericStrips};unsigned seen=0;
 for(unsigned b:bits){CHECK(b&&!(b&(b-1))&&!(seen&b));seen|=b;}
 puts("stage gates: fin01/fra01/gre01 rows pinned, unknown stages and sources refused");
 return 0;
}
