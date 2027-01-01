// Issue #45: S&D points <-> game stake colours (stake_convert.h, independent::FromStakeShare).
#include "../src/stake_convert.h"
#include "../src/independent_share.h"
#include "../src/independent_fork.h"
#include <cassert>
#include <cstdio>

using independent::Project;
using stake_convert::Pick;
using stake_convert::Plan;

static stake::P point(Project& p, double x, double z, double y = 10) {
    return {x, z, y, 0, p.nextId++};
}
static size_t Count(const stake::Share& s, int colour) {
    size_t n = 0;
    for (const auto& k : s.sticks) n += k.colour == colour;
    return n;
}

static void RoadAndPad() {
    Project p;
    p.features.reserve(16);   // keep element references valid
    auto& road = p.Create(0, false);
    road.name = "Haul";
    road.pts = {point(p, 0, 0, 10), point(p, 20, 0, 11), point(p, 40, 5, 12)};
    road.pts[1].r = 25; road.pts[1].b = 4; road.pts[2].grade = 3;
    auto& pad = p.Create(1, true);
    pad.pts = {point(p, 100, 0, 5), point(p, 110, 0, 5), point(p, 110, 10, 6), point(p, 100, 10, 6)};
    const uint32_t r = road.elementId, q = pad.elementId;
    Plan plan;
    std::string error;
    assert(stake_convert::ToNative(p, {{r, 3}, {q, 1}}, 0, {}, .5, plan, error));
    assert(error.empty() && plan.points == 7 && plan.notes.empty());
    // Sticks are grouped by colour; roads keep their bend settings.
    assert(plan.share.sticks.front().colour == 1 && Count(plan.share, 1) == 4 && Count(plan.share, 3) == 3);
    for (const auto& k : plan.share.sticks) assert(k.road == (k.colour == 3));
    const auto& bend = plan.share.sticks[5];
    assert(bend.x == 20 && bend.r == 25 && bend.b == 4 && plan.share.sticks[6].grade == 3);
    assert(!plan.share.manualPath[3] && !plan.share.loop[3]);

    // Back again: the share becomes two elements with the same points.
    Project back;
    assert(independent::FromStakeShare(plan.share, back, error));
    assert(back.features.size() == 2);
    for (const auto& f : back.features) {
        if (f.pad) assert(f.pts.size() == 4 && f.name == "Blue");
        else {
            assert(f.name == "Green" && f.pts.size() == 3);
            assert(f.pts[1].r == 25 && f.pts[1].b == 4 && f.pts[2].grade == 3);
        }
    }
}

// LiveShare(0xff) without the runtime: every native point in design order.
static stake::Share Live(const stake::Design& d) {
    stake::Share s;
    for (const auto& f : d.f) {
        if (f.area < 0 || f.area > 7) continue;
        if (!f.pad && f.closed && !s.manualPath[f.area]) s.loop[f.area] = true;
        for (const auto& q : f.pts) {
            stake::ShareStick k;
            k.colour = f.area; k.road = !f.pad; k.x = q.x; k.z = q.z; k.y = q.y;
            s.sticks.push_back(k);
        }
    }
    return s;
}

