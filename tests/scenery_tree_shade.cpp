// Converted trees take the original card's lighting (video.tree_match_lighting): card colour sampled
// over the card in UV space, and the crown shading baked per vertex.
#include "SceneryTreeShade.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
using namespace SceneryTreeShade;
static int Channel(uint32_t c,int shift){return int((c>>shift)&0xff);}
static bool Near(uint32_t a,uint32_t b,int tolerance=1){
 for(int s=0;s<32;s+=8)if(std::abs(Channel(a,s)-Channel(b,s))>tolerance)return false;return true;}
int main(){
 // A quad card as the stage billboards have it: 4 corners, 2 triangles, u right, v down.
 const float uv[4][2]={{0,1},{1,1},{1,0},{0,0}};
 const unsigned short tri[6]={0,1,2,0,2,3};
 const uint32_t diffuse[4]={0xff000000,0xff0000f0,0xfff000f0,0xfff00000};
 Sample s;
 // Corners return their own colour, the centre the average of the diagonal it sits on.
 CHECK(Locate(uv,4,tri,2,0,1,s)&&Blend(diffuse,s)==diffuse[0]);
 CHECK(Locate(uv,4,tri,2,1,0,s)&&Blend(diffuse,s)==diffuse[2]);
 CHECK(Locate(uv,4,tri,2,.5f,.5f,s)&&Near(Blend(diffuse,s),0xff780078));
 // Bottom edge middle: halfway between the bottom corners, on the first triangle.
 CHECK(Locate(uv,4,tri,2,.5f,1,s)&&Near(Blend(diffuse,s),0xff000078));
 // Inside the second triangle (upper left): weights from corners 0,2,3 only.
 CHECK(Locate(uv,4,tri,2,.1f,.2f,s)&&s.index[0]==0&&s.index[1]==2&&s.index[2]==3);
 {float sum=s.weight[0]+s.weight[1]+s.weight[2];CHECK(sum>.999f&&sum<1.001f);}
 // Past an edge: clamped to that edge, never extrapolated past the card's colours.
 CHECK(Locate(uv,4,tri,2,1.3f,.5f,s));for(float w:s.weight)CHECK(w>=0&&w<=1);
 CHECK(Near(Blend(diffuse,s),0xff7800f0));
 CHECK(Locate(uv,4,tri,2,-5,-5,s)&&Near(Blend(diffuse,s),diffuse[3]));
 // Unusable input: degenerate triangles, bad indices, NaN.
 const float flat[3][2]={{0,0},{1,1},{2,2}};const unsigned short one[3]={0,1,2},bad[3]={0,1,7};
 CHECK(!Locate(flat,3,one,1,.5f,.5f,s));CHECK(!Locate(uv,4,bad,1,.5f,.5f,s));CHECK(!Locate(uv,4,tri,2,NAN,.5f,s));
 // Average fallback per channel; Scale keeps alpha.
 CHECK(Average(diffuse,4)==0xff780078);CHECK(Average(nullptr,0)==0xffffffff);
 CHECK(Scale(0x80ffffff,.5f)==0x80808080);CHECK(Scale(0xff102030,1)==0xff102030);CHECK(Scale(0xff102030,2)==0xff204060);
 CHECK(Scale(0xff808080,3)==0xffffffff);CHECK(Scale(0xff102030,-1)==0xff000000);CHECK(Scale(0xff102030,NAN)==0xff102030);
 // Crown shading: a cone (wide skirt, narrow top) plus its trunk axis.
 float pts[][3]={{0,0,0},{-1,.2f,0},{1,.2f,0},{0,.2f,1},{0,.2f,-1},{-.2f,.9f,0},{.2f,.9f,0},{0,1,0},{0,.5f,0}};
 Crown c=Measure(&pts[0][0],sizeof pts/sizeof pts[0],3);CHECK(c.valid&&c.bottom==0&&c.top==1);
 float base=Occlusion(c,0,0,0),top=Occlusion(c,0,1,0),skirt=Occlusion(c,1,.2f,0),inner=Occlusion(c,0,.2f,0),tip=Occlusion(c,.2f,.9f,0);
 CHECK(base>=kLowShade*kInnerShade-1e-5f&&base<=kLowShade*kInnerShade+1e-5f); // lowest and on the axis: darkest
 CHECK(skirt>inner);                    // same height: silhouette brighter than the inside
 CHECK(std::fabs(tip-(kLowShade+(1-kLowShade)*.9f))<1e-4f); // narrow top's outer vertex is on its own silhouette: no inner shade
 CHECK(top>inner&&top>skirt);           // higher is brighter
 CHECK(Occlusion(c,.5f,.2f,0)>inner&&Occlusion(c,.5f,.2f,0)<skirt); // monotonic outward
 for(auto &p:pts){float o=Occlusion(c,p[0],p[1],p[2]);CHECK(o>=kLowShade*kInnerShade-1e-5f&&o<=1);}
 // Mean shade: between the extremes, and 1 for a degenerate crown.
 {float m=MeanOcclusion(c,&pts[0][0],sizeof pts/sizeof pts[0],3);float lo=1,hi=0;for(auto &p:pts){float o=Occlusion(c,p[0],p[1],p[2]);lo=std::fmin(lo,o);hi=std::fmax(hi,o);}
  CHECK(m>lo&&m<hi);}
 // Degenerate trees leave colours alone.
 float line[2][3]={{0,1,0},{1,1,0}};Crown d=Measure(&line[0][0],2,3);CHECK(!d.valid&&Occlusion(d,0,1,0)==1&&MeanOcclusion(d,&line[0][0],2,3)==1);
 float nan[1][3]={{NAN,0,0}};CHECK(!Measure(&nan[0][0],1,3).valid);
 puts("scenery tree shade: card colour sampling and crown shading pass");return 0;
}
