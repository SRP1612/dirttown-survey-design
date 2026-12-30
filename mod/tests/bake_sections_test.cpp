#include "../src/bake_sections.h"
#include "../src/rough_bake.h"
#include "../src/road_strip.h"
#include <bit>
#include <cstdio>
#define CHECK(x) do { if (!(x)) {printf("FAIL %d %s\n",__LINE__,#x);return 1;} } while (0)

// Legs of a climbing switchback, `apart` metres from one another and `rise` above the last.
static stake::Feature Switchback(int legs, double apart, double rise=.5) {
    stake::Feature f;
    int id=1;
    for (int i=0;i<legs;++i) for (double t : {0.,.5,1.}) {
        f.pts.push_back({i%2 ? 120-120*t : 120*t,i*apart,10+rise*(i+.8*t),id,uint32_t(id)});
        ++id;
    }
    return f;
}
// The largest height error on the road, when each section uses its own colour.
static double WorstHeight(const bank::Surface& s, double width, const std::vector<bake_sections::Pad>& pads) {
    double worst=0;
    for (double at=1;at<s.total-1;++at) for (double across : {.05,.5,.95}) {
        bank::Edge l,r;
        if (!bake::EdgePair(s,at,width/2,&l,&r)) return 1e9;
        const double x=std::lerp(l.x,r.x,across), z=std::lerp(l.z,r.z,across), y=std::lerp(l.y,r.y,across);
        double best=1e9;
        for (const auto& pad : pads) for (const auto& t : pad.tin.tri) {
            const auto &a=pad.points[t[0]], &b=pad.points[t[1]], &c=pad.points[t[2]];
            const double d=(b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);
            const double u=((x-a.x)*(c.z-a.z)-(z-a.z)*(c.x-a.x))/d, v=((b.x-a.x)*(z-a.z)-(b.z-a.z)*(x-a.x))/d;
            if (u>-1e-9 && v>-1e-9 && u+v<1+1e-9) best=std::min(best,std::abs(a.y+u*(b.y-a.y)+v*(c.y-a.y)-y));
        }
        worst=std::max(worst,best);
    }
    return worst;
}

