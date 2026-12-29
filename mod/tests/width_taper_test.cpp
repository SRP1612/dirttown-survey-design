// width_taper_test.cpp - a chosen distance over which a leg's edges take over from the previous leg's width (DT-0522).
// The one station profile feeds the drawing, footprint, snapping, quantities, tracking and bakes, so all are checked.
#include "../src/independent_edit.h"
#include "../src/edgesnap.h"
#include "../src/readout.h"
#include "../src/road_target.h"
#include "../src/proj.h"
#include "../src/volumes.h"
#include "../src/bake.h"
#include "../src/saved_roads.h"
#include "../src/stakeless.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-66s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static bank::Surface Surface(const stake::Feature& f, const bank::RoadWidths& w, const independent::RoadSettings& opt = {}) {
    return independent::RoadSurface(independent::RoadAlignment(f,0,opt),opt,w);
}
static double At(const bank::Surface& s, double st) { return bank::WidthAt(s,st,6); }
// widths strictly in order over the whole road, a point at every element boundary and no step between samples
static bool Sound(const bank::Surface& s, double steepest) {
    double prev = -1;
    for (const auto& w : s.widths) { if (!(w.first > prev) || !bank::ValidSides({w.second,w.shift})) return false; prev = w.first; }
    if (s.widths.empty() || s.widths.front().first != 0 || std::fabs(prev-s.total) > 1e-9) return false;
    for (const auto& e : s.el)
        if (std::none_of(s.widths.begin(),s.widths.end(),[&](const auto& w){ return std::fabs(w.first-e.s0) < 1e-9; })) return false;
    for (double st = .01; st <= s.total; st += .01)
        if (std::fabs(At(s,st)-At(s,st-.01)) > steepest*.01+1e-9) return false;
    return !s.closed || std::fabs(At(s,0)-At(s,s.total)) < 1e-9;
}
static bool Covered(const bank::Surface& s, double x, double z) {
    bank::Where w;
    return bank::Locate(s,x,z,&w) && junction::Road::ContainsAt(s,6,w,x,z,0);
}

constexpr double kFt = .3048, k20 = 20*kFt, k30 = 30*kFt;

