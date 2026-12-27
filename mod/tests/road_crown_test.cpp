// road_crown_test.cpp - a crowned road: both lanes fall from the survey line, bends roll from the crown to their bank
// and back, a level bend keeps the crown, and a road without a crown is exactly what it was.
#include "../src/independent_edit.h"
#include "../src/road_section.h"
#include "../src/rough_bake.h"
#include "../src/edgesnap.h"
#include "../src/proj.h"
#include "../src/volumes.h"
#include "../src/dig_pass.h"
#include "../src/validate.h"
#include "../src/bake_sections.h"
#include "../src/stake_convert.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-66s %.6f (want %.6f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static stake::Feature Road(std::initializer_list<std::array<double,3>> pts, double crown, double r = 20) {
    stake::Feature f; f.area = 0; f.elementId = 1; f.crown = crown;
    uint32_t id = 0;
    for (const auto& p : pts) { stake::P q{p[0], p[1], p[2]}; q.id = ++id; q.n = int(id); q.r = r; f.pts.push_back(q); }
    return f;
}
// Banks in percent per bend. 20 m runoff, all on the tangent.
static bank::Surface Surface(const stake::Feature& f, std::vector<double> banks = {}, double runoff = 20, std::vector<bank::Width> legs = {}) {
    size_t i = 0;
    return bank::Make(align::Build(f, 0, [](const stake::P& p) { return p.r; }, 5),
        [&](const align::Bend&) { return i < banks.size() ? banks[i++] : 0.0; }, runoff, 1, nullptr, legs);
}
// the largest step in either lane's slope over 1 cm of road
static double Jump(const bank::Surface& s) {
    double most = 0;
    for (double st = 0; st + .01 <= s.total; st += .01) {
        const auto a = bank::LanesAt(s, st), b = bank::LanesAt(s, st + .01);
        most = std::max({most, std::fabs(a.left - b.left), std::fabs(a.right - b.right)});
    }
    return most;
}