static void SelectedStakes() {
    using Refs = std::vector<selection::StickRef>;
    auto native = [](int area, bool pad, std::vector<stake::P> pts) {
        stake::Feature f;
        f.area = area; f.pad = pad; f.pts = std::move(pts);
        for (size_t i = 0; i < f.pts.size(); ++i) f.pts[i].n = int(i+1);
        return f;
    };
    stake::Design d;
    // Two manual chains share a colour and IDs repeat between colours. The
    // first chain is in an order the game's own links would change.
    d.f.push_back(native(3, false, {{0,0,10,0,1},{30,0,11,0,2},{10,1,12,0,3},{40,1,13,0,4}}));
    d.f.push_back(native(3, false, {{0,50,20,0,5},{20,50,21,0,6},{40,50,22,0,7}}));
    d.f[1].chain = 1; d.f[1].tieStartId = 2; d.f[1].capEnd = true;
    d.f.push_back(native(3, false, {{0,90,5,0,8},{20,90,5,0,9}}));
    d.f[2].chain = -1; d.f[2].unlinked = true;
    d.f.push_back(native(1, true, {{100,0,5,0,1},{110,0,5,0,2},{110,10,6,0,3},{100,10,6,0,4},{105,5,7,0,5}}));
    stake::ShapePad(d.f[3]);
    d.f.push_back(native(6, false, {{200,0,1,0,1},{220,0,2,0,2},{230,10,3,0,3},{220,20,4,0,4},{200,20,5,0,5}}));
    d.f[4].closed = true;
    auto live = Live(d);
    live.manualPath[3] = true; live.loop[3] = false;
    live.sticks[2].r = 25; live.sticks[2].b = 0; live.sticks[2].grade = 3; live.sticks[2].gradeRadius = 40;

    Project out;
    std::string error = "old";
    auto copy = [&](const Refs& refs) { return independent::FromSelectedStakes(d, live, refs, out, error); };
    auto xs = [&](size_t i) { std::vector<double> v; for (const auto& q : out.features[i].pts) v.push_back(q.x); return v; };

    // Pick order and repeats do not matter. The road order, heights and settings stay.
    assert(copy({{3,7},{1,5},{3,4},{3,3},{1,1},{3,5},{3,2},{1,2},{3,3}}) && error.empty());
    assert(out.features.size() == 3 && out.forks.empty() && out.pads.empty());
    assert(xs(0) == std::vector<double>({30,10,40}) && xs(1) == std::vector<double>({0,40}));
    assert(out.features[0].name == "Green" && out.features[1].name == "Green" && out.features[0].displayColour == -1);
    const auto& bend = out.features[0].pts[1];
    assert(bend.y == 12 && bend.r == 25 && bend.b == 0 && bend.grade == 3 && bend.gradeRadius == 40);
    assert(out.features[0].pts[0].r == 0 && out.features[0].pts[0].b == -1);
    // The tie anchor was picked, but its chain gains no point or connection.
    assert(!out.features[1].tieStartId && !out.features[1].capEnd && !out.features[1].chain);
    const auto& pad = out.features[2];
    assert(pad.pad && pad.name == "Blue" && pad.pts.size() == 3 && !pad.ring && pad.tri.empty());
    assert(pad.pts.back().x == 105 && pad.pts.back().y == 7);
    // The result goes through the existing import path.
    Project dest;
    dest.Create(0, false).pts = {point(dest,0,0), point(dest,5,0)};
    assert(independent::AppendProject(dest, out, error) && dest.features.size() == 4 && dest.features[1].name == "Green");

    // Only a whole loop stays closed. Part of one keeps the stretch through its first stake.
    assert(copy({{6,1},{6,2},{6,3},{6,4},{6,5}}) && out.features.size() == 1 && out.features[0].closed);
    assert(copy({{6,1},{6,2},{6,5}}) && !out.features[0].closed && xs(0) == std::vector<double>({200,200,220}));
    assert(out.features[0].pts[0].y == 5);
    assert(copy({{6,2},{6,3},{6,4}}) && !out.features[0].closed && xs(0) == std::vector<double>({220,230,220}));
    // A closed manual chain is a loop too, though its colour has no loop flag.
    d.f[1].closed = true;
    assert(copy({{3,5},{3,6},{3,7}}) && out.features[0].closed);
    assert(copy({{3,5},{3,6}}) && !out.features[0].closed);
    d.f[1].closed = false;

    // Every refusal leaves the previous result alone, even with a good road picked first.
    const std::string kept = independent::Encode(out);
    auto refused = [&](const Refs& refs, const char* why) {
        error.clear();
        return !copy(refs) && error.find(why) != std::string::npos && independent::Encode(out) == kept;
    };
    const Refs good{{3,1},{3,2}};
    auto with = [&](Refs more) { more.insert(more.begin(), good.begin(), good.end()); return more; };
    assert(!kept.empty() && refused({}, "Select game stakes"));
    assert(refused(with({{3,0}}), "only game stakes") && refused(with({{-1,1}}), "only game stakes"));
    assert(refused(with({{8,1}}), "only game stakes"));
    assert(refused(with({{3,99}}), "changed") && refused(with({{0,1}}), "changed"));
    assert(refused(with({{3,5}}), "at least 2 stakes in each road"));
    assert(refused(with({{1,1},{1,2}}), "at least 3 stakes"));
    assert(refused(with({{1,1},{1,3},{1,5}}), "triangle"));
    assert(refused(with({{3,8},{3,9}}), "not linked"));
    // The share must describe the same stakes as the design.
    const auto fresh = live;
    live.sticks[0].y += .02;
    assert(refused(good, "changed"));
    live = fresh; live.sticks.pop_back();
    assert(refused(good, "changed"));
    live = fresh; live.sticks.push_back(live.sticks.back());
    assert(refused(good, "changed"));
    live = fresh; live.sticks[0].road = false;
    assert(refused(good, "changed"));
    live = fresh; live.loop[6] = false;
    assert(refused(good, "changed"));
    live = fresh; live.sticks[0].b = -5;
    assert(refused(good, "Invalid bend"));
    live = fresh;
    d.f[0].elementId = 1;
    assert(refused(good, "only game stakes"));
    d.f[0].elementId = 0;
    d.f[0].pts[1].id = 1; // A repeated ID cannot name one stake.
    assert(refused({{3,1},{3,3}}, "changed"));
    d.f[0].pts[1].id = 2;
    assert(copy(good) && out.features.size() == 1);
}

static void Refusals() {
    Project p;
    p.features.reserve(16);   // keep element references valid
    auto& road = p.Create(0, false);
    road.pts = {point(p, 0, 0), point(p, 10, 0)};
    const uint32_t r = road.elementId;
    Plan plan;
    std::string error;
    // No picks, nine picks, a shared colour, a locked colour, an unknown element.
    assert(!stake_convert::ToNative(p, {}, 0, {}, .5, plan, error) && !error.empty());
    std::vector<Pick> nine;
    for (int i = 0; i < 9; ++i) nine.push_back({r, i % 8});
    assert(!stake_convert::ToNative(p, nine, 0, {}, .5, plan, error) && error.find("eight") != std::string::npos);
    auto& other = p.Create(1, false);
    other.pts = {point(p, 0, 50), point(p, 10, 50)};
    assert(!stake_convert::ToNative(p, {{r, 2}, {other.elementId, 2}}, 0, {}, .5, plan, error));
    assert(!stake_convert::ToNative(p, {{r, 2}}, 1u << 2, {}, .5, plan, error) && error.find("locked") != std::string::npos);
    assert(!stake_convert::ToNative(p, {{999, 2}}, 0, {}, .5, plan, error));
    assert(!stake_convert::ToNative(p, {{r, 2}, {r, 3}}, 0, {}, .5, plan, error));
    // A stake that stays is too close.
    assert(!stake_convert::ToNative(p, {{r, 2}}, 0, {{10.2, 0}}, .5, plan, error) && error.find("stays") != std::string::npos);
    assert(stake_convert::ToNative(p, {{r, 2}}, 0, {{10.6, 0}}, .5, plan, error));
    // The planner must check the float position sent to the game.
    road.pts[0].x = 65536.0039;
    assert(!stake_convert::ToNative(p, {{r, 2}}, 0, {{65535.50390625, .01}}, .5, plan, error) && error.find("stays") != std::string::npos);
    road.pts[0].x = 0;
    road.pts[0].y = 10000;
    assert(!stake_convert::ToNative(p, {{r, 2}}, 0, {}, .5, plan, error) && error.find("coordinate range") != std::string::npos);
    road.pts[0].y = 10;
    // Points of one element closer than the game's gap.
    auto& tight = p.Create(2, false);
    tight.pts = {point(p, 0, 100), point(p, 0.3, 100)};
    assert(!stake_convert::ToNative(p, {{tight.elementId, 4}}, 0, {}, .5, plan, error));
    // Over 256 points in one colour.
    auto& longRoad = p.Create(3, false);
    for (int i = 0; i < 257; ++i) longRoad.pts.push_back(point(p, i, 200));
    assert(!stake_convert::ToNative(p, {{longRoad.elementId, 5}}, 0, {}, .5, plan, error) && error.find("256") != std::string::npos);
    // A pad needs three points.
    auto& thin = p.Create(4, true);
    thin.pts = {point(p, 0, 300), point(p, 5, 300)};
    assert(!stake_convert::ToNative(p, {{thin.elementId, 6}}, 0, {}, .5, plan, error));
}