int main() {
    // The report: 20 ft into 30 ft. East along x with IDs out of order on purpose.
    stake::Feature road; road.area = 0; road.elementId = 1;
    road.pts = {{0,0,10,1,7},{40,0,10,2,2},{80,0,10,3,9},{120,0,10,4,4}};
    bank::RoadWidths widths;
    bank::SetLegWidth(widths,0,7,2,k20); bank::SetLegWidth(widths,0,2,9,k30); bank::SetLegWidth(widths,0,9,4,k30);
    {   // Width controls send metric text to the same validator in both editors.
        using E = independent::Event;
        readout::standard = true;
        independent::Editor ed;
        auto& p = ed.project;
        p.Create(0,false).pts = road.pts; p.nextId = 10;
        independent::Ref selected{0,2}; independent::Options opt; std::string error;
        auto change = [&](E e, double metres) {
            e.value = settings_spec::WidthValue(metres);
            return ed.Apply(independent::Design(p),e,selected,opt,40,[](const auto&,auto&) { return true; },error);
        };
        E whole{E::WholeRoadWidth}; whole.refs = {{0,2}};
        E leg{E::SegmentWidth}; leg.refs = {{0,2},{0,9}};
        True("enter 20 ft", change(whole,readout::Metres(20)));
        const auto base = bank::RoadWidthKey(0,0,0);
        Near("no centimetre rounding", p.widths.at(base).total, k20, 1e-9);
        for (int i = 0; i < 10; ++i)
            True("widen one foot",change(whole,p.widths.at(base).total + readout::WidthStepM()));
        Near("ten steps from 20 ft reach 30 ft", p.widths.at(base).total, k30, 1e-9);
        double w = p.widths.at(base).total;
        for (int i = 0; i < 10; ++i) {
            True("narrow one leg a foot",change(leg,w - readout::WidthStepM()));
            w = bank::LegSides(p.widths,0,2,9,0).total;
        }
        independent::Project back;
        True("widths survive reload", independent::Decode(independent::Encode(p),&back) && back.widths == p.widths);
        Near("leg back at 20 ft", w, k20, 1e-9);
        readout::standard = false;
        Near("metric step", readout::WidthStepM(), 0.5);
    }
    const auto usual = Surface(road,widths);
    Near("no taper: the ease starts 2 m before the point", At(usual,38), k20);
    Near("no taper: and ends 2 m after it", At(usual,42), k30);
    {
        auto f = road; stake::SetTaper(f.tapers,2,9,20);
        const auto s = Surface(f,widths);
        Near("the previous leg keeps its width up to the point", At(s,40), k20);
        Near("half way", At(s,50), (k20+k30)*.5);
        Near("full width at the chosen distance", At(s,60), k30);
        Near("and after it", At(s,79), k30);
        True("profile is continuous", Sound(s,(k30-k20)/20));
        // the consumers agree half way along: 25 ft wide, 3.81 m each side
        const double half = (k20+k30)*.25;
        True("footprint", Covered(s,50,half-.02) && !Covered(s,50,half+.02));
        True("surface snap", roadtarget::Surface({s},3,50,-half+.02).ok && !roadtarget::Surface({s},3,50,-half-.02).ok);
        double target;
        True("blade target", trial::Target(s,50,half-.02,&target) && !trial::Target(s,50,half+.02,&target) &&
                             trial::Target(s,65,k30*.5-.02,&target) && !trial::Target(s,35,k20*.5+.02,&target));
        const auto hit = edgesnap::Nearest({s},3,50,half+1,30,true);
        const bank::Where w = [&]{ bank::Where at; bank::Locate(s,hit.x,hit.z,&at); return at; }();
        True("edge snap lies on the taper", hit.ok && std::fabs(std::fabs(hit.z)-bank::HalfAt(s,w.s,6,w.off)) < 1e-6 && hit.x > 49 && hit.x < 51);
        stake::Design d; d.f = {f};
        const auto view = proj::Build(d,{s});
        double y; std::string on;
        True("cut and fill", proj::Elevation(view,50,half-.02,3,&y,&on) && !proj::Elevation(view,50,half+.02,3,&y,&on));
        vol::Surface surface; surface.Set(view.d,{});
        vol::Hit v;
        True("volumes", surface.At(50,half-.02,{},&v) && !surface.At(50,half+.02,{},&v));
        bake::Options o; o.width = 6;
        const auto b = bake::Bake(s,o);
        True("bake matches the tapered road", b.ok && bake::Verify(s,b.pts,bake::PadTin(b.pts),6).ok);
        stake::Feature pad; std::string why;
        bool edges = road_strip::Build(s,6,&pad,&why);
        for (const auto& q : pad.pts) { bank::Where at; bank::Locate(s,q.x,q.z,&at); edges = edges && std::fabs(at.d-bank::HalfAt(s,at.s,6,at.off)) < 1e-6; }
        True("strip edges lie on the taper", edges && !pad.pts.empty());
        // stationing direction: the stored end stays on the same ground when the road is reversed
        auto back = f; std::reverse(back.pts.begin(),back.pts.end());
        const auto r = Surface(back,widths);
        bool sameGround = true;
        for (double st = 0; st <= 120; st += .5) sameGround = sameGround && std::fabs(At(r,120-st)-At(s,st)) < 1e-9;
        True("reversing the road moves no edge", sameGround && stake::LegTaper(back.tapers,9,2) == -20);
    }
    {   // narrowing works the same way, and a negative length runs back from the end of the leg
        auto f = road; stake::SetTaper(f.tapers,7,2,-10);
        const auto s = Surface(f,widths);
        Near("back from the end: starts 10 m before", At(s,30), k20);
        Near("back from the end: complete at the point", At(s,40), k30);
        stake::SetTaper(f.tapers,2,9,20);
        const auto both = Surface(f,widths);
        Near("both legs chosen: meet at the mean", At(both,40), (k20+k30)*.5);
        True("both legs chosen: each keeps its length", std::fabs(At(both,30)-k20) < 1e-9 && std::fabs(At(both,60)-k30) < 1e-9 && At(both,59) < k30 && At(both,31) > k20);
    }
    {   // too long: ends at the leg's end, or where the next width change begins
        auto f = road; stake::SetTaper(f.tapers,2,9,500);
        const auto s = Surface(f,widths);
        Near("clamped: reaches full width at the next point", At(s,80), k30);
        Near("clamped: still changing half way", At(s,60), (k20+k30)*.5);
        auto w = widths; bank::SetLegWidth(w,0,9,4,k20);
        const auto t = Surface(f,w);
        Near("clamped: full width where the next ease begins", At(t,78), k30);
        Near("the next point keeps its 2 m ease", At(t,82), k20);
        stake::SetTaper(f.tapers,9,4,30);
        const auto u = Surface(f,w);
        Near("a chosen next taper leaves the whole leg", At(u,80), k30);
        Near("and runs down its own leg", At(u,95), (k20+k30)*.5);
        True("clamped profiles are continuous", Sound(s,1) && Sound(t,2) && Sound(u,1));
    }
    {   // sides are independent, and a leg on the road's own width can carry a taper
        auto f = road; stake::SetTaper(f.tapers,2,9,20); stake::SetTaper(f.tapers,9,4,10);
        bank::RoadWidths w; bank::SetLegWidth(w,0,2,9,bank::Sides(3,8));
        const auto s = Surface(f,w);
        const auto mid = bank::SidesAt(s,50,6), out = bank::SidesAt(s,85,6);
        Near("unchanged side stays put", mid.Left(), 3); Near("changed side is half way", mid.Right(), 5.5);
        Near("following leg without its own width: left", out.Left(), 3); Near("following leg: right", out.Right(), 5.5);
    }
    {   // nothing chosen, or nothing to change: exactly the earlier surface
        auto f = road; stake::SetTaper(f.tapers,2,9,20); stake::SetTaper(f.tapers,2,9,0);
        True("zero removes the record", f.tapers.empty() && Surface(f,widths).widths == usual.widths && Surface(f,widths).el == usual.el);
        stake::SetTaper(f.tapers,9,4,20);
        const auto s = Surface(f,widths);
        True("equal widths: a taper changes nothing", s.widths == usual.widths);
        f.tapers.clear(); stake::SetTaper(f.tapers,2,9,20);
        True("no width of its own anywhere: no profile", Surface(f,{}).widths.empty());
    }
    {   // bends: a leg starts abreast of its point, the middle of the arc
        independent::RoadSettings opt; opt.bankPct = 6; opt.radius = 25;
        stake::Feature f; f.area = 0; f.elementId = 1;
        f.pts = {{0,0,10,1,1},{80,0,12,2,2},{80,80,14,3,3},{160,80,14,4,4}};
        bank::RoadWidths w; bank::SetLegWidth(w,0,1,2,5); bank::SetLegWidth(w,0,2,3,8); bank::SetLegWidth(w,0,3,4,5);
        const auto before = Surface(f,w,opt);
        stake::SetTaper(f.tapers,2,3,30);
        const auto s = Surface(f,w,opt);
        const double mid = (s.cv[0].sPC+s.cv[0].sPT)*.5;
        Near("bend: narrow to the middle", At(s,mid), 5); Near("bend: half way", At(s,mid+15), 6.5); Near("bend: done", At(s,mid+30), 8);
        True("bend: the other bend is untouched", s.widths.back() == before.widths.back() &&
             std::fabs(At(s,(s.cv[1].sPC+s.cv[1].sPT)*.5)-At(before,(s.cv[1].sPC+s.cv[1].sPT)*.5)) < 1e-9);
        True("bend: continuous", Sound(s,.12));
        bake::Options o; o.width = 6;
        const auto b = bake::Bake(s,o);
        True("bend: bake matches", b.ok && bake::Verify(s,b.pts,bake::PadTin(b.pts),6).ok);
        bool snaps = true;
        for (double st = 2; st < s.total-2; st += 3) for (int side : {1,-1}) {   // each arc and straight is searched on its own
            bank::Edge l,r; bank::Edges(s,st,At(s,st)*.5,&l,&r);
            const auto& q = side > 0 ? l : r;
            const auto hit = edgesnap::Nearest({s},3,q.x,q.z,5,true);
            snaps = snaps && hit.ok && std::hypot(hit.x-q.x,hit.z-q.z) < .02;
        }
        True("bend: edge snap follows the taper round it", snaps);
        // the widest place can now be the middle of a bend: a fold there is still refused
        opt.radius = 6;
        auto tight = f; tight.tapers.clear(); stake::SetTaper(tight.tapers,1,2,1); stake::SetTaper(tight.tapers,2,3,1);
        bank::RoadWidths wide; bank::SetLegWidth(wide,0,1,2,14); bank::SetLegWidth(wide,0,2,3,4); bank::SetLegWidth(wide,0,3,4,4);
        True("a bend too tight for its width is refused", !bake::Bake(Surface(tight,wide,opt),o).ok);
    }
    {   // loops: the seam is not a point, wherever it falls
        stake::Feature loop; loop.area = 0; loop.elementId = 1; loop.closed = true;
        loop.pts = {{0,0,10,1,1},{60,0,10,2,2},{60,40,10,3,3},{0,40,10,4,4}};
        for (int i = 0; i < 4; ++i) for (const double m : {25.,500.,-25.,-500.}) for (const double radius : {1.,15.}) {
            independent::RoadSettings opt; opt.radius = radius;
            bank::RoadWidths w; const uint32_t a = i+1, b = (i+1)%4+1;
            bank::SetLegWidth(w,0,a,b,9);
            auto f = loop; stake::SetTaper(f.tapers,a,b,m);
            const auto s = Surface(f,w,opt);
            double most = 0; for (double st = 0; st < s.total; st += .1) most = std::max(most,At(s,st));
            if (!Sound(s,3.1) || std::fabs(most-9) > .02) { True("loop leg", false); printf("     leg %d length %g radius %g\n", i, m, radius); }
        }
        True("every leg of a loop tapers across the seam", true);
    }
    {   // authoring, saving and history
        using E = independent::Event;
        independent::Editor ed;
        auto& p = ed.project;
        p.Create(0,false).pts = road.pts; p.nextId = 10; p.widths = widths;
        const auto old = independent::Encode(p);
        True("projects without a taper keep the old format", independent::ProjectVersion(p) == 6 && old.find("taper") == std::string::npos);
        independent::Ref selected{0,2}; independent::Options opt; std::string error;
        auto apply = [&](E e) {
            return ed.Apply(independent::Design(p),e,selected,opt,40,[](const auto& q,auto&) {
                const auto text = independent::Encode(q);
                independent::Project back;
                return !text.empty() && independent::Decode(text,&back) && back.features.front().tapers == q.features.front().tapers &&
                       independent::Encode(back) == text;
            },error);
        };
        auto taper = [&](uint32_t a, uint32_t b) { return stake::LegTaper(p.features.front().tapers,a,b); };
        E e{E::SegmentTaper}; e.refs = {{0,2},{0,9}}; e.x = 12.192;
        True("set 40 ft", apply(e) && taper(2,9) == 12.192 && independent::ProjectVersion(p) == 16);
        True("repeating it adds no history", !apply(e) && ed.undo.size() == 1);
        True("undo returns the exact old file", apply(E{E::Undo}) && independent::Encode(p) == old);
        True("redo", apply(E{E::Redo}) && taper(2,9) == 12.192);
        for (const double bad : {double(NAN),double(INFINITY),1000.1,-1000.1}) { e.x = bad; True("invalid length is refused", !apply(e)); }
        E far_{E::SegmentTaper}; far_.refs = {{0,7},{0,9}}; far_.x = 5;
        True("points that are not neighbours are refused", !apply(far_));
        E autoWidth{E::SegmentWidth}; autoWidth.refs = {{0,2},{0,9}}; autoWidth.value = "auto";
        True("the road's own width keeps the taper", apply(autoWidth) && taper(2,9) == 12.192);
        apply(E{E::Undo});
        auto cut = p;
        independent::InsertPoint(cut,cut.features.front(),2,{60,0,10,0,10});
        const auto& half = cut.features.front().tapers;
        True("a point added in the leg leaves the taper at its start", stake::LegTaper(half,2,10) == 12.192 && stake::LegTaper(half,10,9) == 0);
        independent::Project copy; copy.Create(0,false).pts = {{0,90,10,0,1}}; copy.nextId = 2;
        const bool imported = independent::AppendProject(copy,p,error);
        const auto& f = copy.features.back();
        True("import renumbers it", imported && stake::LegTaper(f.tapers,f.pts[1].id,f.pts[2].id) == 12.192);
        E split{E::PathBreak}; split.refs = {{0,7},{0,2}};
        True("splitting elsewhere keeps it", apply(split) && std::any_of(p.features.begin(),p.features.end(),[](const auto& q){ return stake::LegTaper(q.tapers,2,9) == 12.192; }));
        apply(E{E::Undo});
        // saved roads
        saved_roads::CaptureMeta meta; meta.siteSlug = "site-1"; meta.nowUnix = 1;
        saved_roads::SavedRoad plain, tapered;
        independent::Project without = p; without.features.front().tapers.clear();
        True("capture", saved_roads::CaptureFromProject(p,p.features.front().elementId,meta,tapered,error) &&
                        saved_roads::CaptureFromProject(without,without.features.front().elementId,meta,plain,error));
        independent::Project shelf;
        True("a saved road keeps it", saved_roads::DecodeRoad(tapered,shelf,error) && shelf.features.front().tapers.size() == 1 && tapered.geometryHash != plain.geometryHash);
        E whole{E::WholeRoadWidth}; whole.refs = {{0,2}}; whole.value = "7";
        True("one width for the whole road clears it", apply(whole) && p.features.front().tapers.empty() && independent::ProjectVersion(p) == 6);
        True("undo restores both", apply(E{E::Undo}) && taper(2,9) == 12.192 && p.widths == widths);
        independent::Project bad = p; bad.features.front().tapers[{7,9}] = 3;
        True("a taper without its leg is invalid", !independent::Validate(bad));
        auto text = independent::Encode(p);
        const auto swap = [&](const char* from, const char* to) { auto t = text; t.replace(t.find(from),strlen(from),to); independent::Project q; return independent::Decode(t,&q); };
        True("damaged records are refused", !swap("taper 2 9","taper 9 2") && !swap("12.192","0") && !swap("12.192","nan") && !swap("SDPROJECT 16","SDPROJECT 17"));
    }
    printf("%d failures\n", g_fail);
    return g_fail != 0;
}
