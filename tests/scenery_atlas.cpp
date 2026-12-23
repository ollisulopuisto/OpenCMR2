// Multi-tree atlas placement parsing and billboard UV-rectangle matching (game/SceneryAtlas.h).
#include "SceneryAtlas.h"
#include <cstdio>
#include <limits>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line%d: %s\n",__LINE__,#x);return 1;}}while(0)
using namespace SceneryAtlas;
int main(){
 Placement p;
 CHECK(Parse("256,256,0,0,128,256,8,4,120,256",p));
 CHECK(p.width==256&&p.height==256&&p.canvas.u1==.5f&&p.box.u0==8/256.f&&p.box.v0==4/256.f&&p.box.v1==1);
 for(const char *bad:{"","256,256,0,0,128,256","256,256,0,0,128,256,8,4,120,256,1","256,256,0,0,128,256,8,4,120,257",
                      "256,256,128,0,128,256,8,4,120,256","0,256,0,0,1,1,0,0,1,1","256,256,-1,0,128,256,8,4,120,256",
                      "256,256,0,0,128,256,8,4,120,256x","256;256,0,0,128,256,8,4,120,256","9999,1,0,0,1,1,0,0,1,1"})
  CHECK(!Parse(bad,p));
 float u,v;Parse("256,256,128,0,256,256,136,0,250,256",p);Canvas(p,.5f,1,u,v);CHECK(u==.75f&&v==1);
 Parse("256,256,0,0,256,256,0,0,256,256",p);Canvas(p,.3f,.7f,u,v);CHECK(u==.3f&&v==.7f); // full canvas: identity
 // Two trees side by side, as tre_3ab / tre_40.
 Rect two[2]={{8/256.f,4/256.f,120/256.f,1},{136/256.f,0,250/256.f,1}};
 CHECK(Select({0,0,.5f,1},two,2)==0);CHECK(Select({.5f,0,1,1},two,2)==1);
 CHECK(Select({0,.001f,.5f,1},two,2)==0);                        // authored v inset
 CHECK(Select({.02f,0,.52f,1},two,2)==0);                        // near miss: shifted, still one tree
 CHECK(Select({.06f,0,.5f,1},two,2)==0);                         // crops a sliver of the tree: still the tree
 CHECK(Select({0,0,1,1},two,2)==-1);                             // full canvas shows both: original card
 CHECK(Select({.25f,0,.75f,1},two,2)==-1);                       // half of each: original card
 CHECK(Select({0,0,.3f,1},two,2)==-1);                           // too little of the tree
 CHECK(Select({0,0,.5f,.5f},two,2)==-1);                         // top half only
 CHECK(Select({.4f,0,.75f,1},two,2)==-1);                        // most of tree 1 but a third of tree 0
 CHECK(Select({0,0,0,0},two,2)==-1);
 float nan=std::numeric_limits<float>::quiet_NaN();CHECK(Select({nan,0,.5f,1},two,2)==-1);
 // Four bushes in quadrants (bsh_405), authored rectangles from the Kenya stages.
 Rect four[4]={{0,.043f,.52f,.49f},{.53f,.043f,.99f,.49f},{0,.53f,.49f,1},{.51f,.51f,1,1}};
 CHECK(Select({0,.039f,.529f,.494f},four,4)==0);CHECK(Select({.526f,.039f,1,.494f},four,4)==1);
 CHECK(Select({0,.526f,.502f,1},four,4)==2);CHECK(Select({.498f,.506f,1,1},four,4)==3);
 CHECK(Select({0,0,1,.5f},four,4)==-1);
 // A single tree with a placement: a crop that trims only empty texels selects it, one that cuts it does not.
 Rect one[1]={{30/256.f,0,226/256.f,1}};
 CHECK(Select({.067f,0,.933f,1},one,1)==0);CHECK(Select({0,0,1,1},one,1)==0);CHECK(Select({.3f,0,.7f,1},one,1)==-1);
 // SelectAll: the whole card draws every tree on it; a cut tree or nothing at all still keeps the original card.
 int picked[4]={-1,-1,-1,-1};
 CHECK(SelectAll({0,0,.5f,1},two,2,picked,4)==1&&picked[0]==0);
 CHECK(SelectAll({0,0,1,1},two,2,picked,4)==2&&picked[0]==0&&picked[1]==1);
 CHECK(SelectAll({0,0,1,1},two,2,picked,1)==0);                  // more trees than the caller can draw
 CHECK(SelectAll({.25f,0,.75f,1},two,2,picked,4)==0);CHECK(SelectAll({.3f,0,1,1},two,2,picked,4)==0);
 CHECK(SelectAll({0,0,0,0},two,2,picked,4)==0);CHECK(SelectAll({nan,0,1,1},two,2,picked,4)==0);
 CHECK(SelectAll({0,0,1,1},four,4,picked,4)==4&&picked[3]==3);CHECK(SelectAll({0,0,1,.5f},four,4,picked,4)==2&&picked[1]==1);
 Rect stacked[2]={{0,0,1,.5f},{0,.5f,1,1}};                      // bsh_02: two bushes one above the other
 CHECK(SelectAll({0,0,1,1},stacked,2,picked,4)==2);CHECK(SelectAll({0,0,1,.5f},stacked,2,picked,4)==1&&picked[0]==0);
 CHECK(Inside(two[0],{0,0,1,1})==1&&Inside(two[0],{.5f,0,1,1})==0);
 puts("atlas placement parse, canvas mapping and billboard selection (exact, near-miss, ambiguous, cropped, invalid, whole card): pass");
}
