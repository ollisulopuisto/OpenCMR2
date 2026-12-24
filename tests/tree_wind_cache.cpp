// The tree sway that the vertex shader is given (MakeWindFrame, and ApplyWind for the shader's part; tree_wind_render compares the
// shader itself) must be the same as the formulas it was first written with: Offset() for the lean and RustleUV() below.
#include "SceneryMotion.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>
static int failures;
static void Check(bool ok,const char *what){if(!ok){printf("FAIL: %s\n",what);failures++;}}
static float rnd(){return rand()/(float)RAND_MAX;}
static void RustleUV(float u,float v,float weightY,uint64_t ticks,uint32_t phase,float strength,float *du,float *dv){
 *du=0;*dv=0;
 if(!std::isfinite(u)||!std::isfinite(v)||!std::isfinite(weightY)||!std::isfinite(strength)||strength<=0)return;
 float crown=(weightY-.35f)/.3f;if(crown<=0)return;if(crown>1.f)crown=1.f;
 float edge=std::fmin(std::fmin(u,1.f-u),std::fmin(v,1.f-v))/.06f;if(edge<=0)return;if(edge>1.f)edge=1.f;
 float time=float((ticks%(65536ull*25*3600))/65536.0/25.0),p=(phase%6283)*.001f;
 float gust=.35f+.65f*(.5f+.5f*std::sin(time*.45f+p)*std::sin(time*.19f+p*.6f+1.f));
 float amp=.008f*strength*gust*crown*edge;
 *du=amp*(.6f*std::sin(time*5.3f+u*37.f+v*23.f+p)+.4f*std::sin(time*8.9f-u*53.f+v*41.f+p*1.3f));
 *dv=amp*(.6f*std::sin(time*4.7f+u*29.f-v*43.f+p*.7f)+.4f*std::sin(time*7.7f+u*47.f+v*31.f+p*1.9f));
}
int main(void){
    using namespace SceneryMotion;
    float worstX=0,worstUV=0,mostUV=0;
    for(int n=0;n<200000;n++){
        float bottom=rnd()*5-2,height=.5f+rnd()*30,y=bottom+(rnd()*1.4f-.2f)*height,u=rnd()*1.2f-.1f,v=rnd()*1.2f-.1f;
        uint64_t ticks=(uint64_t)(rnd()*200000.f)*65536ull/7;uint32_t phase=(uint32_t)rand()*2654435761u;float strength=n%7==0?0.f:rnd()*2;
        float du0,dv0;RustleUV(u,v,(y-bottom)/height,ticks,phase,strength,&du0,&dv0);
        float dx0=Offset(y,bottom,height,ticks,phase,true),x=0,un=u,vn=v;
        ApplyWind(MakeWindFrame(height,ticks,phase,strength,1),bottom,height,&x,y,&un,&vn);
        worstX=std::fmax(worstX,std::fabs(x-dx0)/(height*.045f));worstUV=std::fmax(worstUV,std::fmax(std::fabs(un-u-du0),std::fabs(vn-v-dv0)));
        mostUV=std::fmax(mostUV,std::fmax(std::fabs(un-u),std::fabs(vn-v))/std::fmax(strength,1e-6f));
        if(!std::isfinite(x)||!std::isfinite(un)||!std::isfinite(vn)){Check(false,"finite");break;}
    }
    printf("worst x error %.3g of crown sway, worst uv error %.3g; largest rustle at strength 1 %.4f\n",worstX,worstUV,mostUV);
    Check(worstX<=1e-4f,"the lean is Offset()");
    Check(worstUV<=3e-5f,"the rustle is RustleUV()");
    Check(mostUV>.006f&&mostUV<=.0081f,"the rustle is bounded by 0.8 percent of the texture");
    for(unsigned t=0;t<20000;t+=17)for(float u=0;u<=1;u+=.05f){
        const WindFrame f=MakeWindFrame(10,t*65536ull,99,1,1);
        float x=0,a=u,b=.6f;ApplyWind(f,0,10,&x,2,&a,&b);
        if(a!=u||b!=.6f){Check(false,"the trunk's texture does not move");break;}
        x=0;ApplyWind(f,0,10,&x,0,&a,&b);
        if(x!=0){Check(false,"the base does not move");break;}
    }
    const WindFrame f=MakeWindFrame(10,5*65536ull,1,1,1),calm=MakeWindFrame(10,5*65536ull,1,0,1);
    float x=0,u=0,v=.5f;ApplyWind(f,0,10,&x,9,&u,&v);Check(u==0&&v==.5f&&x!=0,"the texture's edge does not move");
    u=v=.5f;ApplyWind(calm,0,10,&x,9,&u,&v);Check(u==.5f&&v==.5f,"strength 0: no rustle");
    x=0;ApplyWind(f,0,0,&x,9,&u,&v);Check(x==0&&u==.5f&&v==.5f,"no height: still");
    puts(failures?"FAILED":"ok");return failures?1:0;
}