// DT-0425. Well under 256 stakes, but one colour joins the legs of a switchback.
static int Switchbacks() {
    using namespace bake_sections;
    const auto four=Switchback(4,14);
    // The game's own links jump between legs. This is what a plain copy would plant.
    const auto order=stake::GameRoadOrder(four.pts);
    bool jumps=false;
    for (size_t i=1;i<order.size();++i) jumps|=order[i]!=order[i-1]+1 && order[i-1]!=order[i]+1;
    CHECK(jumps && !stake::GameKeepsOrder(four.pts));

    const auto chain=DivideChain(four.pts,.5,{},4);
    if (!chain.error.empty()) puts(chain.error.c_str());
    CHECK(chain.error.empty() && chain.required==4 && chain.parts.size()==4);
    std::vector<gap::Pt> used;
    std::vector<stake::P> path;
    for (size_t k=0;k<chain.parts.size();++k) {
        const auto& part=chain.parts[k];
        CHECK(stake::GameKeepsOrder(part));
        for (size_t i=0;i<part.size();++i) {
            CHECK(gap::TooClose(used,.5,part[i].x,part[i].z)<0);
            used.push_back({part[i].x,part[i].z});
            if (part[i].id) path.push_back(part[i]);   // a join stake has no source point
            else CHECK((k && !i) || (k+1<chain.parts.size() && i+1==part.size()));
        }
        if (!k) continue;
        // The joins overlap on the straight leg between the two source points.
        const auto &end=chain.parts[k-1].back(), &begin=part.front();
        const auto &a=path[path.size()-(part.size()-(k+1<chain.parts.size() ? 2 : 1))-1];
        const auto &b=part[1];
        CHECK(std::hypot(end.x-a.x,end.z-a.z)>std::hypot(begin.x-a.x,begin.z-a.z));
        for (const auto* j : {&end,&begin})
            CHECK(std::abs((j->x-a.x)*(b.z-a.z)-(j->z-a.z)*(b.x-a.x))<1e-3 &&
                  j->y>=std::min(a.y,b.y)-.011 && j->y<=std::max(a.y,b.y)+.011);
    }
    CHECK(path.size()==four.pts.size());
    for (size_t i=0;i<path.size();++i)
        CHECK(path[i].id==four.pts[i].id && path[i].x==four.pts[i].x && path[i].z==four.pts[i].z && path[i].y==four.pts[i].y);

    // Too few colours, then more than the cap. Neither returns anything to plant.
    auto refused=DivideChain(four.pts,.5,{},3);
    CHECK(refused.parts.empty() && refused.required==4 && refused.error=="Need at least 4 empty, unlocked colours. Available: 3.");
    CHECK(DivideChain(Switchback(5,14).pts,.5,{},8).parts.size()==5);
    refused=DivideChain(Switchback(6,14).pts,.5,{},8);
    CHECK(refused.parts.empty() && refused.required==6 && refused.error==
        "This road needs at least 6 colours. Automatic splits use up to 5. Available: 8. Select a shorter section.");

    // A road the game links correctly stays on one colour, unchanged and in either direction.
    stake::Feature bend;
    bend.pts={{0,0,10,1,1},{40,5,11,2,2},{80,25,12,3,3},{100,60,13,4,4}};
    for (int turn=0;turn<2;++turn) {
        const auto one=DivideChain(bend.pts,.5,{},1);
        CHECK(one.parts.size()==1 && one.parts[0].size()==4 && one.required==1);
        for (size_t i=0;i<4;++i) CHECK(one.parts[0][i].id==bend.pts[i].id);
        std::reverse(bend.pts.begin(),bend.pts.end());
    }
    // A stake in the middle of a leg moves the join along it.
    const auto moved=DivideChain(Switchback(2,14).pts,.5,{{120,7}},8);
    CHECK(moved.parts.size()==2);
    for (const auto& part : moved.parts) for (const auto& q : part) CHECK(std::hypot(q.x-120,q.z-7)>=.5);
    // Legs too short for two join stakes cannot be cut.
    CHECK(DivideChain({{0,0,0,1,1},{1,0,0,2,2},{.2,.9,0,3,3},{1.2,.9,0,4,4}},.5,{},8).parts.empty());

    // Fewest colours: compare with every possible set of cuts.
    for (int legs : {2,3,4}) for (double apart : {8.,14.,40.}) {
        const auto road=Switchback(legs,apart);
        const auto found=DivideChain(road.pts,.5,{},8);
        const size_t n=road.pts.size();
        size_t least=99;
        for (unsigned mask=0;mask<1u<<(n-1);++mask) {
            const size_t count=size_t(std::popcount(mask))+1;
            if (count>=least) continue;
            bool good=true;
            for (size_t begin=0;begin<n && good;) {
                size_t end=begin+1;
                while (end<n && !(mask>>(end-1)&1)) ++end;
                std::vector<stake::P> run;
                auto seam=[&](size_t cut, double side) {
                    const auto &a=road.pts[cut-1], &b=road.pts[cut];
                    const double t=.5+side*.26/std::hypot(b.x-a.x,b.z-a.z);
                    run.push_back({float(std::lerp(a.x,b.x,t)),float(std::lerp(a.z,b.z,t)),0});
                };
                if (begin) seam(begin,-1);
                run.insert(run.end(),road.pts.begin()+begin,road.pts.begin()+end);
                if (end<n) seam(end,1);
                good=stake::GameKeepsOrder(run);
                begin=end;
            }
            if (good) least=count;
        }
        CHECK(found.parts.size()==least);
    }

    // The same roads as pads. Triangles reach across to the next leg.
    for (double apart : {10.,14.,20.}) {
        const auto s=bank::Make(align::Build(Switchback(4,apart),0,[](const auto&){return 10.;},5),0,20);
        const auto fit=bake::Bake(s,{});
        CHECK(fit.ok && fit.pts.size()<=256);
        const Pad one{fit.pts,bake::PadTin(fit.pts)};
        CHECK(!Covered(one) && WorstHeight(s,6,{one})>.2);
        const auto split=Divide(s,6,fit.pts,.5,{},8);
        if (!split.error.empty()) puts(split.error.c_str());
        CHECK(split.pads.size()==5 && split.required==5);
        CHECK(WorstHeight(s,6,split.pads)<.03);
        std::vector<gap::Pt> stakes;
        for (const auto& pad : split.pads) for (const auto& q : pad.points) {
            CHECK(gap::TooClose(stakes,.5,q.x,q.z)<0);
            stakes.push_back({q.x,q.z});
        }
        CHECK(stakes.size()==fit.pts.size()+16);
        const auto few=Divide(s,6,fit.pts,.5,{},4);
        CHECK(few.pads.empty() && few.error=="Need at least 5 empty, unlocked colours. Available: 4.");
    }
    // S&D roads start from the fewest stakes. Those alone cannot always be split.
    auto project=[](const bank::Surface& road, size_t colours, Plan* sparse=nullptr) {
        stake::Feature strip;
        std::string why;
        std::vector<bake::Pt> pairs;
        if (!road_strip::Build(road,6,&strip,&why) || !road_strip::NativePairs(strip,.5,pairs,nullptr,1024)) return Plan{{},"No pairs"};
        if (sparse) *sparse=Divide(road,6,pairs,.5,{},colours);
        return DivideFewest(road,6,pairs,[&]{return bake::Bake(road,{}).pts;},.5,{},colours);
    };
    for (double apart : {10.,14.,20.}) {
        const auto s=bank::Make(align::Build(Switchback(4,apart),0,[](const auto&){return 10.;},5),0,20);
        Plan sparse;
        const auto split=project(s,8,&sparse);
        CHECK(split.pads.size()==5 && split.required==5 && WorstHeight(s,6,split.pads)<.03);
        CHECK(sparse.pads.empty()==(apart<20));
        const auto few=project(s,4);
        CHECK(few.pads.empty() && few.error=="Need at least 5 empty, unlocked colours. Available: 4.");
    }
    {   // Closer sampling can also save colours, and never passes the automatic limit.
        Plan sparse;
        const auto s=bank::Make(align::Build(Switchback(4,30),0,[](const auto&){return 10.;},5),0,20);
        CHECK(project(s,8,&sparse).pads.size()==1 && sparse.pads.size()==3);
        const auto banked=bank::Make(align::Build(Switchback(5,10),0,[](const auto&){return 10.;},5),4,20);
        const auto refused=project(banked,8);
        CHECK(refused.pads.empty() && refused.required>kSnapColours && refused.error.find("Automatic splits use up to 5. Available: 8.")!=std::string::npos);
    }
    {   // Possible joins only have to clear the joins a split uses.
        std::vector<std::optional<std::array<gap::Pt,2>>> joins(4);
        joins[1]={{{0,0},{.52,0}}}; joins[2]={{{.3,.1},{.8,.1}}}; joins[3]={{{9,0},{9.52,0}}};
        CHECK(JoinsClash(joins,{0,1,2,4},.5) && !JoinsClash(joins,{0,1,3,4},.5) && !JoinsClash(joins,{0,2,3,4},.5));
    }
    {   // None free: still say how many are needed.
        const auto s=bank::Make(align::Build(Switchback(4,14),0,[](const auto&){return 10.;},5),0,20);
        CHECK(Divide(s,6,bake::Bake(s,{}).pts,.5,{},0).error=="Need at least 5 empty, unlocked colours. Available: 0.");
        CHECK(project(s,0).error=="Need at least 5 empty, unlocked colours. Available: 0.");
        CHECK(DivideChain(four.pts,.5,{},0).error=="Need at least 4 empty, unlocked colours. Available: 0.");
        // A denser retry that finds nothing never replaces a plan that worked, and the result is repeatable.
        const auto wide=bank::Make(align::Build(Switchback(4,20),0,[](const auto&){return 10.;},5),0,20);
        stake::Feature strip; std::string why; std::vector<bake::Pt> pairs;
        CHECK(road_strip::Build(wide,6,&strip,&why) && road_strip::NativePairs(strip,.5,pairs,nullptr,1024));
        const auto kept=DivideFewest(wide,6,pairs,[]{return std::vector<bake::Pt>{};},.5,{},8);
        CHECK(kept.pads.size()==5 && kept.error.empty());
        for (int i=0;i<5;++i) {
            const auto again=project(s,8), first=project(s,8);
            CHECK(again.pads.size()==first.pads.size());
            for (size_t k=0;k<first.pads.size();++k) {
                CHECK(again.pads[k].points.size()==first.pads[k].points.size());
                for (size_t q=0;q<first.pads[k].points.size();++q)
                    CHECK(again.pads[k].points[q].x==first.pads[k].points[q].x && again.pads[k].points[q].z==first.pads[k].points[q].z);
            }
        }
    }
    {   // The budget runs out: no plan, and only counts already ruled out are claimed.
        size_t count=0; int left=3;
        const auto none=FewestSections(20,[](size_t){return true;},[&](const std::vector<Section>& t){
            --left; std::vector<char> good; for (const auto& [b,e] : t) good.push_back(e-b<=2); return good; },
            [&]{return left<=0;},count);
        CHECK(none.empty() && count>=2 && count<=10);
    }
    // Wider apart, both hairpins fit one pad.
    const auto wide=bank::Make(align::Build(Switchback(4,30),0,[](const auto&){return 10.;},5),0,20);
    CHECK(Divide(wide,6,bake::Bake(wide,{}).pts,.5,{},1).pads.size()==1);
    const auto six=bank::Make(align::Build(Switchback(6,14),0,[](const auto&){return 10.;},5),0,20);
    const auto over=Divide(six,6,bake::Bake(six,{}).pts,.5,{},8);
    CHECK(over.pads.empty() && over.required>kSnapColours && over.error.find("Automatic splits use up to 5. Available: 8.")!=std::string::npos);
    return 0;
}

