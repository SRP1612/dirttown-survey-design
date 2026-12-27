// road_section_test.cpp - a road cut across at one station: both edges as the player sees them, against the drawn road.
#include "../src/road_section.h"
#include <array>
#include <cstdio>
#include <limits>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-66s %.6f (want %.6f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static stake::Feature Road(std::initializer_list<std::array<double,3>> pts, double crown) {
    stake::Feature f; f.area = 0; f.elementId = 1; f.crown = crown;
    uint32_t id = 0;
    for (const auto& p : pts) { stake::P q{p[0], p[1], p[2]}; q.id = ++id; q.n = int(id); q.r = 20; f.pts.push_back(q); }
    return f;
}
// Banks in percent per bend. 20 m runoff, all on the tangent.
static bank::Surface Surface(const stake::Feature& f, std::vector<double> banks = {}, std::vector<bank::Width> legs = {}) {
    size_t i = 0;
    return bank::Make(align::Build(f, 0, [](const stake::P& p) { return p.r; }, 5),
        [&](const align::Bend&) { return i < banks.size() ? banks[i++] : 0.0; }, 20, 1, nullptr, legs);
}
static road_section::Section At(const bank::Surface& s, double station, double width = 6, const road_section::Height& joined = nullptr) {
    road_section::Section cut;
    if (!road_section::Cut(s, station, width, &cut, joined)) True("a section", false);
    return cut;
}
// Every station's edges against the ones the ribbon, the bakes and the edge snap use.
static void Sweep(const char* what, const bank::Surface& s) {
    double place = 0, height = 0, wide = 0;
    size_t cuts = 0;
    for (double st = 0; st <= s.total; st += .37) {
        const auto cut = At(s, st);
        bank::Edge l, r;
        if (!bank::Edges(s, st, bank::WidthAt(s, st, 6) * .5, &l, &r)) continue;
        ++cuts;                                          // bank.h's left edge is the player's right one
        place = std::max({place, std::hypot(cut.right.edge.x - l.x, cut.right.edge.z - l.z), std::hypot(cut.left.edge.x - r.x, cut.left.edge.z - r.z)});
        height = std::max({height, std::fabs(cut.right.edge.y - l.y), std::fabs(cut.left.edge.y - r.y)});
        wide = std::max(wide, std::fabs(cut.left.width + cut.right.width - bank::WidthAt(s, st, 6)));
    }
    printf("-- %s, %zu stations\n", what, cuts);
    True("stations were cut", cuts > 50);
    Near("edges are where the road is drawn", place, 0, 1e-9);
    Near("at the drawn heights", height, 0, 1e-9);
    Near("at the full width", wide, 0, 1e-9);
}