static void SharedPointsAndOrder() {
    Project p;
    p.features.reserve(16);   // keep element references valid
    auto& main = p.Create(0, false);
    main.pts = {point(p, 0, 0), point(p, 20, 0), point(p, 40, 0)};
    auto& branch = p.Create(1, false);
    branch.pts = {point(p, 20, 30), point(p, 20, 15), point(p, 20, 0)};   // its tip snapped onto main's middle point
    p.forks.push_back({main.pts[1].id, branch.pts[2].id, 0, 0, .2});
    Plan plan;
    std::string error;
    assert(stake_convert::ToNative(p, {{main.elementId, 0}, {branch.elementId, 1}}, 0, {}, .5, plan, error));
    assert(Count(plan.share, 0) == 3 && Count(plan.share, 1) == 2);   // the shared tip is planted once
    assert(plan.points == 5 && plan.notes.size() >= 2);

    // Coincident in plan, separated in height: neither selection order can drop a road end.
    p.forks.clear();
    branch.pts.back().y += 25;
    for (bool reverse : {false,true}) {
        std::vector<Pick> picks{{main.elementId, 0}, {branch.elementId, 1}};
        if (reverse) std::reverse(picks.begin(), picks.end());
        assert(!stake_convert::ToNative(p, picks, 0, {}, .5, plan, error));
        assert(error.find("different heights") != std::string::npos && plan.share.sticks.empty());
    }
    branch.pts.back().y = main.pts[1].y + 0.0005;
    assert(stake_convert::ToNative(p, {{main.elementId, 0}, {branch.elementId, 1}}, 0, {}, .5, plan, error));

    // A road the game's own links would visit in another order keeps a manual path.
    Project q;
    q.features.reserve(16);   // keep element references valid
    auto& zig = q.Create(0, false);
    zig.pts = {point(q, 0, 0), point(q, 30, 0), point(q, 10, 1), point(q, 40, 1)};
    assert(!stake_convert::GameKeepsOrder(zig.pts));
    assert(stake_convert::ToNative(q, {{zig.elementId, 7}}, 0, {}, .5, plan, error));
    assert(plan.share.manualPath[7] && plan.share.chains.size() == 1 && plan.share.chains[0].idx == std::vector<int>({0, 1, 2, 3}));
    Project back;
    assert(independent::FromStakeShare(plan.share, back, error) && back.features.size() == 1);
    assert(back.features[0].pts[1].x == 30 && back.features[0].pts[2].x == 10);

    // A closed road becomes a game loop.
    Project l;
    l.features.reserve(16);   // keep element references valid
    auto& loop = l.Create(0, false);
    loop.closed = true;
    loop.pts = {point(l, 0, 0), point(l, 20, 0), point(l, 20, 20), point(l, 0, 20)};
    assert(stake_convert::ToNative(l, {{loop.elementId, 2}}, 0, {}, .5, plan, error));
    assert(plan.share.loop[2] && !plan.share.manualPath[2]);
    assert(independent::FromStakeShare(plan.share, back, error) && back.features[0].closed);

    // Stopping early gives the same answer as comparing the whole order.
    unsigned seed = 7;
    auto next = [&](int range) { seed = seed*1103515245u + 12345u; return double((seed >> 16) % unsigned(range)); };
    int kept = 0;
    for (int round = 0; round < 4000; ++round) {
        std::vector<stake::P> r;
        for (int i = 0, count = 3 + round%6; i < count; ++i) r.push_back({i*12 + next(30), next(40), 0});
        const auto order = stake::GameRoadOrder(r);
        bool forward = true, backward = true;
        for (size_t i = 0; i < order.size(); ++i) {
            forward = forward && order[i] == i;
            backward = backward && order[i] == order.size()-1-i;
        }
        assert(stake_convert::GameKeepsOrder(r) == (forward || backward));
        kept += forward || backward;
    }
    assert(kept > 400 && kept < 3600);

    // A reversed road is still in the game's order.
    std::vector<stake::P> rev = {{40, 0, 0}, {20, 0, 0}, {0, 0, 0}};
    assert(stake_convert::GameKeepsOrder(rev));
}

static void BakedStrip() {
    // A two-pair strip already in native spacing plants unchanged.
    Project p;
    p.features.reserve(16);   // keep element references valid
    auto& strip = p.Create(0, true);
    strip.shapedPad = true;
    strip.pts = {point(p, 0, -3), point(p, 30, -3), point(p, 30, 3), point(p, 0, 3)};
    strip.ring = strip.pts.size();
    std::string why;
    assert(road_strip::Mesh(&strip, &why));
    std::vector<bake::Pt> pts;
    assert(stake_convert::NativePadPoints(strip, .5, pts, why) && pts.size() == 4);
    Plan plan;
    assert(stake_convert::ToNative(p, {{strip.elementId, 0}}, 0, {}, .5, plan, why) && plan.points == 4);
    assert(plan.notes.size() == 1 && plan.notes.front().find("bend") == std::string::npos);
}

