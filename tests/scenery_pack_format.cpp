#include "SceneryPackFormat.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace SceneryFormat;
int main(int argc,char **argv){
    assert(SafePath("trees/a/tree.obj"));for(auto p:{"../secret","/root","C:/x","a/../b","a\\b","a//b","a/"})assert(!SafePath(p));
    assert(Step(25)==65536);assert(Step(50)==32768);assert(Step(0)==0);
    uint64_t clock=0;for(int i=0;i<5;i++){assert(Frame(clock,5,12,0)==0);clock+=65536;}
    assert(Frame(clock,5,12,0)==1);for(int pass=0;pass<100;pass++)assert(Frame(clock,5,12,0)==1);
    clock=0;assert(Frame(clock,5,12,0)==0);assert(Frame(65536ull*60,5,12,0)==0);
    assert(Frame(65536ull*5,5,12,3)==4);
    uint64_t at25=0,at50=0;for(int i=0;i<25;i++)at25+=Step(25);for(int i=0;i<50;i++)at50+=Step(50);
    assert(at25==at50&&Frame(at25,5,12,0)==Frame(at50,5,12,0));
    Entry e;if(!ParseEntry("tree-row\tfinhit.bfl\ttresh1ba.dds\trows/a/row.obj\t\t1",e))return 2;assert(ParseEntry("tree\tfrahit.bfl\ttre_md1.dds\ttrees/a/tree.obj\t\t1",e));
    assert(e.source=="tre_md1");assert(!ParseEntry("tree\tfrahit.bfl\ttre.dds\t../x\t\t1",e));
    assert(!ParseEntry("spectator\tfrahit.bfl\ts.dds\tx.tga\tx.tga\t0",e));
    // Raised-arm cheer frame: optional "|path" after the frames; one at most, safe path, never part of the cycle.
    if(!ParseEntry("spectator\tfrahit.bfl\ts.dds\tx.tga\tx.tga,y.tga|r.tga\t6",e)||e.frames.size()!=2||e.raised!="r.tga")return 9;
    if(!ParseEntry("spectator\tfrahit.bfl\ts.dds\tx.tga\tx.tga,y.tga\t6",e)||!e.raised.empty())return 10;
    if(ParseEntry("spectator\tfrahit.bfl\ts.dds\tx.tga\tx.tga|\t6",e))return 11;
    if(ParseEntry("spectator\tfrahit.bfl\ts.dds\tx.tga\tx.tga|a.tga|b.tga\t6",e))return 12;
    if(ParseEntry("spectator\tfrahit.bfl\ts.dds\tx.tga\tx.tga|../r.tga\t6",e))return 13;
    if(ParseEntry("spectator\tfrahit.bfl\ts.dds\tx.tga\t|r.tga\t6",e))return 14;
    // Placed trees: tree-atlas rows need a valid placement; a tree row may carry one. Not assert() (NDEBUG in CI).
    if(!ParseEntry("tree-atlas\titahit.bfl\ttre_3ab.dds\ttrees/i/t0/tree.obj\t256,256,0,0,128,256,8,4,120,256\t1",e)||!e.placed||e.kind!="tree-atlas"||e.placement.canvas.u1!=.5f)return 3;
    if(ParseEntry("tree-atlas\titahit.bfl\ttre_3ab.dds\ttrees/i/t0/tree.obj\t\t1",e))return 4;
    if(ParseEntry("tree-atlas\titahit.bfl\ttre_3ab.dds\ttrees/i/t0/tree.obj\t256,256,0,0,128,256\t1",e))return 5;
    if(!ParseEntry("tree\tfrahit.bfl\ttre_md1.dds\ttrees/a/tree.obj\t256,256,0,0,256,256,30,0,226,256\t1",e)||!e.placed)return 6;
    if(!ParseEntry("tree\tfrahit.bfl\ttre_md1.dds\ttrees/a/tree.obj\t\t1",e)||e.placed)return 7;
    if(ParseEntry("tree\tfrahit.bfl\ttre_md1.dds\ttrees/a/tree.obj\tbogus\t1",e))return 8;
    std::vector<Group> groups;
    std::string obj="v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nvn 0 0 1\nusemtl crown\nf 1/1/1 2/2/1 3/3/1\n";
    assert(ParseOBJ(obj,groups));assert(groups[0].vertices.size()==3);assert(groups[0].vertices[0].v==1);
    assert(!ParseOBJ(obj+"f 100/1/1 2/2/1 3/3/1\n",groups));
    assert(!ParseOBJ(obj+"f 1/1/1 2/2/1 3/3/1 1/1/1\n",groups));
    // Not assert(): CI builds RelWithDebInfo (NDEBUG), which would skip the call itself.
    if(argc>1){std::ifstream in(argv[1]);std::string text((std::istreambuf_iterator<char>(in)),{});
        if(!ParseOBJ(text,groups)){std::cerr<<"ParseOBJ rejected "<<argv[1]<<"\n";return 1;}
        size_t count=0;for(auto &g:groups){count+=g.vertices.size();std::cout<<"material "<<g.material<<"\n";}std::cout<<groups.size()<<" groups, "<<count/3<<" triangles\n";}
}
