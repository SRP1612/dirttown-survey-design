#include "../src/bake_sections.h"
#include "../src/road_strip.h"
#include <cstdio>
#define CHECK(x) do { if (!(x)) {printf("FAIL %d %s\n",__LINE__,#x);return 1;} } while (0)
int main() {
    auto road=[](int count, double step) {
        stake::Feature f;
        for (int i=0;i<count;++i) f.pts.push_back({step*i,0,10+.1*(i%2),i+1,uint32_t(i+1)});
        return bank::Make(align::Build(f,0,[](const auto&){return 10.;},5),0,20);
    };
    for (int n : {2,128,129,254,255}) {
        auto s=road(n,4);
        bake::Options options; options.cap=2048;
        auto native=bake::Bake(s,options);
        CHECK(native.ok && native.pts.size()==2*n);
        stake::Feature strip;
        std::string why;
        CHECK(road_strip::Build(s,6,&strip,&why));
        std::vector<bake::Pt> project;
        CHECK(road_strip::NativePairs(strip,.5,project,nullptr,1024));
        CHECK(project.size()==native.pts.size());
        if (n>128) {
            std::vector<bake::Pt> single;
            CHECK(!road_strip::NativePairs(strip,.5,single));
        }
        for (const auto* points : {&project,&native.pts}) {
            const size_t needed=n<=128 ? 1 : n<=254 ? 2 : 3;
            auto plan=bake_sections::Divide(s,6,*points,.5,{},8);
            if (!plan.error.empty()) puts(plan.error.c_str());
            CHECK(plan.error.empty() && plan.pads.size()==needed);
            CHECK(bake_sections::Divide(s,6,*points,.5,{},needed-1).pads.empty());
            std::vector<gap::Pt> used;
            double end=0;
            for (const auto& pad : plan.pads) {
                CHECK(pad.points.size()<=256 && pad.tin.oneLoop);
                CHECK(pad.points.front().x<=end);
                end=pad.points.back().x;
                for (const auto& p : pad.points) {
                    CHECK(gap::TooClose(used,.5,p.x,p.z)<0);
                    used.push_back({p.x,p.z});
                }
            }
            CHECK(end==(n-1)*4 && used.size()==2*n+4*(needed-1));
            auto blocked=bake_sections::Divide(s,6,*points,.5,{{0,3}},8);
            CHECK(blocked.pads.empty() && blocked.conflict.size()==2);
        }
    }
    auto s=road(129,1);
    bake::Options options; options.cap=2048;
    // Seven joins consume fourteen pairs in addition to the original road.
    for (int n : {1010,1011}) {
        auto full=road(n,4);
        auto source=bake::Bake(full,options);
        CHECK(source.ok);
        auto plan=bake_sections::Divide(full,6,source.pts,.5,{},8);
        CHECK(plan.pads.size()==(n==1010 ? 8 : 0));
        for (const auto& pad : plan.pads) CHECK(pad.points.size()==256);
    }
    auto tight=bake::Bake(s,options);
    CHECK(tight.ok && bake_sections::Divide(s,6,tight.pts,.5,{},8).pads.empty());
    s=road(129,4);
    auto p=bake::Bake(s,options).pts;
    // An existing stake at the first proposed seam forces a different join.
    auto alternate=bake_sections::Divide(s,6,p,.5,{{506.26,3}},2);
    CHECK(alternate.pads.size()==2 && alternate.pads.front().points.size()<256);
    // Retain the banked bend after the split, including the runoff and grade.
    stake::Feature bend;
    for (int i=0;i<129;++i) bend.pts.push_back({4.*i,0,10+.1*(i%2),i+1,uint32_t(i+1)});
    bend.pts.push_back({560,0,10,130,130});
    bend.pts.push_back({560,60,10,131,131});
    auto curved=bank::Make(align::Build(bend,0,[](const auto&){return 10.;},24),6,20);
    CHECK(!curved.cv.empty());
    auto fit=bake::Bake(curved,options);
    CHECK(fit.ok);
    auto banked=bake_sections::Divide(curved,6,fit.pts,.5,{},2);
    if (!banked.error.empty()) puts(banked.error.c_str());
    CHECK(banked.pads.size()==2);
    for (const auto& pad : banked.pads) CHECK(bake::Verify(curved,pad.points,pad.tin,6).ok);
    s.closed=true;
    CHECK(bake_sections::Divide(s,6,p,.5,{},8).pads.empty());
    puts("PASS automatic road pad partitions, spacing, coverage and capacity");
}
