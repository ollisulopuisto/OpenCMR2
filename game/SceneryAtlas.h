#ifndef OPENCMR2_SCENERY_ATLAS_H
#define OPENCMR2_SCENERY_ATLAS_H
// Multi-tree atlas cards: one texture holds two to four trees, and each stage billboard shows one of them through a
// sub-rectangle of UVs. The converter (tools/scenery-patch/convert.py, split_atlas) turns every tree into its own
// converted tree and records a placement per tree: the atlas size, where the tree's canvas sits in the atlas and its
// alpha box. Select matches a billboard's UV rectangle to the one tree it shows; Canvas maps a converted tree's
// canvas coordinates back to atlas UVs, so ScenerySourceFit places the tree exactly where the card drew it.
// Pure functions, no state: SceneryPack caches the choice per stage mesh.
#include <string>
#include <cstdlib>
#include <cmath>
namespace SceneryAtlas {
struct Rect { float u0=0,v0=0,u1=0,v1=0; };
struct Placement { int width=0,height=0; Rect canvas,box; };
// Mirrors convert.py ATLAS_SELECT / ATLAS_REJECT.
constexpr float kSelect=.8f,kReject=.2f;
// "W,H,cx0,cy0,cx1,cy1,bx0,by0,bx1,by1": integer atlas pixels, end exclusive. The box lies inside the atlas.
inline bool Parse(const std::string &text,Placement &out){
    long n[10];const char *p=text.c_str();
    for(int i=0;i<10;i++){
        char *end=nullptr;n[i]=std::strtol(p,&end,10);if(end==p||n[i]<0||n[i]>4096)return false;
        p=end;if(i<9){if(*p!=',')return false;++p;}
    }
    if(*p||n[0]<1||n[1]<1)return false;
    for(int k=2;k<10;k+=4)if(n[k]>=n[k+2]||n[k+1]>=n[k+3]||n[k+2]>n[0]||n[k+3]>n[1])return false;
    Placement r;r.width=(int)n[0];r.height=(int)n[1];
    float w=(float)n[0],h=(float)n[1];
    r.canvas={n[2]/w,n[3]/h,n[4]/w,n[5]/h};r.box={n[6]/w,n[7]/h,n[8]/w,n[9]/h};
    out=r;return true;
}
// Share of a tree's box area that lies inside a billboard's UV rectangle.
inline float Inside(const Rect &box,const Rect &card){
    float area=(box.u1-box.u0)*(box.v1-box.v0);if(!(area>0))return 0;
    float w=std::fmin(box.u1,card.u1)-std::fmax(box.u0,card.u0),h=std::fmin(box.v1,card.v1)-std::fmax(box.v0,card.v0);
    return w>0&&h>0?w*h/area:0;
}
// The tree a billboard shows: the only one whose box lies at least kSelect inside the billboard's rectangle, with
// no other tree more than kReject inside. -1 when the rectangle shows no tree, two trees, or is not finite: the
// billboard keeps its original card.
inline int Select(const Rect &card,const Rect *boxes,int count){
    if(!std::isfinite(card.u0)||!std::isfinite(card.v0)||!std::isfinite(card.u1)||!std::isfinite(card.v1))return -1;
    int picked=-1;
    for(int i=0;i<count;i++){float s=Inside(boxes[i],card);
        if(s>=kSelect){if(picked>=0)return -1;picked=i;}
    }
    if(picked<0)return -1;
    for(int i=0;i<count;i++)if(i!=picked&&Inside(boxes[i],card)>kReject)return -1;
    return picked;
}
// Every tree a billboard shows whole: each tree whose box lies at least kSelect inside the rectangle, as long as no
// other tree lies more than kReject inside (a cut tree keeps the original card). One tree for the usual billboard,
// all of them for a billboard that shows the whole card (Challenge bsh_02): they are drawn laid out as on the card.
// Returns how many were written to out (at most maxOut; more trees than that keeps the original card), 0 for none.
inline int SelectAll(const Rect &card,const Rect *boxes,int count,int *out,int maxOut){
    if(!std::isfinite(card.u0)||!std::isfinite(card.v0)||!std::isfinite(card.u1)||!std::isfinite(card.v1))return 0;
    int picked=0;
    for(int i=0;i<count;i++){float s=Inside(boxes[i],card);
        if(s>=kSelect){if(picked>=maxOut)return 0;out[picked++]=i;}
        else if(s>kReject)return 0;
    }
    return picked;
}
// Converted-tree canvas coordinates (u, v in 0..1 of the tree's own canvas) to atlas UVs.
inline void Canvas(const Placement &p,float u,float v,float &atlasU,float &atlasV){
    atlasU=p.canvas.u0+u*(p.canvas.u1-p.canvas.u0);atlasV=p.canvas.v0+v*(p.canvas.v1-p.canvas.v0);
}
}
#endif