// A crown must survive every candidate fit, even if a flat retry
// would have needed fewer colours. No preview may edit the source.
static int CrownedSwitchbacks() {
    using namespace bake_sections;
    auto f=Switchback(4,14);
    {
        auto flat=f;
        for (auto& q:flat.pts) q.y=10;
        flat.crown=3; flat.rough=true;
        const auto road=bank::Make(align::Build(flat,0,[](const auto&){return 10.;},5),0,20);
        stake::Feature strip;std::string why;std::vector<bake::Pt> points;
        CHECK(!road.Ridge() && road_strip::Build(road,6,&strip,&why) && !road_strip::Crowned(strip));
        CHECK(road_strip::NativePairs(strip,.5,points,nullptr,1024));
        auto plan=DivideFewest(road,6,points,[&]{
            std::vector<bake::Pt> dense;
            road_strip::NativePairs(strip,.5,dense,nullptr,1024,true);return dense;
        },.5,{},8);
        CHECK(plan.pads.size()>1);
        for (auto& pad:plan.pads) CHECK(bake::Rows(pad.points)==2 && rough_bake::Protect(road,6,pad.points,pad.tin));
    }
    // The same on a climb. Between the legs the game's pad fills ground that is not road. On a gentle
    // climb that fill clears both legs. On a steeper one it cuts into the leg above, so it has to refuse.
    for (const double rise:{.05,.5}) {
        auto climb=Switchback(4,14,rise);
        climb.crown=3; climb.rough=true;
        const auto road=bank::Make(align::Build(climb,0,[](const auto&){return 10.;},5),0,20);
        stake::Feature strip;std::string why;std::vector<bake::Pt> points;
        CHECK(road_strip::Build(road,6,&strip,&why) && road_strip::NativePairs(strip,.5,points,nullptr,1024));
        auto dense=[&]{
            std::vector<bake::Pt> closer;
            road_strip::NativePairs(strip,.5,closer,nullptr,1024,true);return closer;
        };
        auto plan=DivideFewest(road,6,points,dense,.5,{},8);
        CHECK(plan.pads.size()>1);
        const auto fitted=plan.pads;
        const bool clear=rough_bake::ProtectPlan(road,6,plan,dense,.5,{},8,kSnapColours);
        CHECK(clear==(rise<.1));
        // Lift every stake by a mark. A fill triangle still below the pavement is a cut, not rounding.
        auto finish=road;finish.rough=false;
        double fill=-1e9;
        for (const auto& pad:clear ? plan.pads : fitted) for (const auto& t:pad.tin.tri) {
            const auto &a=pad.points[t[0]],&b=pad.points[t[1]],&c=pad.points[t[2]];
            const auto [lo,hi]=std::minmax({a.pair,b.pair,c.pair});
            if (hi-lo<2) continue;
            for (int i=0;i<=20;++i) for (int j=0;i+j<=20;++j) {
                const double u=i/20.,v=j/20.;
                bank::Where w;
                if (!bank::Locate(finish,a.x+u*(b.x-a.x)+v*(c.x-a.x),a.z+u*(b.z-a.z)+v*(c.z-a.z),&w) || w.d>3) continue;
                fill=std::max(fill,w.base+bank::Rise(finish,w.s,w.off)-(a.y+u*(b.y-a.y)+v*(c.y-a.y))-(clear ? 0 : .02));
            }
        }
        CHECK(clear ? fill<1e-5 : fill>.05);
        CHECK(!clear || plan.pads.size()<=kSnapColours);
    }
    {
        // One colour whose fewest stakes cut a rolling bank. Closer ones clear it.
        stake::Feature bend;
        bend.pts={{0,0,10,1,1},{60,0,10.5,2,2},{60,60,12,3,3}};
        bend.crown=2; bend.rough=true;
        const auto road=bank::Make(align::Build(bend,0,[](const auto&){return 20.;},5),6,10);
        stake::Feature strip;std::string why;std::vector<bake::Pt> points;
        CHECK(road_strip::Build(road,6,&strip,&why) && road_strip::NativePairs(strip,.5,points,nullptr,1024));
        auto dense=[&]{
            std::vector<bake::Pt> closer;
            road_strip::NativePairs(strip,.5,closer,nullptr,1024,true);return closer;
        };
        const auto few=Divide(road,6,points,.5,{},8);
        CHECK(few.pads.size()==1);
        auto plan=few;
        CHECK(!rough_bake::ProtectPlan(road,6,plan,[]{return std::vector<bake::Pt>{};},.5,{},8,kSnapColours));
        plan=few;
        CHECK(rough_bake::ProtectPlan(road,6,plan,dense,.5,{},8,kSnapColours));
        CHECK(plan.pads.size()==1 && plan.pads[0].points.size()>few.pads[0].points.size());
        // Finished is never checked or changed here.
        auto finished=road;finished.rough=false;
        plan=few;
        CHECK(rough_bake::ProtectPlan(finished,6,plan,dense,.5,{},8,kSnapColours));
        for (size_t i=0;i<points.size();++i) CHECK(plan.pads[0].points[i].y==few.pads[0].points[i].y);
    }
    f.crown=2;
    const auto s=bank::Make(align::Build(f,0,[](const auto&){return 10.;},5),0,20);
    CHECK(s.crown>0 && !bake::Bake(s,{}).ok);
    stake::Feature strip;
    std::string why;
    std::vector<bake::Pt> sparse,dense;
    CHECK(road_strip::Build(s,6,&strip,&why));
    CHECK(road_strip::NativePairs(strip,.5,sparse,nullptr,1024));
    CHECK(road_strip::NativePairs(strip,.5,dense,nullptr,1024,true));
    CHECK(bake::Rows(sparse)==3 && bake::Rows(dense)==3 && dense.size()>=sparse.size());
    const auto original=sparse;
    auto plan=[&](size_t free) { return DivideFewest(s,6,sparse,[&]{return dense;},.5,{},free); };
    const auto best=plan(8);
    if (!best.error.empty()) puts(best.error.c_str());
    CHECK(best.required>1 && best.required<=5 && best.pads.size()==best.required);
    for (const auto& input : {sparse,dense}) {
        const auto trial=Divide(s,6,input,.5,{},8);
        CHECK(trial.pads.empty() || trial.required>=best.required);
    }
    for (const auto& pad:best.pads) {
        CHECK(pad.points.size()%3==0 && pad.points.size()<=255 && Covered(pad));
        CHECK(bake::Verify(s,pad.points,pad.tin,6).ok);
        for (const auto& t:pad.tin.tri) {
            const auto& a=pad.points[t[0]]; const auto& b=pad.points[t[1]]; const auto& c=pad.points[t[2]];
            const auto [lo,hi]=std::minmax({a.pair,b.pair,c.pair});
            if (hi==lo+1) CHECK(!bake::OverCrown(a,b,c));
        }
    }
    for (size_t free : {size_t(0),best.required-1}) {
        const auto no=plan(free);
        CHECK(no.pads.empty() && no.required==best.required && no.error==ColourError(best.required,5,free));
    }
    auto flat=sparse;
    std::erase_if(flat,[](const auto& point){return point.mid;});
    CHECK(Divide(s,6,flat,.5,{},8).pads.empty());
    auto broken=sparse;broken[5].mid=false;
    CHECK(Divide(s,6,broken,.5,{},8).pads.empty());
    CHECK(sparse.size()==original.size());
    for (size_t i=0;i<sparse.size();i++) {
        const auto &a=sparse[i], &b=original[i];
        CHECK(a.x==b.x && a.z==b.z && a.y==b.y && a.mid==b.mid && a.left==b.left && a.pair==b.pair);
    }
    // The total is four, but all four triangles use the same lane.
    Pad missing;
    missing.points.assign(sparse.begin(),sparse.begin()+6);
    missing.tin.oneLoop=true;
    missing.tin.tri={{0,2,3},{3,2,5},{0,2,3},{3,2,5}};
    CHECK(!Covered(missing) && !road_strip::NativeStripFits(strip,missing.points,missing.tin));
    auto five=Switchback(5,14);
    five.crown=2;
    const auto tight=bank::Make(align::Build(five,0,[](const auto&){return 10.;},5),0,20);
    CHECK(road_strip::Build(tight,6,&strip,&why));
    CHECK(road_strip::NativePairs(strip,.5,sparse,nullptr,1024));
    CHECK(road_strip::NativePairs(strip,.5,dense,nullptr,1024,true));
    const auto over=DivideFewest(tight,6,sparse,[&]{return dense;},.5,{},8);
    CHECK(over.pads.empty() && over.required>kSnapColours && over.error==ColourError(over.required,kSnapColours,8));

    auto clip=s;
    clip.roadStart=10; clip.roadEnd=80; // inside the first straight
    CHECK(road_strip::Build(clip,6,&strip,&why));
    CHECK(road_strip::NativePairs(strip,.5,sparse,nullptr,1024));
    const auto section=Divide(clip,6,sparse,.5,{},1);
    CHECK(section.pads.size()==1 && Covered(section.pads.front()));
    CHECK(bake::Rows(section.pads.front().points)==3);
    for (const auto& pt:section.pads.front().points) CHECK(pt.x>=9.999 && pt.x<=80.001);

    return 0;
}

