#include "../src/road_strip.h"
#include "../src/independent_fork.h"
#include <cassert>
#include <cstdio>

static align::Alignment Road(std::vector<stake::P> pts, double radius) {
    stake::Feature f;
    f.pts = std::move(pts);
    return align::Build(f, 0, [radius](const stake::P&) { return radius; }, 5);
}

static stake::Feature Strip(const bank::Surface& road, double width) {
    stake::Feature pad;
    std::string why;
    bool ok = road_strip::Build(road, width, &pad, &why);
    if (!ok) fprintf(stderr, "Unexpected failure: %s\n", why.c_str());
    assert(ok && why.empty());
    const int n = int(pad.pts.size());
    assert(pad.shapedPad && pad.pad && int(pad.ring) == n && int(pad.tri.size()) == n-2);
    auto copy = pad;
    copy.tri.clear();
    assert(road_strip::Mesh(&copy, &why) && copy.tri == pad.tri);
    std::vector<padtrim::Edge> outer, inner;
    padtrim::Edges(pad.tri, &outer, &inner);
    assert(int(outer.size()) == n && int(inner.size()) == n-3);
    for (auto [a,b] : outer) assert(b-a == 1 || (a == 0 && b == n-1));
    for (auto [a,b] : inner) {
        const int i = std::min(a,n-1-a), j = std::min(b,n-1-b);
        assert(std::abs(i-j) <= 1);
    }
    return pad;
}

// Reuse the live baker's test alignments and verify the surface, not just its outline.
static void CheckBend(const bank::Surface& road, double width, double xGap, double zGap) {
    bake::Options o;
    o.width = width;
    const auto old = bake::Bake(road, o);
    assert(old.ok && bake::Verify(road, old.pts, bake::PadTin(old.pts), width).offRoad > 0);
    const auto pad = Strip(road, width);
    double y;
    assert(!stake::PadTop(pad, xGap, zGap, &y));
    std::vector<bake::Pt> native;
    assert(road_strip::NativePairs(pad,.5,native));
    assert(native.size() <= 256 && native.size()%2 == 0);
    assert(native.front().x == float(pad.pts.front().x) && native.back().y == pad.pts[pad.pts.size()/2].y);
    bool extra = false;
    assert(road_strip::NativeStripFits(pad,native,bake::PadTin(native),&extra) && extra);
    assert(!road_strip::NativeStripFits(pad,native,{}));
    assert(!road_strip::NativePairs(pad,1000,native));
    for (const auto& p : pad.pts) {
        bank::Where w;
        assert(bank::Height(road, p.x, p.z, &y, &w));
        assert(std::abs(y - p.y) < 1e-8 && std::abs(w.d - width/2) < 1e-8);
    }
    double worst = 0;
    for (auto t : pad.tri) {
        const auto &a = pad.pts[t[0]], &b = pad.pts[t[1]], &c = pad.pts[t[2]];
        const double x = (a.x+b.x+c.x)/3, z = (a.z+b.z+c.z)/3;
        bank::Where w;
        assert(bank::Height(road,x,z,&y,&w) && w.d < width/2);
        double top;
        assert(stake::PadTop(pad,x,z,&top));
        worst = std::max(worst,std::abs(top-y));
    }
    printf("Bend: %zu triangles, zero off-road centroids, worst %.2f mm\n", pad.tri.size(), worst*1000);
    assert(worst < .02);
}

