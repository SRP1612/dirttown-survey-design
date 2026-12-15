#include "../src/profile.h"
#include <cassert>
#include <cstdio>
int main() {
    stake::Feature f; f.pts = {{0,0,10,1,11},{3,4,11,2,12},{3,14,9,3,13}};
    auto original=[](float,float,float* y){*y=12; return true;};
    auto current=[](float,float,float* y){*y=10; return true;};
    auto p=profile::Build(f,original,current,2);
    assert(p.sticks.size()==3 && p.sticks[1].chain==5 && p.sticks[2].chain==15);
    assert(p.grades.size()==2 && p.grades[0]==20 && p.grades[1]==-20);
    assert(p.samples.front().hasOriginal && p.samples.front().hasCurrent && p.samples.front().CutFill()==0);
    assert(profile::ChainAt(150,100,200,15)==7.5 && profile::NearestStick(p,6)==1);
    assert(profile::NearestStick(profile::Road{},0)==size_t(-1));
    stake::Feature edge; edge.pts = {{0,0,2,1,1},{0,0,3,2,2},{3,4,4,3,3}};
    auto e=profile::Build(edge, {}, {}, 0);
    assert(e.sticks.size()==3 && e.grades[0]==0 && e.sticks.back().chain==5);
    assert(!e.samples[0].hasCurrent && !e.samples[0].hasOriginal);
    f.pad=true; assert(profile::Build(f,original,current).samples.empty());
    puts("profile tests passed");
}
