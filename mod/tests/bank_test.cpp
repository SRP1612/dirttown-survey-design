// bank_test.cpp - the curved + banked road surface (src/bank.h)
#include <array>
#include "../src/bank.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-58s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static stake::Feature F(std::initializer_list<std::array<double, 3>> v) {
    stake::Feature f; f.name = "Black road"; f.area = 4; int n = 0;
    for (auto& q : v) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = n + 1; f.pts.push_back(p); }
    return f;
}
static align::Alignment A(const stake::Feature& f, double R) { return align::Build(f, 0, [&](const stake::P&) { return R; }, 5); }
static double H(const bank::Surface& s, double x, double z) { double h = NAN; bank::Height(s, x, z, &h); return h; }

// Two curves can consume their entire shared tangent. With runoff enabled,
// their bank must bridge continuously even though no straight leg remains.
static void TouchingBankRegression() {
    auto check = [](double sign, double firstPct, double secondPct, bool sameTurn) {
        const auto f=F({{0,0,10},{10,0,10},{15,5*sign,10},
                        sameTurn ? std::array<double,3>{15,15*sign,10} : std::array<double,3>{25,5*sign,10}});
        const auto a=A(f,15);
        auto pct=[&](const align::Bend& b) { return b.n==2 ? firstPct : secondPct; };
        const auto s=bank::Make(a,pct,20,1);
        True("touching curves exist",s.cv.size()==2);
        if (s.cv.size()!=2) return;
        const double at=(s.cv[0].sPT+s.cv[1].sPC)*.5;
        True("tangent consumed",std::fabs(s.cv[0].sPT-s.cv[1].sPC)<1e-6);
        const double l=bank::Cross(s,at-.0001),r=bank::Cross(s,at+.0001);
        True("bank continuous at touching bends",std::abs(l-r)<1e-4);
        Near("previous full bank retained",bank::Cross(s,s.cv[0].sPC+.01),-s.cv[0].turn*firstPct/100,1e-6);
        Near("next full bank retained",bank::Cross(s,s.cv[1].sPT-.01),-s.cv[1].turn*secondPct/100,1e-6);
        double x,z,y,tx,tz,h[2];
        for(int k=0;k<2;++k) {
            bank::At(s,at+(k ? .0001 : -.0001),&x,&z,&y,&tx,&tz);
            True("surface sample succeeds",bank::Height(s,x-2*tz,z+2*tx,&h[k]));
        }
        True("two-metre offset height remains continuous",std::abs(h[1]-h[0])<.001);
        const auto abrupt=bank::Make(a,pct,0,1);
        if(firstPct!=0 || secondPct!=0) {
            const double before=bank::Cross(abrupt,at-.0001),after=bank::Cross(abrupt,at+.0001);
            if (std::abs(firstPct + (sameTurn ? -secondPct : secondPct))>.01)
                True("disabled runoff keeps abrupt transition",std::fabs(before-after)>.01);
        }
    };
    for (double sign : {-1.,1.}) {
        check(sign,6,6,false); check(sign,6,11,false);
        check(sign,6,0,false); check(sign,0,6,false);
        check(sign,6,11,true); check(sign,6,6,true);
    }
    // Shrinking a tangent through a few centimetres must not turn the bank
    // change into a step, and the extension vanishes at one-quarter runoff.
    const auto longS=F({{0,0,10},{50,0,10},{75,25,10},{125,25,10}});
    auto withGap=[&](double gap) {
        const double radius=(std::hypot(25.,25.)-gap)/(2*std::tan(align::kPi/8));
        return bank::Make(A(longS,radius),6.,20.,1.);
    };
    for(double gap : {.0001,.02,.04,1.}) {
        const auto s=withGap(gap); const double mid=(s.cv[0].sPT+s.cv[1].sPC)*.5;
        Near("specified short tangent",s.cv[1].sPC-s.cv[0].sPT,gap,1e-6);
        True("small tangent has gradual bank change",std::fabs(bank::Cross(s,mid-.01)-bank::Cross(s,mid+.01))<.002);
    }
    const auto below=withGap(4.99), above=withGap(5.01);
    const double mb=(below.cv[0].sPT+below.cv[1].sPC)*.5;
    const double ma=(above.cv[0].sPT+above.cv[1].sPC)*.5;
    True("runoff threshold changes continuously",std::fabs(bank::Cross(below,mb+1)-bank::Cross(above,ma+1))<.0001);
    auto f=F({{0,0,10},{30,0,10},{30,29,10},{15,29,10},{0,25,10},{-15,0,10},{-15,-15,10}});
    f.closed=true;
    const auto a=align::Build(f,0,[](const stake::P& p){return p.n<=2?100.:2.;},5);
    const auto s=bank::Make(a,6.,20.,1.);
    True("loop seam touches two opposite curves",s.cv.size()>=2 && std::fabs(s.cv.front().sPC)<1e-6 &&
         std::fabs(s.cv.back().sPT-s.total)<1e-6 && s.cv.front().turn != s.cv.back().turn);
    True("bank continuous across loop seam",std::fabs(bank::Cross(s,.0001)-bank::Cross(s,s.total-.0001))<1e-4);
    const auto abrupt=bank::Make(a,6.,0.,1.);
    True("disabled runoff stays abrupt across seam",std::fabs(bank::Cross(abrupt,.0001)-bank::Cross(abrupt,abrupt.total-.0001))>.01);
}

