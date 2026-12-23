#include "SceneryMotion.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
// Distance falloff of the tree wind (rainy replay 14-22 fps): ampScale fades both sway and gust rustle, and the
// caller skips WindPart entirely beyond the radius (static draw path).
#define CHECK(x) do { if (!(x)) { std::printf("tree wind radius: line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
int main(){
    using namespace SceneryMotion;
    // Baseline: ampScale defaults to 1 -> identical displacement to before.
    WindVertex wv=MakeWindVertex(0.5f,0.5f,8.f,0.f,10.f);   // in the crown: only that rustles
    WindFrame f=MakeWindFrame(10.f,1234567,777,1.f);
    float x0,u0,v0,x1,u1,v1;
    ApplyWind(wv,f,&x0,&u0,&v0);
    CHECK(x0!=0.f&&u0!=0.f&&v0!=0.f);
    WindFrame g=f; g.ampScale=0.25f;
    ApplyWind(wv,g,&x1,&u1,&v1);
    CHECK(std::fabs(x1-x0*0.25f)<1e-6f);
    CHECK(std::fabs(u1-u0*0.25f)<1e-6f);
    CHECK(std::fabs(v1-v0*0.25f)<1e-6f);
    // Zero scale -> no displacement at all (matches the static draw path).
    g.ampScale=0.f; ApplyWind(wv,g,&x1,&u1,&v1);
    CHECK(x1==0.f&&u1==0.f&&v1==0.f);
    // The curve SceneryPack.cpp uses: full to 60% of the radius, linear to zero, no step at either end.
    CHECK(WindScale(0.f,150)==1.f&&WindScale(90.f,150)==1.f);
    CHECK(std::fabs(WindScale(120.f,150)-0.5f)<1e-5f);
    CHECK(WindScale(90.1f,150)>0.99f&&WindScale(149.9f,150)<0.01f&&WindScale(149.9f,150)>0.f);
    CHECK(WindScale(150.f,150)==0.f&&WindScale(200.f,150)==0.f);
    CHECK(WindScale(100000.f,0)==1.f);   // no limit
    std::printf("tree_wind_radius ok\n");
    return 0;
}