static void BakeLimits() {
    stake::Feature strip;
    strip.shapedPad=strip.pad=true;
    std::vector<bake::Pt> pts;
    std::vector<stake::P> fault;
    std::string why;
    auto preview=[&]() { return stake_convert::NativePadPoints(strip,.5,pts,why,nullptr,&fault); };
    // A 40 cm control cannot be planted or skipped. Moving the game
    // sample along the next edge fits within 1 cm at the original control.
    strip.pts={{0,-2,0},{.4,-2,.025},{1.2,-2,.025},{1.2,2,.025},{.4,2,.025},{0,2,0}};
    assert(preview() && pts.size()==6 && fault.empty());
    assert(pts[2].x>=.5 && pts[4].x-pts[2].x>=.5 && strip.pts[1].x==.4);
    assert(std::abs(pts[2].y*.4/pts[2].x-.025)<=.01);
    // Sharpening the grade makes the same adjustment unsafe.
    for (auto& p : strip.pts) if (p.x) p.y=1;
    assert(!preview() && fault.size()==2 && fault.front().x==0 && fault.back().x==.4);
    assert(why.find("#1 and #2")!=std::string::npos && why.find("0.50")!=std::string::npos);
    assert(why.find("256")==std::string::npos);
    // Exact game limit and a fit just over it, with every station needed.
    for (int n : {128,129}) {
        strip.pts.clear();
        for (int i=0;i<n;++i) strip.pts.push_back({double(i),-2,double(i%2)});
        for (int i=n;i--;) strip.pts.push_back({double(i),2,double(i%2)});
        if (n==128) assert(preview() && pts.size()==256 && fault.empty() && why.empty());
        else assert(!preview() && fault.empty() && why.find("258")!=std::string::npos &&
            why.find("256")!=std::string::npos);
    }
    strip.shapedPad=false;
    strip.pts={{0,0,0},{5,0,0},{0,.2,0}};
    assert(!preview() && fault.size()==2 && why.find("#1 and #3")!=std::string::npos);
    strip.pts[2].z=.5;
    assert(preview() && fault.empty());

    stake::Feature road;
    road.pts={{0,0,0,1,1},{20,0,0,2,2},{40,0,0,3,3}};
    const auto alignment=align::Build(road,0,[](const auto&){return 10.;},5);
    const auto surface=bank::Make(alignment,0,0);
    auto hint=[&](const std::vector<gap::Pt>& fixed) {
        return stake_convert::SectionHint(road,alignment,surface,6,.5,0,2,fixed);
    };
    assert(hint({}).find("#1 to #2")!=std::string::npos);
    // Never recommend the other half if the remaining end cannot be planted.
    assert(hint({{0,-3},{-.5,-3},{-1,-3}}).empty());
    assert(hint({{20,-3},{19.5,-3},{19,-3},{20.5,-3},{21,-3}}).empty());

    // DT-0442. A Rough hint has to pass the check the preview runs next.
    road.pts={{0,0,10,1,1},{40,0,10,2,2},{80,0,10,3,3},{80,80,12,4,4}};
    road.crown=2;
    for (const bool rough:{false,true}) for (const double runoff:{10.,0.}) {
        road.rough=rough;
        const auto line=align::Build(road,0,[](const auto&){return 20.;},5);
        const auto whole=bank::Make(line,6,runoff);
        const auto text=stake_convert::SectionHint(road,line,whole,6,.5,0,3,{});
        // A bank that jumps in at the curve cannot be certified, so no Rough section may be offered.
        assert(text.empty()==(rough && runoff==0));
        if (text.empty()) continue;
        const size_t from=std::stoul(text.substr(text.find('#')+1)),to=std::stoul(text.substr(text.rfind('#')+1));
        assert(from<to && to<=4);
        auto part=whole;
        bake::Tin tin;
        assert(road_strip::Section(line,part,road.pts[from-1].id,road.pts[to-1].id) && road_strip::Build(part,6,&strip,&why));
        assert(stake_convert::RoadPadPoints(strip,part,6,.5,pts,tin,why));
        assert(text.find("("+std::to_string(pts.size())+" stakes)")!=std::string::npos);
    }
    // The refusal names the cause, not a limit of the closer stakes it also tried.
    road.rough=true;
    const auto jump=bank::Make(align::Build(road,0,[](const auto&){return 20.;},5),6,0);
    auto straight=jump;
    const auto line=align::Build(road,0,[](const auto&){return 20.;},5);
    std::string warning="old";
    bool bank=true;
    bake::Tin tin;
    assert(road_strip::Section(line,straight,1,2) && road_strip::Build(straight,6,&strip,&why));
    assert(!stake_convert::RoadPadPoints(strip,straight,6,.5,pts,tin,why,&warning,&fault,&bank));
    assert(why==rough_bake::kRefusal && pts.empty() && warning.empty() && fault.empty() && !bank);
}