int main() {
    const double crown = 100 * std::tan(1.15 * 3.14159265358979 / 180);   // 1.15 degrees, as Properties stores it
    const std::initializer_list<std::array<double,3>> straight = {{0,0,10},{60,0,10}}, corner = {{0,0,10},{100,0,10},{100,100,10}};
    {   // the example in the guide: 6 m wide at 1.15 degrees falls about 6 cm each side
        const auto cut = At(Surface(Road(straight, crown)), 30);
        Near("station", cut.station, 30);
        Near("survey line height", cut.line.y, 10); Near("survey line place", cut.line.x, 30); Near("on the line", cut.line.z, 0);
        Near("left width", cut.left.width, 3); Near("right width", cut.right.width, 3);
        Near("left edge falls 6 cm", cut.left.rise, -.0602, 1e-4); Near("right edge falls 6 cm", cut.right.rise, -.0602, 1e-4);
        Near("left in degrees", cut.left.Degrees(), -1.15, 1e-3); Near("right in degrees", cut.right.Degrees(), -1.15, 1e-3);
        // heading east, north (-z) is on the left
        Near("the left edge is on the left", cut.left.edge.z, -3); Near("the right edge is on the right", cut.right.edge.z, 3);
        True("three points across", cut.top.size() == 3);
        Near("from the left edge", cut.top.front().across, -3); Near("over the survey line", cut.top[1].across, 0); Near("to the right edge", cut.top.back().across, 3);
        Near("the survey line is the high point", cut.top[1].y - cut.top.front().y, .0602, 1e-4);
    }
    {   // the left side alone is widened
        const auto even = At(Surface(Road(straight, 2)), 30);
        const auto s = Surface(Road(straight, 2), {}, {bank::SeenSides(5, 3)});
        const auto cut = At(s, 30);
        Near("wider left", cut.left.width, 5); Near("right as it was", cut.right.width, 3);
        Near("wider side falls further", cut.left.rise, -.10); Near("at the same slope", cut.left.Degrees(), even.left.Degrees());
        Near("right edge keeps its height", cut.right.edge.y, even.right.edge.y); Near("and its place", cut.right.edge.z, even.right.edge.z);
        Near("the survey line keeps its height", cut.line.y, 10);
        Sweep("one side wider", s);
        Sweep("the wide side changes over", Surface(Road({{0,0,10},{50,0,10},{100,0,11}}, 2), {}, {bank::SeenSides(5, 3), bank::SeenSides(3, 8)}));
    }
    for (const bool mirrored : {false, true}) {          // a banked bend: right, then left
        auto f = Road(corner, 2);
        if (mirrored) for (auto& p : f.pts) p.z = -p.z;
        const auto s = Surface(f, {6});
        const auto& c = s.cv.front();
        printf("-- %s bend\n", mirrored ? "left" : "right");
        auto inside = [&](const road_section::Section& cut) { return mirrored ? cut.left : cut.right; };
        auto outside = [&](const road_section::Section& cut) { return mirrored ? cut.right : cut.left; };
        const auto mid = At(s, (c.sPC + c.sPT) / 2);
        Near("inside edge is low", inside(mid).rise, -.18); Near("outside edge is high", outside(mid).rise, .18);
        const auto level = At(s, c.sLevelIn);
        Near("rolling in: the outside lane passes level", outside(level).rise, 0); Near("the inside lane still has the crown", inside(level).rise, -.06);
        const auto before = At(s, c.sLevelIn - 8);
        Near("before the roll: crown outside", outside(before).rise, -.06); Near("before the roll: crown inside", inside(before).rise, -.06);
        Sweep("through the bend", s);
        Sweep("through a wider bend", Surface(f, {6}, {bank::SeenSides(3, 3), bank::SeenSides(5, 3)}));
        const auto flat = Surface(f, {0});
        const auto kept = At(flat, (flat.cv.front().sPC + flat.cv.front().sPT) / 2);
        Near("a bend with no bank keeps the crown, left", kept.left.rise, -.06); Near("and right", kept.right.rise, -.06);
        const auto plain = At(Surface([&] { auto g = f; g.crown = 0; return g; }(), {0}), (flat.cv.front().sPC + flat.cv.front().sPT) / 2);
        Near("without a crown it is level, left", plain.left.rise, 0, 0); Near("and right", plain.right.rise, 0, 0);
    }
    {   // no crown
        const auto cut = At(Surface(Road(straight, 0)), 30);
        Near("level left", cut.left.rise, 0, 0); Near("level right", cut.right.rise, 0, 0); Near("no slope", cut.left.Degrees(), 0, 0);
        const auto s = Surface(Road({{0,0,10},{100,0,14},{100,100,10}}, 0), {6});
        double skew = 0;
        for (double st = 0; st <= s.total; st += .37) { const auto c = At(s, st); skew = std::max(skew, std::fabs(c.left.rise + c.right.rise)); }
        Near("a banked bend is one straight plane", skew, 0, 1e-9);
        Sweep("no crown, banked and climbing", s);
    }
    {   // the station stays on the road
        const auto open = Surface(Road({{0,0,10},{60,0,16}}, 2));
        Near("before the start", At(open, -4).station, 0); Near("past the end", At(open, 999).station, open.total);
        Near("the end's height", At(open, 999).line.y, 16);
        auto tied = open; tied.roadStart = 10; tied.roadEnd = 50;
        Near("not on a junction's tangent, start", At(tied, 0).station, 10); Near("or end", At(tied, 60).station, 50);
        auto f = Road({{0,0,10},{80,0,11},{80,60,12},{0,60,11}}, 2); f.closed = true;
        const auto loop = Surface(f, {6, 6, 6, 6});
        True("loop", loop.closed);
        const auto a = At(loop, 5), b = At(loop, loop.total + 5), c = At(loop, 5 - loop.total);
        Near("round the loop", b.station, 5, 1e-9); Near("and backwards", c.station, 5, 1e-9);
        Near("the same section", std::hypot(a.left.edge.x - b.left.edge.x, a.left.edge.z - b.left.edge.z), 0, 1e-6); Near("the same height", a.left.edge.y, c.left.edge.y, 1e-6);
        Sweep("round a loop", loop);
    }
    {   // a joined road is read from its fitted surface
        const auto s = Surface(Road(straight, 2));
        const auto cut = At(s, 30, 6, [](double, double z, double* y) { *y = 10 + .01 * z * z; return true; });
        Near("left edge", cut.left.rise, .09); Near("right edge", cut.right.rise, .09); Near("line", cut.line.y, 10);
        True("enough points for a curve", cut.top.size() == 17);
        bool ordered = true, fits = true;
        for (size_t i = 0; i < cut.top.size(); ++i) {
            ordered = ordered && (!i || cut.top[i].across > cut.top[i - 1].across);
            fits = fits && std::fabs(cut.top[i].y - (10 + .01 * cut.top[i].across * cut.top[i].across)) < 1e-9;
        }
        True("in order, left to right", ordered); True("on the fitted surface", fits);
        const auto off = At(s, 30, 6, [](double, double, double*) { return false; });
        Near("where the fit has no height, the road's own", off.left.rise, -.06);
    }
    {   // nothing to cut
        road_section::Section cut; cut.station = 7;
        const auto s = Surface(Road(straight, 2));
        True("no road", !road_section::Cut(bank::Surface{}, 0, 6, &cut));
        True("no width", !road_section::Cut(s, 30, 0, &cut));
        True("no station", !road_section::Cut(s, std::numeric_limits<double>::quiet_NaN(), 6, &cut));
        True("nowhere to put it", !road_section::Cut(s, 30, 6, nullptr));
        True("a refused cut leaves the last one", cut.station == 7);
    }
    printf("%d failures\n", g_fail);
    return g_fail != 0;
}