static void StationCursorRegression() {
    auto sameEdges = [](const bank::Surface& road, bank::StationCursor& stations, double st) {
        const double half = bank::WidthAt(road, st, 6) * .5;
        bank::Edge a, b, l, r;
        double want = 0, got = 0;
        return bank::Edges(road, st, half, &a, &b, &want) && stations.Edges(st, half, &l, &r, &got) &&
            a.x == l.x && a.z == l.z && a.y == l.y && b.x == r.x && b.z == r.z && b.y == r.y && want == got;
    };
    align::Alignment straight;
    for (int i = 0; i <= 200; ++i) straight.pts.push_back({20. * i, 0, double(i % 5)});
    straight.bends.resize(199);
    const auto road = bank::Make(straight, 0, 0);
    True("4 km sweep has 200 elements", road.total == 4000 && road.el.size() == 200);
    bank::StationCursor stations(road);
    size_t coldAdvances = 0, cursorAdvances = 0;
    bool sweepMatches = true;
    for (int i = 0; i <= 4000; ++i) {
        const size_t before = stations.ElementIndex();
        const double st = road.roadStart + (road.roadEnd - road.roadStart) * i / 4000;
        const bool same = sameEdges(road, stations, st);
        const size_t after = stations.ElementIndex();
        const size_t coldIndex = i == 0 ? 0 : size_t(i - 1) / 20;
        sweepMatches &= same && after == coldIndex;
        coldAdvances += coldIndex;
        cursorAdvances += after - before;
    }
    True("4 km sweep retains edge samples and exact boundary ownership", sweepMatches);
    printf("station element advances: %zu cold, %zu cursor\n", coldAdvances, cursorAdvances);
    True("4 km sweep advances at most once per element", coldAdvances == 398000 && cursorAdvances == 199);

    auto shape = F({{0,0,10},{40,0,13},{40,40,9},{0,40,12}});
    for (bool closed : {false, true}) {
        shape.closed = closed;
        const auto alignment = A(shape, 8);
        std::vector<bank::Width> widths;
        for (size_t i = 1; i < alignment.pts.size(); ++i) widths.push_back({6. + i % 3, double(i % 3) - 1});
        auto curved = bank::Make(alignment, [](const auto&) { return 6.; }, 20, .67, nullptr, widths);
        bank::SmoothGrades(curved, 50, 10);
        True("direction and width fixture has arcs and variable widths", !curved.cv.empty() && !curved.widths.empty());
        bank::StationCursor curveStations(curved);
        bool same = sameEdges(curved, curveStations, closed ? 0. : -1.);
        for (size_t i = 0; i + 1 < curved.el.size(); ++i) {
            const double boundary = curved.el[i].s0 + curved.el[i].len;
            same &= sameEdges(curved, curveStations, std::nextafter(boundary, 0.)) && curveStations.ElementIndex() == i;
            same &= sameEdges(curved, curveStations, std::nextafter(boundary, INFINITY)) && curveStations.ElementIndex() == i + 1;
            same &= sameEdges(curved, curveStations, boundary) && curveStations.ElementIndex() == i;
        }
        same &= sameEdges(curved, curveStations, closed ? curved.total : curved.total + 1);
        same &= sameEdges(curved, curveStations, 0) && curveStations.ElementIndex() == 0;
        True(closed ? "curved loop: exact edges at boundaries and seam" : "open curve: exact edges at boundaries and beyond ends", same);
    }

    align::Alignment tie;
    tie.pts = {{-10,0,0}, {0,0,0}, {0,20,0}};
    tie.bends.resize(1);
    tie.tieStart = true;
    const auto kink = bank::Make(tie, 0., 0.);
    bank::StationCursor tied(kink);
    True("kinked tie starts on its incoming tangent", kink.roadStart == 10 &&
        sameEdges(kink, tied, kink.roadStart) && tied.ElementIndex() == 0);
    True("kinked tie turns immediately after the joint",
        sameEdges(kink, tied, std::nextafter(kink.roadStart, INFINITY)) && tied.ElementIndex() == 1);

    const bank::Surface empty;
    bank::StationCursor noStations(empty);
    bank::Edge l, r;
    True("empty surface has no edges", !noStations.Edges(0, 3, &l, &r));
}