// B007 owner road R02 (BAKE-FIT-11). Point 7's bank rolls in over about 5 m, so the normal twist
// limit needs stakes closer than the game allows.
static void TightBank() {
    stake::Feature road;
    road.pts={{91.710,144.884,7.772,0,1},{68.723,145.911,7.134,0,2},{44.156,144.015,7.766,0,3},{24.881,137.932,8.035,0,4},
        {17.772,125.925,9.307,0,5},{17.219,112.496,7.907,0,6},{11.926,102.148,2.922,0,7},{18.483,80.267,3.869,0,8},
        {43.366,65.811,3.219,0,9},{63.510,63.757,1.467,0,10}};
    road.pts[7].r=18; road.pts[7].b=18.533904; road.pts[7].grade=4;
    const independent::RoadSettings settings;
    std::vector<bake::Pt> pts;
    std::vector<stake::P> fault;
    std::string why;
    bool bank=false;
    align::Alignment alignment;
    bank::Surface whole;
    auto fit=[&](double degrees, size_t from, size_t to) {
        road.pts[6].b=bank::DegToPct(degrees);
        alignment=independent::RoadAlignment(road,0,settings);
        whole=independent::RoadSurface(alignment,settings);
        auto part=whole;
        stake::Feature strip;
        assert(road_strip::Section(alignment,part,road.pts[from].id,road.pts[to].id));
        assert(road_strip::Build(part,settings.width,&strip,&why));
        return stake_convert::NativePadPoints(strip,.5,pts,why,nullptr,&fault,&bank);
    };
    // Largest twist between neighbouring pairs, and the game's own height error across the roll-in.
    auto twist=[&]() {
        double worst=0;
        for (size_t i=0;i+3<pts.size();i+=2)
            worst=std::max(worst,std::abs((pts[i+3].y-pts[i+2].y)-(pts[i+1].y-pts[i].y)));
        return worst;
    };
    auto error=[&]() {
        double worst=0;
        for (const auto& t : bake::PadTin(pts).tri) {
            const auto &a=pts[t[0]], &b=pts[t[1]], &c=pts[t[2]];
            const auto [lo,hi]=std::minmax({a.pair,b.pair,c.pair});
            double y;
            bank::Where at;
            if (hi==lo+1 && bank::Height(whole,(a.x+b.x+c.x)/3,(a.z+b.z+c.z)/3,&y,&at))
                worst=std::max(worst,std::abs(y-(a.y+b.y+c.y)/3));
        }
        return worst;
    };
    assert(fit(6.5,0,9) && twist()<=road_strip::kTwist+1e-6);
    const double usual=error();
    for (size_t i=0;i<road.pts.size();++i) for (size_t j=i+1;j<road.pts.size();++j) {
        assert(fit(10,i,j) && pts.size()<=256 && fault.empty() && !bank && why.empty());
        assert(twist()<=road_strip::kMaxTwist+1e-6);
        for (size_t a=0;a<pts.size();++a) for (size_t b=0;b<a;++b)
            assert(std::hypot(pts[a].x-pts[b].x,pts[a].z-pts[b].z)>=.5);
    }
    assert(fit(10,0,9) && twist()>road_strip::kTwist);
    printf("Tight bank: %zu stakes, twist %.1f cm, centroid error %.1f mm (%.1f mm at 6.5 degrees)\n",
        pts.size(),twist()*100,error()*1000,usual*1000);
    assert(error()<usual+.005);
    // Steeper than any legal spacing can follow: name the bend that owns the bank, not the level point beside it.
    assert(!fit(20,0,9) && bank && fault.size()==2 && pts.empty());
    const auto message=stake_convert::BankLimit(alignment,whole,fault,.5);
    assert(message.find("#6 and #7")!=std::string::npos && message.find("Lower Bank at point #7")!=std::string::npos);
    assert(stake_convert::BankLimit(alignment,whole,{},.5).empty());
    // A steep grade break with no bank is still reported as spacing.
    stake::Feature strip;
    strip.pad=strip.shapedPad=true;
    strip.pts={{0,-2,0},{.4,-2,1},{1.2,-2,1},{1.2,2,1},{.4,2,1},{0,2,0}};
    assert(!stake_convert::NativePadPoints(strip,.5,pts,why,nullptr,&fault,&bank) && !bank && fault.size()==2);
}

static void NotchedPad() {
    Project p;
    auto& pad = p.Create(0, true);
    pad.drawnOutline = true;
    pad.pts = {point(p,0,0), point(p,10,0), point(p,10,4), point(p,4,4), point(p,4,10), point(p,0,10)};
    pad.ring = 6;
    Plan plan;
    std::string why, warning;
    std::vector<bake::Pt> pts;
    assert(stake_convert::NativePadPoints(pad, .5, pts, why, &warning));
    const auto tin = bake::PadTin(pts);
    double nativeArea = 0;
    for (const auto& tri : tin.tri) {
        const auto &a = pts[tri[0]], &b = pts[tri[1]], &c = pts[tri[2]];
        nativeArea += std::abs(outline::Cross(a.x,a.z,b.x,b.z,c.x,c.z)) / 2;
    }
    assert(std::abs(nativeArea - 82) < 1e-8);
    stake::Feature native;
    native.pad = true;
    native.pts = pad.pts;
    stake::ShapePad(native);
    double height;
    assert(stake::PadTop(native, 6, 6, &height));
    assert(warning.find("grade across the notch") != std::string::npos);
    assert(stake_convert::ToNative(p, {{pad.elementId, 0}}, 0, {}, .5, plan, why));
    assert(plan.notes.size() == 1 && plan.notes.front().find(warning) != std::string::npos);
}