// Bake as the preview does, then check the stakes in the game's own triangulation against the drawn road.
static std::vector<bake::Pt> Bakes(const char* what, const bank::Surface& s, double width) {
    printf("-- bake: %s\n", what);
    stake::Feature strip; std::string why;
    True("strip", road_strip::Build(s, width, &strip, &why));
    if (!why.empty()) puts(why.c_str());
    if (!road_strip::Crowned(strip)) { True("a crown row", false); return {}; }
    const size_t n = strip.ring / 2;
    True("two lanes of triangles", strip.tri.size() == 4 * (n - 1));
    double worst = 0, y;
    for (const auto& t : strip.tri) {
        const auto &a = strip.pts[t[0]], &b = strip.pts[t[1]], &c = strip.pts[t[2]];
        True("face on the road", bank::Height(s, (a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3, &y));
        worst = std::max(worst, std::fabs(y - (a.y + b.y + c.y) / 3));
    }
    Near("S&D strip follows the road", worst, 0, .01);
    std::vector<bake::Pt> stakes;
    True("stakes", stake_convert::NativePadPoints(strip, .5, stakes, why));
    if (!why.empty()) puts(why.c_str());
    if (stakes.empty()) return stakes;
    True("three a station, one colour", bake::Rows(stakes) == 3 && stakes.size() % 3 == 0 && stakes.size() <= 256);
    for (auto& p : stakes) p.y = dtools::NativeMark(p.y);
    bake_sections::Pad pad{stakes, bake::PadTin(stakes)};
    const auto check = bake::Verify(s, stakes, pad.tin, width, .02, s.roadStart, s.roadEnd > 0 ? s.roadEnd : s.total);
    printf("%zu stakes, %d faces on the road, worst %.1f mm %s\n", stakes.size(), check.onRoad, check.worst * 1000, check.why.c_str());
    True("the game's pad follows the road within 2 cm", check.ok);
    True("both lanes covered, none across the crown", bake_sections::Covered(pad));
    return stakes;
}

static void CrossfallTests() {
    using Mode=stake::FallMode;
    using E=mapview::MapEvent;
    auto f=Road({{0,0,10},{60,0,10}},0);
    stake::SetFall(f.falls,1,2,{Mode::Right,2});
    const auto s=Surface(f);
    road_section::Section cut;
    True("without a bend",s.cv.empty() && road_section::Cut(s,30,6,&cut));
    Near("driver left high",cut.left.rise,.06); Near("driver right low",cut.right.rise,-.06);
    Near("centreline unchanged",cut.line.y,10);
    double y,gz;
    True("guidance",bank::HeightGrad(s,30,2,&y,nullptr,&gz));
    Near("guidance sample",y,9.96); Near("slope toward +z",gz,-.02);
    const auto uneven=Surface(f,{},20,{bank::SeenSides(2,5)});
    True("uneven",road_section::Cut(uneven,30,7,&cut));
    Near("narrow high edge",cut.left.rise,.04); Near("wide low edge",cut.right.rise,-.10);
    stake::Feature strip; std::string error; std::vector<bake::Pt> stakes;
    True("strip with a single plane",road_strip::Build(s,6,&strip,&error) && !road_strip::Crowned(strip));
    True("two-edge stakes",stake_convert::NativePadPoints(strip,.5,stakes,error) && stakes.size()==4);
    for (auto& q:stakes) Near("stake crossfall",q.y,10-.02*q.z,.011);
    stake::SetFall(f.falls,1,2,{Mode::Left,2});
    True("opposite",road_section::Cut(Surface(f),30,6,&cut));
    Near("driver left low",cut.left.rise,-.06); Near("driver right high",cut.right.rise,.06);
    stake::SetFall(f.falls,1,2,{Mode::Crown,2});
    Bakes("normal crown on one leg",Surface(f),6);
    f.crown=3;
    stake::SetFall(f.falls,1,2,{Mode::Level,0});
    Near("level overrides road crown",bank::Rise(Surface(f),30,3),0);
    auto chain=Road({{0,0,10},{20,0,10},{22,0,10},{60,0,10}},2);
    stake::SetFall(chain.falls,1,2,{Mode::Right,2});
    stake::SetFall(chain.falls,2,3,{Mode::Left,2});
    const auto shortLeg=Surface(chain);
    True("short reversal continuous",Jump(shortLeg)<.001);
    Near("next automatic leg unchanged",bank::Rise(shortLeg,35,3),-.06);
    auto corner=Road({{0,0,10},{100,0,10},{100,100,10}},2);
    const auto natural=Surface(corner,{6});
    stake::SetFall(corner.falls,1,2,{Mode::Left,2});
    const auto changed=Surface(corner,{6});
    True("banked transition continuous",Jump(changed)<.001);
    for (double st=natural.cv.front().sLevelIn;st<natural.total;st+=.5)
        if (bank::Rise(natural,st,2)!=bank::Rise(changed,st,2)) {True("bank runoff changed",false);break;}
    independent::Editor ed; ed.project.nextId=3;
    auto& road=ed.project.Create(0,false);road.pts=f.pts;
    const auto original=independent::Encode(ed.project);
    independent::Options opt; independent::Ref selected{0,2};
    auto apply=[&](E e) {
        return ed.Apply(independent::Design(ed.project),e,selected,opt,16,
            [](const independent::Project&,std::string&){return true;},error);
    };
    E event{E::LegCrossfall}; event.refs={{0,2},{0,1}};
    event.slopePercent=true; event.x=2; event.fallMode=Mode::Right;
    True("edit from either end",apply(event));
    const auto saved=independent::Encode(ed.project);
    independent::Project back;
    True("format 14",saved.starts_with("SDPROJECT 14 ") && independent::Decode(saved,&back,&error) && independent::Encode(back)==saved);
    if (!back.features.empty()) {
        True("road order",stake::LegFall(back.features[0].falls,1,2).mode==Mode::Right);
        True("reverse preserves plane",stake::LegFall(back.features[0].falls,2,1).mode==Mode::Left);
        independent::Project dest=back;
        True("remap appended leg",independent::AppendProject(dest,back,error) && stake::LegFall(dest.features.back().falls,3,4).mode==Mode::Right);
        back.features.front().falls.begin()->second.pct=-2;
        True("invalid file rejected",!independent::Validate(back));
    }
    readout::bankPercent=true; readout::bankPercent=false;
    True("units leave geometry alone",independent::Encode(ed.project)==saved && ed.undo.size()==1);
    True("undo fall",apply(E{E::Undo}) && independent::Encode(ed.project)==original);
    True("redo fall",apply(E{E::Redo}) && independent::Encode(ed.project)==saved);
    event.slopePercent=false;event.x=11;True("over limit",!apply(event));
    event.x=1;True("degrees",apply(event));
    Near("stored slope",stake::LegFall(ed.project.features[0].falls,1,2).pct,bank::DegToPct(1));
    event.fallMode=Mode::Automatic;
    True("automatic returns original file",apply(event) && independent::Encode(ed.project)==original);
    event.fallMode=Mode::Right; event.x=2; event.slopePercent=true;
    event.refs={{0,1},{0,2}};
    True("forward open matches reversed selection",apply(event) && independent::Encode(ed.project)==saved);
    for (bool reversed : {false,true}) {
        ed.project={};
        auto& loop=ed.project.Create(0,false);
        loop.pts={{0,0,10,0,1},{60,0,10,0,2},{60,60,10,0,3}};
        loop.closed=true; ed.project.nextId=4;
        event.refs={{0,3},{0,1}};
        if (reversed) std::swap(event.refs[0],event.refs[1]);
        True("closing leg goes last to first",apply(event) &&
             stake::LegFall(ed.project.features.front().falls,3,1).mode==Mode::Right);
    }
}
static void RoughTests() {
    using E=mapview::MapEvent;
    auto road=Road({{0,0,10},{80,0,10}},3);
    const auto finish=Surface(road);
    road.rough=true;
    const auto rough=Surface(road,{},20,{8});
    road_section::Section cut;
    True("rough 8 m",road_section::Cut(rough,40,8,&cut));
    Near("centre remains at 10",cut.line.y,10);
    for (double z:{-4.,4.}) {
        double target=0,design=0;
        True("both surfaces",bank::Height(rough,40,z,&target) && bank::Height(finish,40,z,&design));
        Near("rough clears both edges by 12 cm",target-design,.12);
    }
    auto bend=Road({{0,0,9},{100,0,10},{100,100,12}},3);
    bend.rough=true;
    stake::SetFall(bend.falls,1,2,{stake::FallMode::Right,2});
    auto work=Surface(bend,{6},20,{bank::SeenSides(2,6),bank::SeenSides(5,3)});
    bank::SmoothGrades(work,30,6,{});
    auto design=work;design.rough=false;
    Near("keeps one-way fall",bank::Rise(work,20,2),-.04);
    const double mid=(work.cv.front().sPC+work.cv.front().sPT)/2;
    Near("keeps superelevation",std::abs(bank::Cross(work,mid)),.06);
    bool clear=true,touches=true;
    for (double st=0;st<=work.total;st+=.25) {
        const auto w=bank::SidesAt(work,st,8);
        const auto plane=bank::LanesAt(work,st);
        const auto lift=bank::RoughLift(work,st);
        double least=1e100;
        for (double off:{-w.Right(),-.5*w.Right(),0.,.5*w.Left(),w.Left()})
            least=std::min(least,lift+plane.On(off)*off-bank::Rise(design,st,off));
        clear &= least>=-1e-9 && plane.left==plane.right;
        touches &= std::abs(least)<1e-9;
    }
    True("unequal sides clear through transitions",clear && touches);
    independent::Editor ed;ed.project.nextId=3;
    auto& f=ed.project.Create(0,false);f.pts=road.pts;f.crown=3;
    const auto initial=independent::Encode(ed.project);
    std::string error;independent::Ref selected{0,1};independent::Options opt;
    auto apply=[&](E e){return ed.Apply(independent::Design(ed.project),e,selected,opt,16,
        [](const independent::Project&,std::string&){return true;},error);};
    E toggle{E::RoadStage};toggle.refs={selected};toggle.rough=true;
    True("set rough once",apply(toggle) && !apply(toggle));
    independent::Project saved;
    const auto text=independent::Encode(ed.project);
    True("retains finished definition",text.starts_with("SDPROJECT 15 ") && independent::Decode(text,&saved,&error) &&
          !saved.features.empty() && saved.features[0].rough && saved.features[0].crown==3);
    True("undo and redo stage",apply(E{E::Undo}) && independent::Encode(ed.project)==initial &&
         apply(E{E::Redo}) && independent::Encode(ed.project)==text);
    toggle.rough=false;
    True("Finished restores original bytes",apply(toggle) && independent::Encode(ed.project)==initial);
    // The actual native grid rounds down here. Check the whole pad after correction.
    road.pts[0].y=road.pts[1].y=10.007;
    const auto uneven=Surface(road);
    stake::Feature strip;std::vector<bake::Pt> points;
    True("two edges",road_strip::Build(uneven,6,&strip,&error) && !road_strip::Crowned(strip) &&
         stake_convert::NativePadPoints(strip,.5,points,error) && points.size()==4);
    if (points.size()==4) {
        const auto tin=bake::PadTin(points);
        True("rounded plane corrected",rough_bake::Protect(uneven,6,points,tin));
        for (const auto& pt:points) True("no rounded undercut",pt.y>=10.007 && pt.y==dtools::NativeMark(pt.y));
        const auto crest=Road({{0,0,10},{40,0,10.25},{80,0,10}},3);
        auto high=Surface(crest);high.rough=true;
        True("interior peak refuses even with clear ends",!rough_bake::Protect(high,6,points,tin));
        for (const auto& pt:points) Near("refusal leaves candidate alone",pt.y,10.02,1e-5);
    }
}
// How far the pad falls below the finished road anywhere on the pavement, by dense sampling.
static double Below(bank::Surface finish, double width, const std::vector<bake::Pt>& p, const bake::Tin& tin) {
    finish.rough=false;
    double worst=-1e9;
    for (const auto& t : tin.tri) for (int i=0;i<=14;++i) for (int j=0;i+j<=14;++j) {
        const double u=i/14., v=j/14.;
        const auto &a=p[t[0]], &b=p[t[1]], &c=p[t[2]];
        bank::Where w;
        if (!bank::Locate(finish,a.x+u*(b.x-a.x)+v*(c.x-a.x),a.z+u*(b.z-a.z)+v*(c.z-a.z),&w) ||
            w.s<0 || w.s>finish.total || w.d>bank::HalfAt(finish,w.s,width,w.off)) continue;
        worst=std::max(worst,w.base+bank::Rise(finish,w.s,w.off)-(a.y+u*(b.y-a.y)+v*(c.y-a.y)));
    }
    return worst;
}
// DT-0442. Ordinary Rough roads the pad check used to refuse, and cuts it still has to.
static void RoughPadTests() {
    puts("-- rough pads");
    struct Case { const char* name; std::vector<std::array<double,3>> pts; double r, bank, crown; bool closer; };
    const Case cases[] = {
        {"level road on a 2 cm mark",{{0,0,10.04},{40,0,10.04}},20,0,0,false},
        {"bend onto a 5% climb",{{0,0,10},{40,0,10},{40,40,12}},15,0,2,false},
        {"bend onto a 10% climb",{{0,0,10},{40,0,10},{40,40,14}},15,0,3,false},
        {"sag onto 5%",{{0,0,10},{40,0,10},{120,0,14}},20,0,3,false},
        {"sag onto 15%",{{0,0,10},{40,0,10},{340,0,55}},20,0,3,false},
        {"bank rolling in just off a mark",{{0,0,10.0005},{60,0,10.0005},{60,60,10.0005}},20,2,0,false},
        {"banked climbing bend, no crown",{{0,0,10},{60,0,10.5},{60,60,12}},20,4,0,false},
        {"banked climbing bend",{{0,0,10},{60,0,10.5},{60,60,12}},20,6,3,false},
        {"bank that needs closer stakes",{{0,0,10},{60,0,10.5},{60,60,12}},20,6,2,true},
        {"climbing S-bend",{{0,0,10},{60,0,10.4},{90,30,10.9},{150,30,11.5}},20,6,3,true}};
    for (const auto& c : cases) {
        puts(c.name);
        stake::Feature f; f.area=0; f.crown=c.crown; f.rough=true;
        for (const auto& p : c.pts) { stake::P q{p[0],p[1],p[2]}; q.id=uint32_t(f.pts.size()+1); q.r=c.r; f.pts.push_back(q); }
        const auto s=Surface(f,{c.bank,c.bank},10);
        stake::Feature strip; std::vector<bake::Pt> few, points; bake::Tin tin; std::string why;
        True("strip",road_strip::Build(s,6,&strip,&why) && stake_convert::NativePadPoints(strip,.5,few,why));
        auto alone=few;
        True("fewest stakes",rough_bake::Protect(s,6,alone,bake::PadTin(few))==!c.closer);
        True("bakes",stake_convert::RoadPadPoints(strip,s,6,.5,points,tin,why) && why.empty());
        True("closer stakes only when needed",c.closer ? points.size()>few.size() : points.size()==few.size());
        if (points.empty()) continue;
        True("never below the finish",Below(s,6,points,tin)<1e-5);
        double high=0,low=0,y;
        for (const auto& p : points) {
            True("on a game mark",p.y==dtools::NativeMark(p.y) && bank::Height(s,p.x,p.z,&y));
            high=std::max(high,p.y-y); low=std::min(low,p.y-y);
        }
        True("no stake moved more than one mark past rounding",high<.0301 && low>-.0101);
        // Real cuts are still refused, and the caller's stakes stay as they were.
        auto cut=points;
        cut[cut.size()/2].y-=.12;
        const auto before=cut;
        True("a stake 12 cm low is refused",!rough_bake::Protect(s,6,cut,tin));
        bool same=true;
        for (size_t i=0;i<cut.size();++i) same&=cut[i].y==before[i].y;
        True("a refusal changes nothing",same);
    }
    // Only a triangle with a raised stake may stand 3 cm high. None may sit 2 cm low.
    auto level=Road({{0,0,10},{40,0,10}},0); level.rough=true;
    const auto s=Surface(level);
    std::vector<bake::Pt> p{{0,-3,0,0,false},{0,3,0,0,true},{40,-3,0,1,false},{40,3,0,1,true}};
    const auto tin=bake::PadTin(p);
    const std::vector<bool> none(4), all(4,true);
    auto ok=[&](double off,const std::vector<bool>* raised) {
        for (auto& q : p) q.y=10+off;
        return bake::Verify(s,p,tin,6,.02,0,-1,raised).ok;
    };
    True("2 cm either way",ok(.019,nullptr) && ok(-.019,nullptr) && !ok(.025,nullptr) && !ok(-.025,nullptr));
    True("no raised stake, no allowance",!ok(.025,&none));
    True("a raised mark is allowed up to 3 cm",ok(.029,&all) && !ok(.031,&all) && !ok(-.021,&all));
}
// DT-0442. Two bends too close for the crown to return between them.
static void RoughJoinTests() {
    puts("-- rough between close bends");
    struct Case { const char* name; double first, second; bool same; };
    for (const auto& c : {Case{"S-bend",6,6,false},Case{"S-bend onto a weak bank",6,1,false},Case{"two bends the same way",6,6,true}})
    for (const double gap : {38.,44.}) {
        puts(c.name);
        const double x=80+.8*gap, z=.6*gap;
        auto f=c.same ? Road({{0,0,10},{80,0,10},{x,z,10},{x+22.4,z+76.8,10}},3,25) : Road({{0,0,10},{80,0,10},{x,z,10},{x+80,z,10}},3,25);
        const auto finish=Surface(f,{c.first,c.second},10);
        f.rough=true;
        const auto rough=Surface(f,{c.first,c.second},10);
        const auto &a=finish.cv[0], &b=finish.cv[1];
        True("the crown runouts meet, the banks do not",a.sLevelOut<b.sLevelIn &&
             a.sLevelOut+bank::CrownRunout(a,finish.crown)>b.sLevelIn-bank::CrownRunout(b,finish.crown));
        const double from=(a.sPC+a.sPT)/2, to=(b.sPC+b.sPT)/2;
        double lift=0, off=0, step=0, gone=1e9, last=bank::Cross(rough,from);
        for (double st=from;st<=to;st+=.01) {
            const auto top=bank::LanesAt(finish,st);
            const double q=bank::Cross(rough,st);
            lift=std::max(lift,bank::RoughLift(rough,st));
            if (top.left==top.right) off=std::max(off,std::abs(q-top.left));
            step=std::max(step,std::abs(q-last)); last=q;
            for (double across : {-3.,0.,3.}) gone=std::min(gone,bank::RoughLift(rough,st)+q*across-bank::Rise(finish,st,across));
        }
        True("no hump where the finish is one plane",lift<1e-9 && off<1e-9);
        True("no step",step<1e-3);
        True("never below the finish",gone>-1e-9);
    }
    // With room between the bends, and on every finished road, the cross-slope is what it was.
    for (const bool rough : {false,true}) {
        auto f=Road({{0,0,10},{60,0,10},{160,100,10},{260,100,10}},2); f.rough=rough;
        const auto s=Surface(f,{6,6});
        bool same=true;
        for (double st=0;st<=s.total;st+=.1) same&=bank::Cross(s,st)==bank::CurveCross(s,st);
        True("a long straight is unchanged",same);
    }
    const auto s=Surface(Road({{0,0,10},{80,0,10},{110.4,22.8,10},{190.4,22.8,10}},3,25),{6,6},10);
    bool same=true;
    for (double st=0;st<=s.total;st+=.1) same&=bank::Cross(s,st)==bank::CurveCross(s,st);
    True("Finished between close bends is unchanged",same);
}
// Two roads meeting end to end at (40, 0), each with its own crown and point order.
static independent::Project TwoRoads(double first, double second, bool flipFirst, bool flipSecond) {
    independent::Project p;
    p.Create(0,false); p.Create(1,false);
    p.features[0].pts = Road({{0,0,10},{20,0,10},{40,0,10}}, 0).pts;
    p.features[1].pts = Road({{45,0,10},{60,0,10},{80,0,10}}, 0).pts;
    for (auto& q : p.features[1].pts) q.id += 3;
    p.nextId = 7;
    if (flipFirst) std::reverse(p.features[0].pts.begin(), p.features[0].pts.end());
    if (flipSecond) std::reverse(p.features[1].pts.begin(), p.features[1].pts.end());
    p.features[0].crown = first; p.features[1].crown = second;
    return p;
}
static void EditSafetyTests() {
    using Mode = stake::FallMode;
    using E = mapview::MapEvent;
    independent::Options opt; independent::Ref selected; std::string error;
    puts("-- connect");
    for (const bool a : {false, true}) for (const bool b : {false, true}) for (const bool swap : {false, true}) {
        E join{E::PathConnect};
        join.refs = swap ? std::vector<independent::Ref>{{1,4},{0,3}} : std::vector<independent::Ref>{{0,3},{1,4}};
        for (const double crown : {0., 2.}) {
            auto p = TwoRoads(crown, 2 - crown, a, b);
            const auto before = independent::Encode(p);
            True("different crowns are refused", !independent::PathEdit(p, join, selected, opt, error) && error.find("same crown") != std::string::npos);
            True("and nothing changes", independent::Encode(p) == before);
        }
        auto p = TwoRoads(2, 2, a, b);
        p.features[0].rough=true;
        const auto mixed = independent::Encode(p);
        True("different stages refused without edits", !independent::PathEdit(p,join,selected,opt,error) &&
             error.find("same stage")!=std::string::npos && independent::Encode(p)==mixed);
        p.features[0].rough=false;
        stake::SetFall(p.features[1].falls, 4, 5, {Mode::Right,3});
        True("equal crowns connect", independent::PathEdit(p, join, selected, opt, error) && p.features.size() == 1 &&
             p.features[0].pts.size() == 6 && p.features[0].crown == 2 && independent::Validate(p));
        True("a leg keeps its plane", stake::LegFall(p.features[0].falls, 4, 5) == stake::Fall{Mode::Right,3});
    }
    for (const bool lone : {false, true}) {   // a single point has no surface to protect
        auto p = TwoRoads(lone ? 0 : 2, lone ? 2 : 0, false, false);
        if (lone) p.features[0].pts.erase(p.features[0].pts.begin(), p.features[0].pts.end()-1);
        else p.features[1].pts.resize(1);
        E join{E::PathConnect}; join.refs = {{0,3},{1,4}};
        True("a lone point takes the road's crown", independent::PathEdit(p, join, selected, opt, error) && p.features[0].crown == 2);
        for (const bool rough : {false, true}) {   // and its stage, whichever one the point had
            auto q = TwoRoads(lone ? 0 : 2, lone ? 2 : 0, false, false);
            auto &point = q.features[lone ? 0 : 1], &road = q.features[lone ? 1 : 0];
            if (lone) point.pts.erase(point.pts.begin(), point.pts.end()-1);
            else point.pts.resize(1);
            road.rough = rough; point.rough = !rough;
            True("a lone point takes the road's stage", independent::PathEdit(q, join, selected, opt, error) && q.features.size() == 1 &&
                 q.features[0].rough == rough && q.features[0].crown == 2 && independent::Validate(q));
        }
    }
    puts("-- curve points");
    {
        independent::Project p;
        auto& road = p.Create(0,false);
        road.pts = Road({{0,0,10},{100,0,10},{100,100,10}}, 0).pts; p.nextId = 4;
        road.crown = 2; road.rough=true;
        stake::SetFall(road.falls, 1, 2, {Mode::Right,3});
        const auto view = independent::Design(p);
        const auto line = align::Build(view.f[0], 0, [](const stake::P& q) { return q.r; }, 5);
        opt.alignment = &line;
        E copy{E::PlaceCurveSticks}; copy.refs = {{0,1}};
        True("copies", independent::Change(p, view, copy, selected, opt, error) && p.features.size() == 2);
        const auto& to = p.features.back();
        True("the copy keeps the stage and crown", to.rough && to.crown == 2 && p.features.front().crown == 2);
        True("its first straight keeps the crossfall", to.pts.size() > 3 &&
             stake::LegFall(to.falls, to.pts[0].id, to.pts[1].id) == stake::Fall{Mode::Right,3});
        True("the bend and the other straight have none", to.falls.size() == 1 && independent::Validate(p, &error));
        opt.alignment = nullptr;
    }
    puts("-- no room for a crossfall");
    {
        auto f = Road({{0,0,10},{60,0,10},{90,30,10},{150,30,10}}, 2);
        const auto natural = Surface(f, {6,6});
        stake::SetFall(f.falls, 1, 2, {Mode::Left,2});
        stake::SetFall(f.falls, 2, 3, {Mode::Left,2});
        const auto s = Surface(f, {6,6});
        True("the short leg is reported, either way round", s.FallSkipped(2,3) && s.FallSkipped(3,2));
        True("the long one is not", !s.FallSkipped(1,2) && s.skippedFalls.size() == 1 && s.falls.size() == 1);
        const double mid = (s.cv[0].sPT + s.cv[1].sPC) / 2;
        Near("the short leg keeps its banking", bank::Rise(s, mid, 3), bank::Rise(natural, mid, 3));
        stake::Design d; d.f = {f};
        validate::Input in; in.design = &d; in.settings.independent = true;
        in.fallSkipped = [&](size_t, uint32_t a, uint32_t b) { return s.FallSkipped(a, b); };
        const auto report = validate::Check(in);
        const auto hit = std::find_if(report.findings.begin(), report.findings.end(), [](const auto& x) { return x.code == "fall-no-room"; });
        True("Check design names the leg", hit != report.findings.end() && hit->refs.size() == 2 && hit->refs[0].id == 2 && hit->refs[1].id == 3);
        stake::SetFall(d.f[0].falls, 2, 3, {});
        True("and is quiet without it", !validate::Check(in).Has("fall-no-room"));
        True("room again without the banks", Surface(f, {0,0}).skippedFalls.empty());
    }
    puts("-- a blade astride the crown");
    auto run = [](const stake::Feature& f) {
        trial::Run r{}; r.road = Surface(f, {}, 20, {bank::Width(8)}); r.road.halfWidth = 4; r.tipAllowance = 2.22; return r;
    };
    auto blade = [](double z, double y, double slope, bool turned) {
        trial::Edge e{}; e.x = 30; e.y = y; e.z = z; e.width = 7.4f;
        const double flat = 1 / std::hypot(1., slope), way = turned ? -1 : 1;
        e.dz = float(way * flat); e.dy = float(way * flat * slope); return e;
    };
    for (const double pct : {2., 5.}) for (const double z : {-1.85, 1.85, .6}) for (const bool turned : {false, true}) for (const bool leg : {false, true}) {
        auto f = Road({{0,0,10},{60,0,10}}, leg ? 0 : pct);
        if (leg) stake::SetFall(f.falls, 1, 2, {Mode::Crown,pct});
        auto r = run(f);
        const double c = pct / 100, d = std::fabs(z), a = 3.7, want = c * (d - d*d/a);
        trial::Errors err{};
        auto e = blade(z, 10, 0, turned);
        True("sample", trial::Sample(r, e, 0, &err));
        Near("the crown stands this far above the blade's line", trial::CrownRaise(r, e, err), want, 2e-5);
        // the same place, higher and tilted, asks for the same raise: no feedback
        e = blade(z, 10.4, .05, turned);
        trial::Sample(r, e, 0, &err);
        Near("whatever the blade is doing now", trial::CrownRaise(r, e, err), want, 1e-4);
        // on its raised line no part is below design, and it touches the crown
        e = blade(z, 10 - c*d + want, (z > 0 ? -1 : 1) * c*d/a, turned);
        double least = 1e9, y;
        for (int i = -100; i <= 100; ++i) {
            const double arm = a * i / 100;
            if (trial::Target(r, e.x + arm*e.dx, e.z + arm*e.dz, &y)) least = std::min(least, e.y + arm*e.dy - y);
        }
        True("nothing is cut below design", least > -1e-4);
        Near("the bucket limiter sees the crown", trial::CrownGap(r, e), 0, 1e-4);
        r.workingOffset = 1.5; e = blade(z, 11.5, 0, turned);
        trial::Sample(r, e, 0, &err);
        Near("a working offset changes nothing", trial::CrownRaise(r, e, err), want, 2e-5);
    }
    for (const auto mode : {Mode::Automatic, Mode::Right, Mode::Level}) {
        auto f = Road({{0,0,10},{60,0,10}}, mode == Mode::Level ? 2 : 0);
        stake::SetFall(f.falls, 1, 2, {mode, mode == Mode::Right ? 3. : 0.});
        const auto r = run(f); const auto e = blade(1.85, 10.2, .03, false);
        trial::Errors err{}; trial::Sample(r, e, 0, &err);
        True("one plane asks for exactly nothing", trial::CrownRaise(r, e, err) == 0 && std::isinf(trial::CrownGap(r, e)));
    }
    {
        const auto r = run(Road({{0,0,10},{60,0,10}}, 2)); trial::Errors err{};
        const auto lane = blade(3.9, 10, 0, false), top = blade(0, 10, 0, false);
        True("nothing in one lane", !trial::Sample(r, lane, 0, &err) || trial::CrownRaise(r, lane, err) == 0);
        True("nothing centred on the crown", trial::Sample(r, top, 0, &err) && trial::CrownRaise(r, top, err) == 0);
    }
}
int main() {
    RoughTests();
    RoughPadTests();
    RoughJoinTests();
    CrossfallTests();
    EditSafetyTests();
    const auto line = Road({{0,0,10},{60,0,10}}, 2);
    {   // straight road
        const auto s = Surface(line);
        double y;
        True("height on the line", bank::Height(s, 30, 0, &y)); Near("the survey line keeps its height", y, 10);
        bank::Height(s, 30, 3, &y); Near("one lane falls 2%", y, 9.94);
        bank::Height(s, 30, -3, &y); Near("the other falls 2%", y, 9.94);
        bank::Edge l, r, m;
        bank::Edges(s, 30, 3, &l, &r);
        Near("left edge", l.y, 9.94); Near("right edge", r.y, 9.94);
        bank::Across(s, 30, 3, .5, &m); Near("across: the middle is the high point", m.y, 10);
        bank::Across(s, 30, 3, .25, &m); Near("across: half a lane out", m.y, 9.97);
        double h, gx, gz;
        bank::HeightGrad(s, 30, 2, &h, &gx, &gz); Near("a blade in one lane tilts with it", gz, -.02, 1e-9);
        bank::HeightGrad(s, 30, -2, &h, &gx, &gz); Near("and the other way in the other lane", gz, .02, 1e-9);
        const auto hit = edgesnap::Nearest({s}, 3, 30, 4, 5);
        True("edge snap", hit.ok); Near("edge snap lands on the fallen edge", hit.y, 9.94);
    }
    {   // a wider side keeps the crown on the survey line
        const auto s = Surface(line, {}, 20, {bank::Sides(3, 8)});
        bank::Edge l, r, m;
        bank::Edges(s, 30, bank::WidthAt(s, 30, 6) * .5, &l, &r);
        Near("narrow edge", l.y, 9.94); Near("wide edge falls further", r.y, 9.84);
        const double half = bank::WidthAt(s, 30, 6) * .5;
        bank::Across(s, 30, half, bank::LaneLine(s, 30, half), &m);
        Near("the lanes meet on the survey line", m.z, 0); Near("at its height", m.y, 10);
    }
    const auto bend = Road({{0,0,10},{100,0,10},{100,100,10}}, 2);
    for (const bool mirrored : {false, true}) {
        auto f = bend;
        if (mirrored) for (auto& p : f.pts) p.z = -p.z;
        const auto s = Surface(f, {6});
        const auto& c = s.cv.front();
        // the outside lane's rise away from the turn, and the inside lane's fall toward it
        auto outside = [&](double st) { const auto a = bank::LanesAt(s, st); return c.turn < 0 ? a.left : -a.right; };
        auto inside = [&](double st) { const auto a = bank::LanesAt(s, st); return c.turn < 0 ? a.right : -a.left; };
        printf("-- %s turn\n", mirrored ? "mirrored" : "first");
        Near("before the roll: crown outside", outside(c.sLevelIn - 7), -.02);
        Near("before the roll: crown inside", inside(c.sLevelIn - 7), .02);
        Near("the roll starts a third of the runoff early", outside(c.sLevelIn - 20 / 3. / 2), -.01);
        Near("the outside lane passes level", outside(c.sLevelIn), 0);
        Near("the inside lane still has the crown", inside(c.sLevelIn), .02);
        Near("both lanes at 3% halfway", outside(c.sLevelIn + 10), .03); Near("one plane from there", inside(c.sLevelIn + 10), .03);
        const double mid = (c.sPC + c.sPT) / 2;
        Near("full bank outside", outside(mid), .06); Near("full bank inside", inside(mid), .06);
        Near("crown again after the bend", outside(c.sLevelOut + 7), -.02);
        True("no step anywhere", Jump(s) < 1e-4);
    }
    {   // banks weaker than the crown
        const auto s = Surface(bend, {1});
        const auto& c = s.cv.front();
        const auto a = bank::LanesAt(s, (c.sPC + c.sPT) / 2);
        Near("weak bank: outside lane at the bank", c.turn < 0 ? a.left : -a.right, .01);
        Near("weak bank: inside lane keeps the crown", c.turn < 0 ? a.right : -a.left, .02);
        True("weak bank: no step", Jump(s) < 1e-4);
        const auto flat = Surface(bend, {0});
        const auto b = bank::LanesAt(flat, (flat.cv.front().sPC + flat.cv.front().sPT) / 2);
        Near("a level bend keeps the crown, left", b.left, -.02); Near("a level bend keeps the crown, right", b.right, .02);
    }
    {   // an S-bend with no room for a crown between
        const auto s = Surface(Road({{0,0,10},{60,0,10},{90,30,10},{150,30,10}}, 2), {6, 6});
        True("two bends", s.cv.size() == 2 && s.cv[0].turn != s.cv[1].turn);
        const double mid = (s.cv[0].sPT + s.cv[1].sPC) / 2;
        const auto a = bank::LanesAt(s, mid);
        Near("an S-bend rolls as one plane", a.left, a.right, 1e-9);
        Near("through level halfway", a.left, 0, 1e-6);
        True("S-bend: no step", Jump(s) < 1e-3);
        const auto far_ = Surface(Road({{0,0,10},{60,0,10},{160,100,10},{260,100,10}}, 2), {6, 6});
        const auto b = bank::LanesAt(far_, (far_.cv[0].sPT + far_.cv[1].sPC) / 2);
        Near("a long straight between bends is crowned again", b.left, -.02); Near("on both sides", b.right, .02);
        const auto jump = Surface(bend, {6}, 0);
        const auto& c = jump.cv.front();
        const auto in = bank::LanesAt(jump, c.sPC + .1), before = bank::LanesAt(jump, c.sPC - .1);
        Near("no runoff: crown up to the curve", before.left, -.02); True("no runoff: bank from its start", in.left == in.right);
    }
    {   // a loop is continuous across its seam
        auto f = Road({{0,0,10},{80,0,10},{80,60,10},{0,60,10}}, 2, 15); f.closed = true;
        const auto s = Surface(f, {6, 6, 6, 6});
        const auto a = bank::LanesAt(s, 1e-4), b = bank::LanesAt(s, s.total - 1e-4);
        True("loop", s.closed); Near("seam, left lane", a.left, b.left, 1e-4); Near("seam, right lane", a.right, b.right, 1e-4);
        True("loop: no step", Jump(s) < 1e-3);
    }
    {   // without a crown nothing moves, to the last bit
        for (const auto& banks : {std::vector<double>{6, 6}, std::vector<double>{0, 3}, std::vector<double>{0, 0}}) {
            const auto s = Surface(Road({{0,0,10},{60,0,11},{90,30,12},{150,30,10}}, 0), banks);
            bool same = true;
            for (double st = 0; st <= s.total; st += .37) {
                const double q = bank::Cross(s, st);
                const auto a = bank::LanesAt(s, st);
                bank::Edge l, r; double x, z, y, tx, tz;
                bank::Edges(s, st, 3, &l, &r); bank::At(s, st, &x, &z, &y, &tx, &tz);
                same = same && a.left == q && a.right == q && l.y == y + q * 3 && r.y == y - q * 3;
            }
            True("crown 0: every lane slope and edge is the old one", same);
        }
    }
    {   // quantities and dig passes
        stake::Design d; d.f = {line};
        const auto s = Surface(line, {}, 20, {bank::Width(6)});
        const auto view = proj::Build(d, {s});
        double y; std::string on;
        True("cut and fill", proj::Elevation(view, 30, 2, 3, &y, &on)); Near("cut and fill uses the lane", y, 9.96);
        trial::Run run; run.road = s; run.road.halfWidth = 3;
        dig::Scan scan;
        for (int i = 0; i < 100000 && !scan.done && !scan.failed; ++i)
            scan.Advance(run, [](float, float, float* g) { *g = 10; return true; });
        True("dig pass scan finishes", scan.done && !scan.failed); Near("deepest cut is at the edges", scan.maxCut, .06, 1e-5);
    }
    {   // project files, edits and bakes
        independent::Project p;
        auto& f = p.Create(0, false);
        f.pts = Road({{0,0,10},{20,0,10},{40,0,10},{60,0,10}}, 0).pts; p.nextId = 5;
        const auto plain = independent::Encode(p);
        True("no crown keeps the old file version", independent::ProjectVersion(p) == 3 && plain.starts_with("SDPROJECT 3 "));
        using E = mapview::MapEvent;
        std::string error; independent::Ref selected; independent::Options opt;
        auto set = [&](double deg) { E e{E::RoadCrown}; e.refs = {{0,2}}; e.x = deg; return independent::PathEdit(p, e, selected, opt, error); };
        E percent{E::RoadCrown}; percent.refs={{0,2}}; percent.slopePercent=true;
        auto setPct=[&](double value) {
            percent.x=value;
            return independent::PathEdit(p,percent,selected,opt,error);
        };
        True("2 percent entered directly",setPct(2) && p.features[0].crown==2);
        const auto original=independent::Encode(p);
        readout::bankPercent=true;
        Near("percent display",readout::Slope(p.features[0].crown),2);
        readout::bankPercent=false;
        Near("degree display",readout::Slope(p.features[0].crown),1.145762838);
        True("unit switch never edits stored slope",original==independent::Encode(p));
        True("percent upper limit",setPct(bank::kMaxCrownPct) && !setPct(bank::kMaxCrownPct+.00001));
        True("rounded displayed max crown maps to exact limit",
             setPct(17.6327) && p.features[0].crown == bank::kMaxCrownPct && !setPct(17.6328));
        {
            E fall{E::LegCrossfall}; fall.refs = {{0,1},{0,2}}; fall.fallMode = stake::FallMode::Right;
            fall.slopePercent = true; fall.x = 17.6327;
            True("rounded displayed max leg fall maps to exact limit",
                 independent::PathEdit(p, fall, selected, opt, error) &&
                 stake::LegFall(p.features[0].falls, 1, 2).pct == bank::kMaxCrownPct);
            fall.x = 17.6328;
            True("leg fall above rounded max is refused", !independent::PathEdit(p, fall, selected, opt, error));
            auto rawCrown = p; rawCrown.features[0].crown = 17.6327;
            True("persisted validation still rejects raw 17.6327 crown", !independent::Validate(rawCrown));
            auto rawFall = p; stake::SetFall(rawFall.features[0].falls, 1, 2, {stake::FallMode::Right, 17.6327});
            True("persisted validation still rejects raw 17.6327 fall", !independent::Validate(rawFall));
            p.features[0].falls.clear();
        }
        True("invalid percent",!setPct(-1) && !setPct(NAN) && !setPct(INFINITY));
        True("zero removes crown",setPct(0) && independent::Encode(p)==plain);
        True("set 1.15 degrees", set(1.15)); Near("stored as a slope", p.features[0].crown, 2.00738, 1e-4);
        True("version 13", independent::ProjectVersion(p) == 13);
        independent::Project back;
        True("save and load", independent::Decode(independent::Encode(p), &back, &error) && back.features[0].crown == p.features[0].crown);
        True("refuses more than 10", !set(10.5)); True("refuses a dip", !set(-1)); True("refuses nonsense", !set(NAN)); True("takes 10", set(10));
        set(1.15);
        const double crown = p.features[0].crown;
        E cut{E::PathBreak}; cut.refs = {{0,2},{0,3}};
        auto split = p;
        True("split", independent::PathEdit(split, cut, selected, opt, error) && split.features.size() == 2);
        True("both halves keep the crown", split.features[0].crown == crown && split.features[1].crown == crown);
        auto locked = p; locked.locks.insert(p.features[0].elementId);
        auto edited = locked; edited.features[0].crown = 0;
        True("a locked road keeps its crown", !independent::LocksPreserved(locked, edited));
        independent::Project other; independent::AppendProject(other, p, error);
        True("import keeps the crown", other.features.size() == 1 && other.features[0].crown == crown);
        auto pad = p; pad.features[0].pad = true;
        True("a pad cannot have one", !independent::Validate(pad));
        bake::Options o; o.width = 6;
        True("edge pairs alone never plant a crowned road flat", !bake::Bake(Surface(line), o).ok);
        True("back to level restores the old file", set(0) && independent::Encode(p) == plain);
    }
    {   // baking: a third row of stakes on the crown
        const auto flat = Bakes("straight", Surface(line), 6);
        True("a straight needs six", flat.size() == 6);
        if (flat.size() == 6) {
            Near("right edge", flat[0].y, 9.94, 1e-6); Near("left edge", flat[1].y, 9.94, 1e-6); Near("crown", flat[2].y, 10, 1e-6);
            Near("the crown stake is on the line", flat[2].z, 0);
            stake::Feature strip; std::string why;
            road_strip::Build(Surface(line), 6, &strip, &why);
            bake::Tin over; over.oneLoop = true; over.tri = {{0,3,4},{0,4,1}};
            True("faces from edge to edge are refused", !road_strip::NativeStripFits(strip, flat, over) && !bake_sections::Covered({flat, over}));
            True("a missing lane is refused", !road_strip::NativeStripFits(strip, flat, {{{0,3,5},{0,5,2}}, true}));
        }
        for (double bank : {6., 0., 1.}) for (bool mirrored : {false, true}) {
            auto f = bend;
            if (mirrored) for (auto& p : f.pts) p.z = -p.z;
            char what[64]; snprintf(what, sizeof what, "%.0f%% bend%s", bank, mirrored ? ", mirrored" : "");
            Bakes(what, Surface(f, {bank}), 6);
        }
        Bakes("S-bend", Surface(Road({{0,0,10},{60,0,10},{90,30,10},{150,30,10}}, 2), {4, 4}), 6);
        Bakes("off the axes", Surface(Road({{113.7,-48.3,10},{171.9,-11.2,12},{240.1,-63.8,11}}, 3), {5}), 7);
        Bakes("one side wider", Surface(line, {}, 20, {bank::Sides(3, 8)}), 6);
        // a corner too sharp for a curve gets a mitre
        const auto corner = Surface(Road({{0,0,10},{30,0,10},{58,8,10}}, 2, 0), {});
        bank::Edge l, r;
        if (corner.cv.empty()) {
            True("mitre", bake::EdgePair(corner, corner.el[0].len, 3, &l, &r));
            Near("mitre keeps the fall, left", l.y, 9.94); Near("mitre keeps the fall, right", r.y, 9.94);
        }
        Bakes("corner", corner, 6);
        std::vector<bake::Pt> stakes; stake::Feature strip; std::string why;
        True("a lane narrower than the stake gap is refused",
             road_strip::Build(Surface(line, {}, 20, {bank::Sides(.4, 5)}), 5.4, &strip, &why) && !stake_convert::NativePadPoints(strip, .5, stakes, why));

        // capacity: 85 stations a colour, then the road divides
        auto wavy = [&](int count, double crown) {
            stake::Feature f; f.crown = crown;
            for (int i = 0; i < count; ++i) { stake::P p{4. * i, 0, 10 + .1 * (i % 2)}; p.id = uint32_t(i + 1); f.pts.push_back(p); }
            return Surface(f);
        };
        for (int n : {85, 86, 168, 169}) {
            const auto s = wavy(n, 2);
            road_strip::FitFailure fit;
            True("long strip", road_strip::Build(s, 6, &strip, &why));
            const bool one = road_strip::NativePairs(strip, .5, stakes, &fit);
            True("one colour holds 85 stations", one == (n <= 85) && (one || fit.required == size_t(3 * n)));
            True("all colours", road_strip::NativePairs(strip, .5, stakes, nullptr, 1024) && stakes.size() == size_t(3 * n));
            const size_t needed = n <= 85 ? 1 : n <= 168 ? 2 : 3;
            const auto plan = bake_sections::Divide(s, 6, stakes, .5, {}, 8);
            if (!plan.error.empty()) puts(plan.error.c_str());
            True("divides into the fewest colours", plan.pads.size() == needed);
            True("not into fewer", bake_sections::Divide(s, 6, stakes, .5, {}, needed - 1).pads.empty());
            std::vector<gap::Pt> used; bool apart = true;
            for (const auto& pad : plan.pads) {
                True("each pad has whole stations and both lanes", pad.points.size() <= 256 && pad.points.size() % 3 == 0 && bake_sections::Covered(pad));
                for (const auto& p : pad.points) { apart = apart && gap::TooClose(used, .5, p.x, p.z) < 0; used.push_back({p.x, p.z}); }
            }
            True("stakes keep their gap across the joins", apart && used.size() == 3 * size_t(n) + 6 * (needed - 1));
        }

        // S&D pads baked from a crowned road, saved and loaded
        independent::Project p; std::string error;
        True("strip", road_strip::Build(Surface(bend, {6}), 6, &strip, &error));
        strip.area = 0; strip.elementId = p.nextElementId++;
        for (auto& q : strip.pts) q.id = p.nextId++;
        p.features.push_back(strip);
        auto text = independent::Encode(p);
        True("version 13", text.starts_with("SDPROJECT 13 "));
        independent::Project back;
        True("loads with its crown row", independent::Decode(text, &back, &error) && back.features[0].tri == strip.tri &&
             back.features[0].ring == strip.ring && road_strip::Crowned(back.features[0]));
        double y; bank::Where w;
        const auto crowned = Surface(bend, {6});
        True("on top of it", stake::PadTop(independent::Design(back).f[0], 20, 2, &y)); double want; bank::Height(crowned, 20, 2, &want, &w);
        Near("the pad has the lane's height", y, want, 1e-6);
        auto bad = p; bad.features[0].pts.pop_back(); True("a missing crown point is refused", !independent::Validate(bad));
        bad = p; bad.features[0].ring = 0; True("a lost outline count is refused", !independent::Validate(bad));
        bad = p; std::swap(bad.features[0].pts[strip.ring], bad.features[0].pts[strip.ring + 1]); True("a shuffled crown is refused", !independent::Validate(bad));

        True("no crown: the strip has only its edges", road_strip::Build(Surface(Road({{0,0,10},{60,0,10}}, 0)), 6, &strip, &why) &&
             strip.pts.size() == 4 && strip.ring == 4 && strip.tri.size() == 2 && !road_strip::Crowned(strip));
        True("no crown: two stakes a station", road_strip::NativePairs(strip, .5, stakes) && stakes.size() == 4 && bake::Rows(stakes) == 2);
    }
    {   // check design
        stake::Design d; d.f = {bend};
        validate::Input in; in.design = &d; in.settings.independent = true;
        double radius = 15;
        in.bendRadius = [&](size_t, size_t) { return radius; };
        in.bendCrown = [](size_t, size_t) { return bank::RMinCrowned(0, .02); };
        Near("a kept crown needs about 20 m at 20 km/h", bank::RMinCrowned(0, .02), 400 / (127 * .16));
        True("tight crowned bend is flagged", validate::Check(in).Has("crown-tight"));
        radius = 25; True("a wider one is not", !validate::Check(in).Has("crown-tight"));
    }
    printf("%d failures\n", g_fail);
    return g_fail != 0;
}