int main() {
    // Flower Hill playtest #265, R02. The native pad adds coverage inside the bend.
    stake::Feature flowerHill;
    flowerHill.pts = {
        {49.548453964390156,160.34721755533113,7.188339710235596,1,6},
        {48.754802836630276,136.79166106552324,7.416431427001953,2,7,9.300630953387431,.8726867790758781},
        {68.34210472819119,135.20436032977955,7.4224700927734375,3,8},
        {66.91353311211711,158.44245504361194,7.194072723388672,4,9}
    };
    const independent::RoadSettings settings;
    const auto alignment = independent::RoadAlignment(flowerHill, 0, settings);
    const auto strip = Strip(independent::RoadSurface(alignment, settings), 6);
    std::vector<bake::Pt> points;
    assert(strip.pts.size() == 74 && road_strip::NativePairs(strip, .5, points) && points.size() == 42);
    const auto tin = bake::PadTin(points);
    bool extra = false;
    assert(road_strip::NativeStripFits(strip, points, tin, &extra) && extra);
    double extraHeight;
    assert(!stake::PadTop(strip, 58, 150, &extraHeight));

    const auto bend = bank::Make(Road({{0,0,10},{20,0,10},{20,20,12}},10),6,20);
    CheckBend(bend, 6, 10, 10);
    const auto reverse = Road({{0,0,10},{60,0,11},{60,50,12},{120,50,12.5}},15);
    CheckBend(bank::Make(reverse, [](const align::Bend& b){return bank::AutoPct(20,b.R,8);},
        20,.67,[](const bank::Curve& c){return bank::AutoRunoff(8,c.e,20);}), 8, 30, 15);

    const auto taper = bank::Make(Road({{0,0,0},{20,0,0},{40,0,0}},8),nullptr,0,1,nullptr,{4,12});
    auto pad = Strip(taper,6);
    assert(pad.pts.front().z == -2 && pad.pts[pad.ring/2].z == 6);
    align::Alignment tiny; // align::Build itself merges points below 5 cm.
    tiny.pts = {{0,0,7.813},{.01,0,7.825}};
    const auto shortRoad = bank::Make(tiny,0,0);
    pad = Strip(shortRoad,.2);
    assert(pad.pts[0].y == 7.813 && pad.pts[1].x == .01 && pad.pts[1].y == 7.825);
    auto tied = taper;
    tied.roadStart = 5;
    tied.roadEnd = 34;
    pad = Strip(tied,6);
    assert(pad.pts.front().x == 5 && pad.pts[pad.ring/2].x == 34);
    auto grade = bank::Make(Road({{0,0,0},{20,0,0},{40,0,4}},8),0,0);
    bank::SmoothGrades(grade,30,6);
    pad = Strip(grade,6);
    for (int i = 0; i <= 400; i++) {
        double proposed, actual;
        assert(bank::Height(grade,i*.1,0,&proposed));
        assert(stake::PadTop(pad,i*.1,0,&actual) && std::abs(proposed-actual) < .0041);
    }
    std::vector<stake::P> winding;
    for (int i = 0; i < 40; ++i) winding.push_back({i*20., (i%2)*20., 10.});
    const auto longPad = Strip(bank::Make(Road(winding,8),8,20,.67),6);
    assert(longPad.pts.size() > 256);
    printf("PASS widths, short sections, exact elevations, grade transitions and %zu boundary vertices\n", longPad.pts.size());

    std::string why;
    auto refuse = [&](const bank::Surface& s, double w) {
        auto old = pad;
        assert(!road_strip::Build(s,w,&pad,&why) && !why.empty());
        assert(pad.tri == old.tri && pad.pts.front().x == old.pts.front().x);
    };
    auto loop = bend;
    loop.closed = true;
    refuse(loop,6);
    refuse({},6);
    refuse(bend,NAN);
    refuse(bend,20);
    std::vector<stake::P> fault;
    assert(!road_strip::Build(bend,20,&pad,&why,&fault) && fault.size()==4);
    const auto controlled=Road({{0,0,1,1,21},{30,0,1,2,22},{30,30,3,3,23},{60,30,5,4,24}},10);
    auto section=bank::Make(controlled,5,20);
    assert(!road_strip::Section(controlled,section,21,99));
    assert(road_strip::Section(controlled,section,23,22));
    assert(section.roadStart==(section.cv.front().sPC+section.cv.front().sPT)/2);
    assert(section.roadEnd==(section.cv.back().sPC+section.cv.back().sPT)/2);
    assert(road_strip::Build(section,6,&pad,&why,&fault) && fault.empty());
    for (const auto& q : pad.pts) {
        double h;
        assert(bank::Height(section,q.x,q.z,&h) && std::abs(h-q.y)<1e-7);
    }
    refuse(bank::Make(Road({{0,0,1},{60,60,2},{0,60,3},{60,0,4}},10),0,0),6);
    assert(road_strip::SelfIntersects({{0,0,0},{10,0,0},{10,10,0},{5,0,0},{0,10,0}}));
    auto bad = pad;
    bad.pts[0].x = NAN;
    assert(!road_strip::Mesh(&bad,&why));
    bad.pts.pop_back();
    assert(!road_strip::Mesh(&bad,&why));
    puts("PASS closed, invalid, folded, crossing and touching strips refused");
}