static void SelectedBake() {
    Project p;
    p.features.reserve(3);
    auto& road=p.Create(0,false);
    auto& other=p.Create(8,false);
    auto& pad=p.Create(1,true);
    road.displayColour=other.displayColour=4;
    road.pts={point(p,0,0),point(p,10,0),point(p,20,0),point(p,30,0)};
    other.pts={point(p,10,9),point(p,20,9)};
    pad.drawnOutline=true;
    pad.ring=4;
    pad.pts={point(p,0,20),point(p,10,20),point(p,10,30),point(p,0,30),point(p,5,25)};
    stake::Feature output;
    std::string why;
    auto selectedRoad=[&](std::vector<selection::StickRef> refs) {
        return stake_convert::SelectedPoints(p,road.elementId,refs,.5,output,why);
    };
    assert(selectedRoad({{0,road.pts[2].id},{0,road.pts[1].id}}));
    assert(output.pts.size()==2 && output.pts.front().id==road.pts[1].id && output.pts.back().id==road.pts[2].id);
    assert(why.find("Selected points 2 3.")!=std::string::npos);
    assert(!selectedRoad({{0,road.pts[1].id},{8,other.pts[0].id}}) && why.find("one element")!=std::string::npos);
    assert(!selectedRoad({{0,road.pts[0].id},{0,road.pts[2].id}}) && why.find("gap")!=std::string::npos);
    assert(!selectedRoad({{0,road.pts[0].id}}));
    road.pts[2].x=10.25;
    assert(!selectedRoad({{0,road.pts[2].id},{0,road.pts[1].id}}) &&
           why.find("#2 and #3")!=std::string::npos);
    road.pts[2].x=20;
    // A switchback is refused unless the caller can split it. The points stay in order.
    {
        const auto straight=road.pts;
        road.pts={point(p,0,0),point(p,60,0),point(p,60,8),point(p,0,8)};
        std::vector<selection::StickRef> all;
        for (const auto& q : road.pts) all.push_back({0,q.id});
        assert(!selectedRoad(all) && why.find("would reorder")!=std::string::npos);
        bool reordered=false;
        assert(stake_convert::SelectedPoints(p,road.elementId,all,.5,output,why,nullptr,&reordered) && reordered);
        assert(output.pts.size()==4 && output.pts[2].id==road.pts[2].id);
        road.pts=straight;
        assert(stake_convert::SelectedPoints(p,road.elementId,{{0,road.pts[0].id},{0,road.pts[1].id}},.5,output,why,nullptr,&reordered) && !reordered);
    }
    p.locks.insert(road.elementId);
    assert(!selectedRoad({{0,road.pts[0].id},{0,road.pts[1].id}}));
    std::vector<selection::StickRef> boundary;
    for (size_t i=0;i<pad.ring;++i) boundary.push_back({pad.area,pad.pts[i].id});
    assert(stake_convert::SelectedPoints(p,pad.elementId,boundary,.5,output,why));
    assert(output.pts.size()==4 && why.find("interior points are omitted")!=std::string::npos);
    std::vector<bake::Pt> native;
    assert(stake_convert::NativePadPoints(output,.5,native,why) && native.size()==4);
    boundary.back().id=pad.pts.back().id;
    assert(!stake_convert::SelectedPoints(p,pad.elementId,boundary,.5,output,why));
    assert(why.find("every pad boundary")!=std::string::npos);
    assert(road.pts.size()==4 && pad.pts.size()==5 && p.locks.contains(road.elementId));
}

// Copied points have no crown or crossfall. The preview must lead with that, for a whole road or a span.
static void CrossfallLoss() {
    using Mode=stake::FallMode;
    independent::Project p;
    p.Create(0,false); p.Create(1,true);
    auto &road=p.features[0], &pad=p.features[1];
    auto add=[&](auto& f,double x,double z) { stake::P q{x,z,10}; q.id=p.nextId++; f.pts.push_back(q); };
    for (double x : {0.,20.,40.,60.}) add(road,x,0);
    add(pad,0,20); add(pad,20,20); add(pad,20,40);
    stake_convert::Plan plan;
    std::string error,why;
    stake::Feature output;
    const std::string lost="crown or leg crossfall will be lost";
    auto warns=[&] {
        assert(stake_convert::ToNative(p,{{pad.elementId,0},{road.elementId,1}},0,{},.5,plan,error) && plan.points==7);
        return !plan.notes.empty() && plan.notes.front().starts_with(stake_convert::Label(road)) &&
            plan.notes.front().find(lost)!=std::string::npos && plan.notes.front().find("Bake roadway")!=std::string::npos;
    };
    auto span=[&](size_t a,size_t b) {
        std::vector<selection::StickRef> refs;
        for (size_t i=a;i<=b;++i) refs.push_back({0,road.pts[i].id});
        assert(stake_convert::SelectedPoints(p,road.elementId,refs,.5,output,why));
        return why.find(lost)!=std::string::npos;
    };
    assert(!warns() && plan.notes.empty() && !span(0,3));
    road.crown=2;
    assert(warns() && span(1,2));
    road.crown=0;
    stake::SetFall(road.falls,road.pts[0].id,road.pts[1].id,{Mode::Right,2});
    assert(warns() && span(0,1) && span(0,3) && !span(1,3));
    stake::SetFall(road.falls,road.pts[0].id,road.pts[1].id,{Mode::Level,0});
    assert(!warns() && !span(0,3)); // level stakes match a level leg
    road.rough=true;
    assert(stake_convert::ToNative(p,{{road.elementId,1}},0,{},.5,plan,error));
    assert(!plan.notes.empty() && plan.notes.front().find("Rough grade")!=std::string::npos);
    assert(!span(0,3) && why.find("Rough grade")!=std::string::npos);
}