int main() {
    TouchingBankRegression();
    StationCursorRegression();
    {
        const auto extended = F({{0,0,0},{20,0,0},{40,0,0},{60,0,0}});
        bank::RoadWidths widths;
        widths[bank::RoadWidthKey(4, 2, 2)] = 10;
        widths[bank::RoadWidthKey(4, 3, 3)] = 10;
        widths[bank::RoadWidthKey(4, 2, 3)] = 16;
        const double inherited = bank::RoadDefaultWidth(widths, extended, 6);
        Near("extension beyond the original sticks inherits the road width", bank::LegWidth(widths, 4, 4, 5, inherited), 10);
        Near("custom lane width stays on its original leg", bank::LegWidth(widths, 4, 3, 2, inherited), 16);
        auto separate = extended;
        separate.pts.erase(separate.pts.begin(), separate.pts.begin() + 2);
        Near("disconnected road of the same colour keeps the global default", bank::RoadDefaultWidth(widths, separate, 6), 6);
    }
    {
        const auto alignment = A(F({{0,0,0},{30,0,0},{30,30,0}}), 8);
        const auto road = bank::Make(alignment, [](const auto&) { return 4.0; }, 0, 1, nullptr, {4, 12});
        const auto& bend = road.cv.front();
        Near("first leg has its selected width", bank::WidthAt(road, 5, 6), 4);
        Near("width tapers through the curve", bank::WidthAt(road, (bend.sPC + bend.sPT) * 0.5, 6), 8);
        Near("second leg has its selected width", bank::WidthAt(road, road.total - 5, 6), 12);

        const auto straight = A(F({{0,0,0},{20,0,0},{40,0,0}}), 8);
        const auto tapered = bank::Make(straight, nullptr, 0, 1, nullptr, {4, 12});
        Near("width upstream of a straight join", bank::WidthAt(tapered, 17, 6), 4);
        Near("width at a straight join", bank::WidthAt(tapered, 20, 6), 8);
        Near("width downstream of a straight join", bank::WidthAt(tapered, 23, 6), 12);
    }
    {   // SD1217: a blue branch leaves the eastbound red tangent at B1.
        const auto branch = F({{83.44304,61.72996,32.08},{93.16456,48.76793,30},{111.72996,43.36709,30}});
        align::Tie east{true,1,0,-0.025,62.2};
        auto check = [](const stake::Feature& f, align::Tie start, align::Tie end) {
            auto a = align::Build(f, 0, [](const stake::P&) { return 15.; }, 5, 2, start, end);
            auto s = bank::Make(a, 6, 20);
            True("physical road has positive length", s.roadEnd > s.roadStart);
            auto endpoint = [&](double st, const stake::P& p) {
                bank::Edge l, r;
                True("sample both edges", bank::Edges(s, st, 3, &l, &r));
                Near("edge midpoint matches drawn path x", (l.x+r.x)/2, p.x);
                Near("edge midpoint matches drawn path z", (l.z+r.z)/2, p.z);
            };
            endpoint(s.roadStart, a.path.front());
            endpoint(s.roadEnd, a.path.back());
            for (const auto& c : s.cv) {
                double lo, hi;
                True("bank markings stop at road ends", bank::Span(s,c,&lo,&hi) && lo >= s.roadStart && hi <= s.roadEnd);
            }
            return s;
        };
        const auto blue = check(branch, east, {});
        True("exclude virtual approach", blue.roadStart > 50);
        Near("free end unchanged", blue.roadEnd, blue.total);
        const auto both = check(F({{0,0,0},{20,20,0},{40,0,0}}), east, east);
        True("clip both curved ties", both.roadStart > 0 && both.roadEnd < both.total);
        const auto straight = check(F({{0,0,0},{20,0,0}}), east, east);
        Near("straight ties stop at sticks", straight.roadEnd - straight.roadStart, 20);
        check(branch, {}, {});
    }

    for (double sign : {-1.0, 1.0}) {
        auto road = bank::Make(A(F({{0,0,0},{10,0,sign},{20,0,0}}), 0), 0, 0);
        bank::SmoothGrades(road, 30, 6);
        Near("vertical midpoint", H(road,10,0), sign * .85);
        Near("unchanged tangent", H(road,7,0), sign * .7);
        double h, gx;
        bank::HeightGrad(road,10,0,&h,&gx,nullptr);
        Near("continuous grade through break", gx, 0);
        bank::SmoothGrades(road, 200, 2);
        Near("length cap", H(road,10,0), sign * .95);
        bank::SmoothGrades(road, 30, 6, [](size_t i) { return i == 0 ? 4. : -1.; });
        Near("manual full length", H(road,10,0), sign * .90);
        bank::SmoothGrades(road, 30, 6, [](size_t) { return 0.; });
        Near("manual zero", H(road,10,0), sign);
        bank::SmoothGrades(road, 30, 6, [](size_t) { return bank::GradeChoice{-1, 10}; });
        Near("local radius 10 gives two metres", H(road,10,0), sign * .95);
        bank::SmoothGrades(road, 30, 6, [](size_t) { return bank::GradeChoice{-1, 0}; });
        True("zero vertical radius keeps sharp break", road.grades.empty());
        bank::SmoothGrades(road, 0, 6, [](size_t) { return bank::GradeChoice{-1, 20}; });
        True("global off overrides local radius", road.grades.empty());
        bank::SmoothGrades(road, 30, 6);
        Near("auto restored", H(road,10,0), sign * .85);
        bank::SmoothGrades(road, 0, 6);
        Near("disabled", H(road,10,0), sign);
    }
    // a 90 degree bend: east along z = 0 (level 10), then +z (10 -> 12 over 20 m). R 10: PC (10, 0), PT (20, 10),
    // centre (10, 10); turn +1. The arc rises evenly from 10.0 at the PC to 11.0 at the PT.
    const auto al = A(F({{0, 0, 10}, {20, 0, 10}, {20, 20, 12}}), 10);
    {
        auto road = bank::Make(al, 0, 0);
        bank::SmoothGrades(road, 30, 20, [](size_t i) { return i == 0 ? 15. : -1.; });
        True("both ends of bend limited by adjacent straights", road.grades.size() == 2 &&
            std::fabs(road.grades[0].half - 5) < 1e-6 && std::fabs(road.grades[1].half - 5) < 1e-6);
        True("radial respects adjacent straight before global cap",
            std::fabs(bank::StepGrade(10, road.grades[0].limit, 1) - 10) < 1e-6);
        bank::SmoothGrades(road, 30, 6, [](size_t) { return 15.; });
        True("manual respects global cap", road.grades.size() == 2 && road.grades[0].half == 3);
        True("radial stops at configured cap", bank::StepGrade(6, road.grades[0].limit, 1) == 6);
        True("radial reaches fractional cap", bank::StepGrade(4, 4.12, 1) == 4.12);
        True("radial holds fractional cap", bank::StepGrade(4.12, 4.12, 1) == 4.12);
        True("old oversized setting steps down immediately", bank::StepGrade(20, 4.12, -1) == 3.5);
        True("disabled smoothing", bank::StepGrade(0, 0, 1) == 0);
        bank::SmoothGrades(road, 30, 6, [](size_t) { return bank::GradeChoice{-1, 100}; });
        True("one radius handles unequal PC and PT grade changes", road.grades.size() == 2 &&
            road.grades[0].half == 3 && std::fabs(road.grades[1].half - (0.1 - 1 / (5 * std::acos(-1.))) * 50) < 1e-6);
    }
    True("one curved bend", al.bends.size() == 1 && al.bends[0].st == align::Ok && al.bends[0].turn == 1);
    {
        auto s = bank::Make(al, 4, 20);
        s.cv[0] = bank::ShiftedBy(s.cv[0], -15);
        s.closed = true;
        auto ticks = bank::Ticks(s, 1);
        bool nearEnd = false;
        for (const auto& tick : ticks) if (tick.z > 15) nearEnd = true;
        True("closed runoff draws ticks across seam", nearEnd);
    }
    {
        const bank::Surface s = bank::Make(al, 0, 20);
        True("curved", s.Curved());
        Near("level: on the arc at its middle", H(s, 10 + 7.0710678, 10 - 7.0710678), 10.5);
        Near("level: 3 m outside the arc's middle", H(s, 10 + 9.1923882, 10 - 9.1923882), 10.5);
        Near("level: at the PC", H(s, 10, 0), 10.0);
        Near("level: at the PT", H(s, 20, 10), 11.0);
        Near("level: tangent 2 m beside the PC side", H(s, 5, -2), 10.0);
        Near("level: past the end the grade carries on (+0.1 x 10 m)", H(s, 20, 30), 13.0);
        Near("level: before the start (level leg)", H(s, -40, 1), 10.0);
        // the chord would put (17.07, 2.93) on the straight legs' corner blend; the arc is 2.93 m in from the corner
        Near("level: on the leg after the PT (grade 0.1)", H(s, 20, 15), 11.5);
    }
    {
        const bank::Surface s = bank::Make(al, 4, 20);
        Near("bank 4%: arc middle unchanged on the centreline", H(s, 10 + 7.0710678, 10 - 7.0710678), 10.5);
        Near("bank 4%: 1 m outside the arc is 4 cm higher", H(s, 10 + 7.7781746, 10 - 7.7781746), 10.54);
        Near("bank 4%: 1 m inside the arc is 4 cm lower", H(s, 10 + 6.3639610, 10 - 6.3639610), 10.46);
        Near("bank 4%: tangent 5 m before the PC, 1 m outside (75 %)", H(s, 5, -1), 10.03);
        Near("bank 4%: tangent 5 m before the PC, 1 m inside", H(s, 5, 1), 9.97);
        Near("bank 4%: 25 m before the PC: level again", H(s, -15, -1), 10.0);
        Near("bank 4%: cross at the PC is full", bank::Cross(s, 10), -0.04);
        Near("bank 4%: cross 10 m after the PT is half", bank::Cross(s, 10 + 10 * align::kPi / 2 + 10), -0.02);
        double h, gx, gz;
        True("gradient", bank::HeightGrad(s, 5, 0, &h, &gx, &gz));
        Near("gradient: along the level tangent, dh/dx", gx, 0.0, 1e-4);
        Near("gradient: across, dh/dz = -0.03 (outside, -z, higher)", gz, -0.03, 1e-4);
        True("gradient: null outputs are fine", bank::HeightGrad(s, 5, 0, &h, nullptr, nullptr));
        // no jumps: walk the area around the road in 5 cm steps; the surface is continuous within 5 m of it (nearer the
        // curve's centre the arc's grade steepens by R / r, as stations bunch up)
        double worst = 0;
        for (double z = -8; z <= 8; z += 0.5)
            for (double x = -5; x < 28; x += 0.05) {
                bank::Where w; double a, b;
                if (!bank::Height(s, x, z, &a, &w) || w.d > 5 || !bank::Height(s, x + 0.05, z, &b)) continue;
                worst = std::max(worst, std::fabs(b - a));
            }
        for (double x = -5; x <= 28; x += 0.5)
            for (double z = -8; z < 28; z += 0.05) {
                bank::Where w; double a, b;
                if (!bank::Height(s, x, z, &a, &w) || w.d > 5 || !bank::Height(s, x, z + 0.05, &b)) continue;
                worst = std::max(worst, std::fabs(b - a));
            }
        True("continuous: no step over 1 cm per 5 cm within 5 m of the road", worst < 0.01);
        printf("     (largest change per 5 cm: %.4f m)\n", worst);
        // the drawing: ticks on the high side, the outside of the curve
        auto t = bank::Ticks(s, 2);
        True("ticks drawn", !t.empty());
        bool outside = true;
        for (auto& k : t) {
            // on the arc the high side points away from the centre (10, 10); on the tangents away from it too
            const double ox = k.x - 10, oz = k.z - 10;
            if (ox * k.hx + oz * k.hz <= 0) outside = false;
        }
        True("ticks: every tick points to the outside of the curve", outside);
        Near("ticks: the road starts 10 m before the PC: half bank there", t.front().f, 0.5);
        Near("ticks: full bank mid-curve", t[t.size() / 2].f, 1.0);
    }
    {   // reverse curves (left then right) with 10 m of tangent between: level at the middle of it
        const auto r = A(F({{0, 0, 10}, {30, 0, 10}, {30, 30, 10}, {60, 30, 10}}), 10);
        True("reverse: two curved bends, turns +1 and -1",
             r.bends.size() == 2 && r.bends[0].turn == 1 && r.bends[1].turn == -1 && r.bends[0].st == align::Ok && r.bends[1].st == align::Ok);
        const bank::Surface s = bank::Make(r, 5, 20);
        bank::Where w; double h;
        bank::Height(s, 30, 15, &h, &w);
        Near("reverse: cross-slope at the middle of the short tangent", bank::Cross(s, w.s), 0.0, 1e-9);
        Near("reverse: first curve full bank", bank::Cross(s, s.cv[0].sPC + 1), -0.05);
        Near("reverse: second curve full bank, other side", bank::Cross(s, s.cv[1].sPC + 1), 0.05);
    }
    {   // a straight road and a too-tight bend: nothing curved, the hook leaves them to the game
        const auto st = A(F({{0, 0, 10}, {10, 0, 10}, {20, 0, 11}}), 10);
        True("straight road: not curved", !bank::Make(st, 4, 20).Curved());
        const auto ti = A(F({{0, 0, 10}, {1, 0, 10}, {1, 1, 10}}), 10);
        True("too tight: not curved", !bank::Make(ti, 4, 20).Curved());
        True("one stick: no surface", bank::Make(A(F({{0, 0, 10}}), 10), 4, 20).el.empty());
    }
    {   // bad settings are clamped
        const bank::Surface s = bank::Make(al, NAN, -5);
        Near("manual bank caps at 100 (45 deg)", bank::Make(al, 120, 0).e, 1.0);
        Near("auto bank caps at 100 (45 deg)", bank::AutoPct(80, 10, 120), 100);
        Near("PctToDeg(100) is 45 deg", bank::PctToDeg(100), 45.0, 1e-9);
        Near("30 degree slope", bank::DegToPct(30), 100 / std::sqrt(3.), 1e-9);
        Near("bank steps by angle, not slope", bank::PctToDeg(bank::StepBankPct(bank::DegToPct(25.75), 1)), 26.25, 1e-9);
        Near("bank steps cap at 45 deg", bank::StepBankPct(99.99, 1), 100, 1e-9);
        Near("bank steps stop at level", bank::StepBankPct(.1, -1), 0, 1e-9);
        Near("NaN bank is 0", s.e, 0);
        Near("negative runoff is 0", s.runoff, 0);
        const bank::Surface t = bank::Make(al, 4, 0);
        Near("runoff 0: tangent right before the PC is level", bank::Cross(t, 9.9), 0);
    }
    // ---- per-curve bank (each bend its own e), runoff share on the tangent, edges
    {   // the 90 degree bend at 4 %, two thirds of a 20 m runoff on the tangent (AASHTO's usual), the rest on the curve
        const bank::Surface s = bank::Make(al, 4, 20, 0.67);
        const auto& c = s.cv[0];                                  // PC at 10, PT at 10 + 15.708
        Near("runoff 2/3: level at PC - 13.4", c.sLevelIn, 10 - 13.4, 1e-9);
        Near("runoff 2/3: full bank from PC + 6.6", c.sFullIn, 16.6, 1e-9);
        Near("runoff 2/3: full bank until PT - 6.6", c.sFullOut, 10 + 5 * align::kPi - 6.6, 1e-9);
        Near("runoff 2/3: level again at PT + 13.4", c.sLevelOut, 10 + 5 * align::kPi + 13.4, 1e-9);
        Near("runoff 2/3: at the PC, 67 % of the bank", bank::Cross(s, 10), -0.04 * 0.67, 1e-9);
        Near("runoff 2/3: 5 m before the PC, 42 %", bank::Cross(s, 5), -0.04 * 0.42, 1e-9);
        Near("runoff 2/3: mid-curve full", bank::Cross(s, 10 + 2.5 * align::kPi), -0.04, 1e-9);
        double full = 0; const double q = bank::Cross(s, 12, &full);
        Near("runoff 2/3: the governing curve's bank comes back", full, 0.04, 1e-12);
        Near("runoff 2/3: share 2 m into the curve", std::fabs(q) / full, (15.4) / 20, 1e-9);
        // continuity again, with part of the runoff on the arc
        double worst = 0;
        for (double z = -6; z <= 6; z += 0.5)
            for (double x = -5; x < 28; x += 0.05) {
                bank::Where w; double a, b;
                if (!bank::Height(s, x, z, &a, &w) || w.d > 5 || !bank::Height(s, x + 0.05, z, &b)) continue;
                worst = std::max(worst, std::fabs(b - a));
            }
        True("runoff 2/3: continuous (under 1 cm per 5 cm)", worst < 0.01);
        double lo, hi;
        True("span: covered", bank::Span(s, c, &lo, &hi));
        Near("span: starts at the road's start (runoff starts before it)", lo, 0, 1e-12);
        Near("span: ends at the road's end (runoff runs past it)", hi, s.total, 1e-9);
    }
    {   // a curve too short for its runoff never reaches full bank: the middle peaks at its share
        const bank::Surface s = bank::Make(al, 4, 40, 0.5);
        const double mid = 10 + 2.5 * align::kPi;
        Near("short curve: peak share at the middle", bank::Cross(s, mid), -0.04 * (2.5 * align::kPi + 20) / 40, 1e-9);
        True("short curve: never full", std::fabs(bank::Cross(s, mid)) < 0.04);
    }
    {   // edges: 3 m either side at the design height; the outside (right of travel on a left turn) is high
        const bank::Surface s = bank::Make(al, 6, 20);
        const double mid = 10 + 2.5 * align::kPi;
        bank::Edge L, R; double q = 0;
        True("edges: found", bank::Edges(s, mid, 3, &L, &R, &q));
        Near("edges: cross-slope -6 % (left low)", q, -0.06, 1e-12);
        Near("edges: outside (right) +18 cm", R.y - 10.5, 0.18, 1e-9);
        Near("edges: inside (left) -18 cm", L.y - 10.5, -0.18, 1e-9);
        Near("edges: outside edge 13 m from the centre (R 10 + 3)", std::hypot(R.x - 10, R.z - 10), 13, 1e-9);
        double h = NAN;
        bank::Height(s, R.x, R.z, &h); Near("edges: the surface agrees at the outside edge", h, R.y, 1e-9);
        bank::Height(s, L.x, L.z, &h); Near("edges: the surface agrees at the inside edge", h, L.y, 1e-9);
        True("edges: in the runoff", bank::Edges(s, 5, 3, &L, &R, &q));
        Near("edges: 5 m before the PC, 75 % of 6 %", q, -0.045, 1e-12);
        bank::Height(s, R.x, R.z, &h); Near("edges: the surface agrees in the runoff", h, R.y, 1e-9);
    }
    {   // reverse curves with their own banks: 3 % then 6 %
        const auto r = A(F({{0, 0, 10}, {30, 0, 10}, {30, 30, 10}, {60, 30, 10}}), 10);
        const bank::Surface s = bank::Make(r, [](const align::Bend& b) { return b.n == 2 ? 3.0 : 6.0; }, 20);
        Near("per curve: the surface's largest bank", s.e, 0.06, 1e-12);
        Near("per curve: first curve's own bank", s.cv[0].e, 0.03, 1e-12);
        Near("per curve: second curve's own bank", s.cv[1].e, 0.06, 1e-12);
        Near("per curve: first curve full at 3 %", bank::Cross(s, s.cv[0].sPC + 1), -0.03, 1e-12);
        Near("per curve: second curve full at 6 %, other side", bank::Cross(s, s.cv[1].sPC + 1), 0.06, 1e-12);
        const double m = (s.cv[0].sPT + s.cv[1].sPC) * 0.5;      // 5 m from each: 75 % of each, opposite ways
        Near("per curve: middle of the short tangent: halfway from -3 % to +6 %", bank::Cross(s, m), 0.015, 1e-12);
        // it passes through level once between them, nearer the gentler curve
        double prev = bank::Cross(s, s.cv[0].sPT), zero = NAN;
        for (double st = s.cv[0].sPT; st <= s.cv[1].sPC; st += 0.01) {
            const double q = bank::Cross(s, st);
            if (prev < 0 && q >= 0 && std::isnan(zero)) zero = st;
            prev = q;
        }
        True("per curve: passes through level between the curves", std::isfinite(zero));
        Near("per curve: level point a third of the way, nearer the 3 % curve", zero - s.cv[0].sPT, 10.0 / 3, 0.02);
        double worst = 0, last = bank::Cross(s, 0);
        for (double st = 0; st <= s.total; st += 0.01) { const double q = bank::Cross(s, st); worst = std::max(worst, std::fabs(q - last)); last = q; }
        True("per curve: the cross-slope has no jumps along the road", worst < 0.0005);
        // one bend at 0: no bank on it; its neighbour's runoff still reaches over
        const bank::Surface z = bank::Make(r, [](const align::Bend& b) { return b.n == 2 ? 0.0 : 5.0; }, 20);
        Near("per curve: a 0 % bend has no full bank of its own", bank::Cross(z, z.cv[0].sPC + 1), 0, 1e-12);
        Near("per curve: from the level bend straight up to the banked one: halfway", bank::Cross(z, z.cv[0].sPT + 5), 0.025, 1e-12);
        Near("per curve: far from the banked bend, level", bank::Cross(z, 0), 0, 1e-12);
        True("per curve: ticks only where banked", !bank::Ticks(z, 1).empty());
        double lo, hi; True("per curve: a 0 % curve has no span", !bank::Span(z, z.cv[0], &lo, &hi));
        // everyone at 0 % (the default with no setting): nothing banked, still curved for the blades
        const bank::Surface n = bank::Make(r, [](const align::Bend&) { return 0.0; }, 20);
        True("per curve: none banked: curved, not banked", n.Curved() && !n.Banked());
        Near("per curve: none banked: level everywhere", bank::Cross(n, n.cv[0].sPC + 1), 0, 1e-12);
    }
    {   // two left turns with a short tangent between (a broken back): the bank stays on across it
        const auto r = A(F({{0, 0, 10}, {20, 0, 10}, {30, 10, 10}, {30, 30, 10}}), 10);
        const bank::Surface s = bank::Make(r, 4, 20);
        True("same way: two curves, both left", s.cv.size() == 2 && s.cv[0].turn == s.cv[1].turn);
        const double m = (s.cv[0].sPT + s.cv[1].sPC) * 0.5;
        double full = 0;
        Near("same way: still full bank mid-tangent", bank::Cross(s, m, &full), -0.04, 1e-12);
        Near("same way: governed by 4 %", full, 0.04, 1e-12);
    }
    {   // bank from a design speed (research section 1.1 / 1.4; e_max 8 %)
        Near("speed: f_max at 20 km/h", bank::FMax(20), 0.18, 1e-12);
        Near("speed: f_max at 45 km/h (between 40 and 50)", bank::FMax(45), 0.165, 1e-12);
        Near("speed: f_max below the table: the 20 km/h row", bank::FMax(10), 0.18, 1e-12);
        Near("speed: f_max above the table: the 80 km/h row", bank::FMax(120), 0.14, 1e-12);
        Near("speed: delta at 40 km/h", bank::DeltaMax(40), 0.0070, 1e-12);
        Near("speed: R min 20 km/h at 8 % (research: 12 m)", bank::RMin(20, 8), 400.0 / (127 * 0.26), 1e-9);
        Near("speed: R min 40 km/h at 8 % (research: 50 m)", bank::RMin(40, 8), 50.39, 0.01);
        Near("speed: R min 60 km/h at 8 % (research: 123 m)", bank::RMin(60, 8), 123.0, 0.5);
        Near("speed: R min off (0 km/h)", bank::RMin(0, 8), 0, 1e-12);
        Near("speed: auto off (0 km/h) is 0 %", bank::AutoPct(0, 15, 8), 0, 1e-12);
        Near("speed: below R min gets e_max", bank::AutoPct(40, 20, 8), 8, 1e-12);
        Near("speed: at R min, e_max", bank::AutoPct(40, bank::RMin(40, 8), 8), 8, 1e-12);
        Near("speed: 30 km/h R 50: 6.5 % (research table)", bank::AutoPct(30, 50, 8), 6.5, 1e-12);
        Near("speed: 30 km/h R 75: 5.0 % (research table)", bank::AutoPct(30, 75, 8), 5.0, 1e-12);
        Near("speed: 50 km/h R 150: 6.5 % (research table)", bank::AutoPct(50, 150, 8), 6.5, 1e-12);
        Near("speed: 20 km/h R 200: 1.0 % (research table)", bank::AutoPct(20, 200, 8), 1.0, 1e-12);
        // 20 km/h R 15: x = 12.11 / 15 = 0.807, e = 8 (2x - x^2) = 7.70 -> rounded UP to 8.0 (the table rounds to 7.5)
        Near("speed: 20 km/h R 15: 7.70 rounded up to 8.0", bank::AutoPct(20, 15, 8), 8.0, 1e-12);
        Near("speed: e_max 6 % caps it", bank::AutoPct(20, 15, 6), 6.0, 1e-12);
        Near("speed: e_max 7.3 %: never past e_max after rounding up", bank::AutoPct(20, 15, 7.3), 7.3, 1e-12);
        // always a multiple of 0.5 % and falling as R grows
        bool steps = true, falls = true; double last = 99;
        for (double R = 10; R <= 2000; R += 7) {
            const double e = bank::AutoPct(40, R, 8);
            if (std::fabs(e * 2 - std::round(e * 2)) > 1e-9) steps = false;
            if (e > last + 1e-9) falls = false;
            last = e;
        }
        True("speed: auto bank in 0.5 % steps", steps);
        True("speed: auto bank never rises with R", falls);
        True("speed: a very flat curve still gets 0.5 % (rounded up)", bank::AutoPct(40, 5000, 8) == 0.5);
        // runoff from the relative gradient: (W/2) e / delta, at least 10 m
        Near("runoff: 6 m road, 8 %, 20 km/h: 3 x 0.08 / 0.008 = 30 m", bank::AutoRunoff(6, 0.08, 20), 30, 1e-9);
        Near("runoff: 8 m road, 7 %, 40 km/h: 4 x 0.07 / 0.007 = 40 m", bank::AutoRunoff(8, 0.07, 40), 40, 1e-9);
        Near("runoff: small bank: at least 10 m", bank::AutoRunoff(6, 0.01, 20), 10, 1e-12);
        Near("runoff: speed off uses the 20 km/h row", bank::AutoRunoff(6, 0.08, 0), 30, 1e-9);
        // Make with a per-curve runoff: each curve its own length
        const auto r = A(F({{0, 0, 10}, {60, 0, 10}, {60, 60, 10}, {120, 60, 10}}), 10);
        const bank::Surface s = bank::Make(r, [](const align::Bend& b) { return b.n == 2 ? 2.0 : 8.0; }, 20, 0.67,
                                           [](const bank::Curve& c) { return bank::AutoRunoff(6, c.e, 20); });
        Near("runoff per curve: 2 % gets the 10 m minimum", s.cv[0].len, 10, 1e-9);
        Near("runoff per curve: 8 % gets 30 m", s.cv[1].len, 30, 1e-9);
        Near("runoff per curve: level point 0.67 x 30 before the PC", s.cv[1].sPC - s.cv[1].sLevelIn, 20.1, 1e-9);
        Near("runoff per curve: full bank 0.33 x 30 after the PC", s.cv[1].sFullIn - s.cv[1].sPC, 9.9, 1e-9);
        Near("runoff per curve: at the PC 67 % of 8 %", bank::Cross(s, s.cv[1].sPC), 0.08 * 0.67, 1e-9);
        const bank::Surface f = bank::Make(r, [](const align::Bend&) { return 8.0; }, 20, 0.67);
        Near("runoff: no per-curve rule: the one length", f.cv[0].len, 20, 1e-12);
        // the auto bank fed from each bend's radius, as the mod does with a design speed
        const auto r2 = align::Build(F({{0, 0, 10}, {200, 0, 10}, {200, 200, 10}, {400, 200, 10}}), 0,
                                     [](const stake::P& q) { return q.n == 2 ? 30.0 : 75.0; }, 5);
        const bank::Surface a = bank::Make(r2, [](const align::Bend& b) { return bank::AutoPct(30, b.R, 8); }, 20, 0.67);
        Near("auto: R 30 at 30 km/h: 8 %", a.cv[0].e, 0.08, 1e-12);
        Near("auto: R 75 at 30 km/h: 5 %", a.cv[1].e, 0.05, 1e-12);
    }
    // auto-shoulder: clamping banked cross-slope past halfWidth keeps shoulders flat instead of plunging
    {
        const auto r = A(F({{0, 0, 10}, {60, 0, 10}, {60, 60, 10}}), 20);
        bank::Surface s = bank::Make(r, 45.0, 20);
        s.halfWidth = 4.0;
        const double mid = (s.cv[0].sPC + s.cv[0].sPT) * 0.5;
        double cx = 0, cz = 0, cy = 0, tx = 0, tz = 0;
        True("shoulder: centreline midpoint valid", bank::At(s, mid, &cx, &cz, &cy, &tx, &tz));
        const double nx = -tz, nz = tx;   // left normal
        const double q = bank::Cross(s, mid);
        double hIn = 0, hEdge = 0, hFar = 0, hFarOpp = 0;
        True("shoulder: inside halfWidth", bank::Height(s, cx + nx * 2.0, cz + nz * 2.0, &hIn));
        True("shoulder: at edge", bank::Height(s, cx + nx * 4.0, cz + nz * 4.0, &hEdge));
        True("shoulder: past edge (+10 m)", bank::Height(s, cx + nx * 10.0, cz + nz * 10.0, &hFar));
        True("shoulder: past opposite edge (-10 m)", bank::Height(s, cx - nx * 10.0, cz - nz * 10.0, &hFarOpp));
        Near("shoulder: inside +2 m uses full bank", hIn, cy + q * 2.0, 1e-4);
        Near("shoulder: at +4 m uses edge height", hEdge, cy + q * 4.0, 1e-4);
        Near("shoulder: at +10 m clamps flat to +4 m edge", hFar, hEdge, 1e-4);
        Near("shoulder: at -10 m clamps flat to -4 m edge", hFarOpp, cy - q * 4.0, 1e-4);
    }
    printf(g_fail ? "%d FAILED\n" : "all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