// A road longer than one colour, baked a second time beside its first bake.
static int BesidePlantedBake() {
    using namespace bake_sections;
    stake::Feature f;
    for (int i=0;i<150;++i) f.pts.push_back({12.*i,0,10+.1*(i%2),i+1,uint32_t(i+1)});
    f.pts.push_back({1860,30,12,151,151});
    const auto s=bank::Make(align::Build(f,0,[](const auto&){return 25.;},5),0,20);
    stake::Feature strip;
    std::string why;
    CHECK(road_strip::Build(s,6,&strip,&why));
    std::vector<bake::Pt> points;
    CHECK(road_strip::SplitPairs(strip,.5,points,nullptr,1024,false,{}));
    const auto first=Divide(s,6,points,.5,{},8);
    CHECK(first.pads.size()==2 && !first.extension);
    std::vector<gap::Pt> planted;
    for (const auto& pad:first.pads) for (const auto& p:pad.points) planted.push_back({p.x,p.z});
    CHECK(road_strip::SplitPairs(strip,.5,points,nullptr,1024,false,planted));
    CHECK(Divide(s,6,points,.5,planted,6).conflict.size()==2);   // the ends still coincide
    const auto second=Divide(s,6,points,.5,planted,6,false,true);
    if (!second.error.empty()) puts(second.error.c_str());
    CHECK(!second.pads.empty() && second.start && second.end && second.extension>0 && second.extension<=1.05);
    for (const auto& pad:second.pads) for (const auto& p:pad.points) {
        CHECK(gap::TooClose(planted,.5,p.x,p.z)<0);
        planted.push_back({p.x,p.z});
    }
    CHECK(second.pads.front().points.front().x<0);
    CHECK(WorstHeight(s,6,second.pads)<.05);
    return 0;
}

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
    if (Switchbacks() || CrownedSwitchbacks() || BesidePlantedBake()) return 1;
    puts("PASS automatic road pad partitions, spacing, coverage and capacity");
}