static void AdjoiningSections() {
    stake::Feature road;
    road.pts={{0,0,10,1,1},{20,0,11,2,2},{40,0,12,3,3}};
    const auto line=align::Build(road,0,[](const auto&){return 10.;},5);
    auto surface=bank::Make(line,0,0);
    assert(road_strip::Section(line,surface,2,3));
    stake::Feature strip;
    std::vector<bake::Pt> pts;
    bake::Tin tin;
    std::string why;
    assert(road_strip::Build(surface,6,&strip,&why));
    assert(stake_convert::RoadPadPoints(strip,surface,6,.5,pts,tin,why));
    const auto original=pts;
    // Both previous end stakes coincide. A different pad also blocks the far end.
    std::vector<gap::Pt> occupied={{20,-3},{20,3},{40.25,3}};
    assert(gap::TooClose(occupied,.5,pts[0].x,pts[0].z)>=0);
    auto fit=[&](int option) {
        return stake_convert::FitRoadEnds(strip,surface,6,.5,occupied,pts,tin,option);
    };
    auto result=fit(0);
    assert(result.distance>0 && result.more && pts.front().x<20 && pts.back().x>40);
    for (const auto& q:pts) {
        assert(gap::TooClose(occupied,.5,q.x,q.z)<0);
        assert(std::abs(q.y-(10+.05*q.x))<.011);
    }
    pts=original; tin=bake::PadTin(pts);
    assert(fit(1).distance>result.distance);
    pts=original; tin=bake::PadTin(pts);
    occupied.push_back({19.5,-3}); occupied.push_back({19,-3});
    assert(!fit(0).distance && pts.front().x==20 && pts.back().x==40);
    occupied.clear();
    assert(!fit(0).distance && pts.front().x==20 && pts.back().x==40);

    // A shared bend with a wider outside lane. Use the actual first pad
    // as the obstruction, then check both edge rows on the adjoining fit.
    road.area=0;
    road.pts={{0,0,10,1,1},{30,0,10,2,2},{60,15,10,3,3}};
    road.pts[1].r=22;
    bank::RoadWidths widths;
    bank::SetLegWidth(widths,0,2,3,bank::Sides(3,6));
    const auto curve=independent::RoadAlignment(road,0,{});
    const auto whole=independent::RoadSurface(curve,{},widths);
    auto section=[&](int first) {
        surface=whole;
        assert(road_strip::Section(curve,surface,first,first+1));
        assert(road_strip::Build(surface,6,&strip,&why));
        assert(stake_convert::RoadPadPoints(strip,surface,6,.5,pts,tin,why));
    };
    section(1);
    for (const auto& q:pts) occupied.push_back({q.x,q.z});
    section(2);
    assert(pts.size()>4 && gap::TooClose(occupied,.5,pts.front().x,pts.front().z)>=0);
    const auto raw=pts;
    occupied.push_back({pts.back().x,pts.back().z});
    assert(fit(0).distance>0);
    for (size_t i=0;i<pts.size();++i) {
        assert(gap::TooClose(occupied,.5,pts[i].x,pts[i].z)<0);
        if (i>=2 && i+2<pts.size()) assert(pts[i].x==raw[i].x && pts[i].z==raw[i].z);
    }
    section(2);
    occupied.push_back({pts[2].x,pts[2].z});
    assert(!fit(0).distance && pts.front().x==raw.front().x);
}

// A road already baked to Green from #1 to #5, then baked again as #1 to #6 (F8 dump, 2026-12-29).
// The second fit used to pick the same stations, 0.000 m from the Green stakes.
static void AroundPlantedStakes() {
    stake::Feature road;
    road.area=4;
    road.pts={{26.892160233927779,-32.233590364610478,9.9721946716308594,0,1},{39.488219981832785,-16.251552893444838,10.41121251416774,0,2},
              {55.460060707409909,16.905359451058022,11.205217361450195,0,3},{44.283818560667044,62.327921398120864,3.6106672286987305,0,4},
              {41.39382890072811,76.260150747056855,3.137052059173584,22,5},{48.603157740445454,103.61431903495554,-.30519568920135498,0,6}};
    bank::RoadWidths widths;
    bank::SetLegWidth(widths,4,5,6,{9.096,-1.548});
    const auto line=independent::RoadAlignment(road,0,{});
    const auto whole=independent::RoadSurface(line,{},widths);
    std::vector<bake::Pt> pts;
    auto bakeRoad=[&](uint32_t from,uint32_t to,const std::vector<gap::Pt>& occupied) {
        auto part=whole;
        stake::Feature strip;
        bake::Tin tin;
        std::string why;
        assert(road_strip::Section(line,part,from,to) && road_strip::Build(part,6,&strip,&why));
        assert(stake_convert::RoadPadPoints(strip,part,6,.5,pts,tin,why,nullptr,nullptr,nullptr,&occupied));
        const auto fit=stake_convert::FitRoadEnds(strip,part,6,.5,occupied,pts,tin);
        for (const auto& q:pts) assert(gap::TooClose(occupied,.5,q.x,q.z)<0);
        for (size_t i=0;i<pts.size();++i) for (size_t j=0;j<i;++j) assert(std::hypot(pts[i].x-pts[j].x,pts[i].z-pts[j].z)>=.5);
        for (const auto& t:tin.tri) {   // the graded surface still follows the design
            double y;
            const auto &a=pts[t[0]],&b=pts[t[1]],&c=pts[t[2]];
            if (std::max({a.pair,b.pair,c.pair})-std::min({a.pair,b.pair,c.pair})>1) continue;
            if (stake::PadTop(strip,(a.x+b.x+c.x)/3,(a.z+b.z+c.z)/3,&y)) assert(std::abs(y-(a.y+b.y+c.y)/3)<=.0301);
        }
        return fit;
    };
    assert(!bakeRoad(1,5,{}).distance);
    const std::vector<gap::Pt> green={   // as planted
        {29.2483,-34.0906}, {24.5360,-30.3766}, {40.8266,-19.3999}, {36.1140,-15.6863}, {41.9565,-17.7928},
        {36.8672,-14.6149}, {42.9058,-16.0696}, {37.5002,-13.4657}, {55.5140,10.1045}, {50.1084,12.7083},
        {55.8228,10.7457}, {50.4173,13.3496}, {56.4901,12.3175}, {50.8621,14.3974}, {57.1426,14.4984},
        {51.2972,15.8514}, {57.5147,16.7444}, {51.5452,17.3487}, {57.6003,19.0193}, {51.6023,18.8653},
        {57.3981,21.2868}, {51.4674,20.3770}, {57.0849,22.8579}, {51.2587,21.4244}, {56.9254,23.5063},
        {51.0991,22.0728}, {47.2021,63.0247}, {41.3662,61.6313}, {45.1428,71.9196}, {39.2974,70.5665},
        {45.6019,74.5673}, {38.7556,73.9464}, {46.2034,76.4681}, {38.6562,76.5822}};
    for (uint32_t from=1;from<6;++from) for (uint32_t to=from+1;to<=6;++to) bakeRoad(from,to,green);
    assert(bakeRoad(1,6,green).start);
    // Its own edge samples are .22 m apart where the road widens at #4. Leave some out instead of refusing.
    bakeRoad(1,4,{});
    // Only a colour standing wholly on this stretch counts as its earlier bake.
    {
        stake::Feature full, half;
        std::string error;
        auto five=whole, two=whole;
        assert(road_strip::Section(line,five,1,5) && road_strip::Build(five,6,&full,&error));
        assert(road_strip::Section(line,two,1,2) && road_strip::Build(two,6,&half,&error));
        assert(stake_convert::OwnBake(full,five,green) && !stake_convert::OwnBake(half,two,green));
        auto other=green;
        other[7].x+=3;   // a stake well off the edges: someone's own work
        assert(!stake_convert::OwnBake(full,five,other));
        other=green;
        other.push_back({50,60});
        assert(!stake_convert::OwnBake(full,five,other));
        assert(!stake_convert::OwnBake(full,five,{}));
        other=green;
        for (auto& q:other) q.x+=.5;   // close to every edge, on none: a neighbour, not this road
        assert(!stake_convert::OwnBake(full,five,other));
        // Red-to-Blue: a bake whose ends were continued past a neighbour still counts.
        bakeRoad(1,6,green);
        std::vector<gap::Pt> second;
        for (const auto& q:pts) second.push_back({q.x,q.z});
        auto six=whole;
        assert(road_strip::Build(six,6,&full,&error) && stake_convert::OwnBake(full,six,second));
    }
    // A solid row of stakes across the road still has no legal fit, and the plain fit reports it.
    stake::Feature strip;
    std::string why;
    auto part=whole;
    assert(road_strip::Section(line,part,1,5) && road_strip::Build(part,6,&strip,&why));
    std::vector<gap::Pt> wall;
    for (const auto& q:strip.pts) wall.push_back({q.x,q.z});
    bake::Tin tin;
    assert(stake_convert::RoadPadPoints(strip,part,6,.5,pts,tin,why,nullptr,nullptr,nullptr,&wall));
    assert(gap::TooClose(wall,.5,pts[0].x,pts[0].z)>=0);
}

// R07, 30 December. The penultimate row of the first pad is less than
// two game gaps from the join. There is no room to extend into that pad.
static void DenseSectionJoin() {
    stake::Feature road;
    road.area=6;
    road.pts={{22.94754,67.802677,3.561125,0,1},{79.213019,35.256959,2.671573,0,2},
              {104.324647,70.161434,-2.475011,0,3},{116.708120,21.806921,6.190624,0,4},
              {116.536179,.511426,4.479134,0,5},{118.729074,-34.774250,9.554969,0,6},
              {95.404644,-47.931621,8.042150,0,7}};
    const auto line=independent::RoadAlignment(road,0,{});
    const auto whole=independent::RoadSurface(line,{});
    auto section=[&](int from,int to,const std::vector<gap::Pt>& occupied,bool reserve=true,bool inset=false) {
        auto part=whole;
        stake::Feature strip;
        std::vector<bake::Pt> pts;
        bake::Tin tin;
        std::string why;
        assert(road_strip::Section(line,part,from,to) && road_strip::Build(part,6,&strip,&why));
        assert(stake_convert::RoadPadPoints(strip,part,6,.5,pts,tin,why,nullptr,nullptr,nullptr,&occupied,reserve));
        auto fit=stake_convert::FitRoadEnds(strip,part,6,.5,occupied,pts,tin,false,true);
        if (!occupied.empty()) {
            assert(fit.distance>=.5 && fit.inset==inset);
            assert(fit.start==(to>from) && fit.end==(from>to));
            if (inset) {
                bank::Edge l,r;
                assert(bake::EdgePair(part,part.roadStart+fit.distance,3,&l,&r));
                assert(pts[0].x==float(r.x) && pts[0].z==float(r.z) && std::abs(pts[0].y-r.y)<.001);
                assert(pts[1].x==float(l.x) && pts[1].z==float(l.z) && std::abs(pts[1].y-l.y)<.001);
            }
        }
        std::vector<gap::Pt> planted;
        for (const auto& p:pts) {
            assert(gap::TooClose(occupied,.5,p.x,p.z)<0 && gap::TooClose(planted,.5,p.x,p.z)<0);
            planted.push_back({p.x,p.z});
        }
        return planted;
    };
    const auto blue=section(1,4,{},false);
    assert(blue.size()==70);
    section(4,7,blue,true,true);
    section(4,7,section(1,4,{}));
    section(4,1,section(7,4,{}));
}

int main() {
    DenseSectionJoin();
    AroundPlantedStakes();
    AdjoiningSections();
    CrossfallLoss();
    RoadAndPad();
    SelectedStakes();
    Refusals();
    SharedPointsAndOrder();
    BakedStrip();
    BakeLimits();
    TightBank();
    NotchedPad();
    SelectedBake();
    printf("stake_convert_test: all passed\n");
    return 0;
}
