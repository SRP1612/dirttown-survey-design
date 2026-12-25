// road_sides_test.cpp - a leg wider on one side: its points and other edge stay put in the surface, footprint,
// quantities, bakes and junctions, and its sides stay put when a road is reversed, split or renumbered.
#include "../src/independent_edit.h"
#include "../src/edgesnap.h"
#include "../src/road_target.h"
#include "../src/proj.h"
#include "../src/volumes.h"
#include "../src/bake.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-66s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

// East along x: bank.h's left is +z, which is south. IDs are out of order on purpose.
static stake::Feature East() {
    stake::Feature f; f.area = 0; f.elementId = 1;
    f.pts = {{0,0,10,1,7},{20,0,10,2,2},{40,0,10,3,9},{60,0,10,4,4}};
    return f;
}
static bank::Surface Surface(const stake::Feature& f, const bank::RoadWidths& widths, const independent::RoadSettings& opt = {}) {
    return independent::RoadSurface(independent::RoadAlignment(f,0,opt),opt,widths);
}
static bool Covered(const bank::Surface& s, double x, double z) {
    bank::Where w;
    return bank::Locate(s,x,z,&w) && junction::Road::ContainsAt(s,6,w,x,z,0);
}

int main() {
    bank::RoadWidths widths;
    bank::SetLegWidth(widths,0,2,9,bank::Sides(3,8));          // the passing bay: 8 m on the right between #2 and #3
    const auto road = East();
    const auto s = Surface(road,widths);
    bank::Edge l, r;
    {
        True("sample the bay", bank::Edges(s,30,bank::WidthAt(s,30,6)*.5,&l,&r));
        Near("left edge stays", l.z, 3); Near("right edge moves", r.z, -8);
        bool fixed = true, within = true;
        for (double st = 0; st <= 60; st += .25) {
            bank::Edges(s,st,bank::WidthAt(s,st,6)*.5,&l,&r);
            fixed = fixed && std::fabs(l.z-3) < 1e-9;
            within = within && r.z <= -3+1e-9 && r.z >= -8-1e-9;
        }
        True("left edge stays through both tapers", fixed);
        True("right edge tapers between its two widths", within);
        double x,z,y,tx,tz;
        bank::At(s,30,&x,&z,&y,&tx,&tz);
        Near("survey line stays", z, 0);
        True("footprint follows each side", Covered(s,30,-7.9) && !Covered(s,30,-8.1) && Covered(s,30,2.9) && !Covered(s,30,3.1));
        True("neighbouring legs keep their width", Covered(s,5,-2.9) && !Covered(s,5,-3.1));
        const auto hit = edgesnap::Nearest({s},3,30,-9,30,true);
        True("edge snap finds the wide edge", hit.ok && hit.side == -1 && std::fabs(hit.z+8) < 1e-6);
        True("surface snap covers the bay only", roadtarget::Surface({s},3,30,-7).ok && !roadtarget::Surface({s},3,30,4).ok);
    }
    {   // the same ground when the road is reversed
        auto back = road;
        std::reverse(back.pts.begin(),back.pts.end());
        const auto b = Surface(back,widths);
        True("reversing keeps the bay on the same ground", Covered(b,30,-7.9) && !Covered(b,30,3.1));
        bank::Edges(b,30,bank::WidthAt(b,30,6)*.5,&l,&r);
        Near("reversed: the bay is now on the left", l.z, -8); Near("reversed: the other edge", r.z, 3);
    }
    {   // quantities
        stake::Design d; d.f = {road};
        const auto view = proj::Build(d,{s});
        double y; std::string on;
        True("cut and fill covers the bay", proj::Elevation(view,30,-7.5,3,&y,&on) && !proj::Elevation(view,30,-8.5,3,&y,&on));
        True("cut and fill stops at the other edge", proj::Elevation(view,30,2.5,3,&y,&on) && !proj::Elevation(view,30,3.5,3,&y,&on));
        vol::Surface surface; surface.Set(view.d,{});
        vol::Hit hit;
        True("volumes cover the bay", surface.At(30,-7.5,{},&hit) && !surface.At(30,-8.5,{},&hit) && !surface.At(30,3.5,{},&hit));
    }
    {   // the closing leg of a loop runs from the last point back to the first
        stake::Feature loop; loop.area = 0; loop.elementId = 1; loop.closed = true;
        loop.pts = {{0,0,10,1,1},{40,0,10,2,2},{40,40,10,3,3},{0,40,10,4,4}};
        for (const bool flip : {false,true}) {
            auto f = loop;
            if (flip) std::reverse(f.pts.begin(),f.pts.end());
            bank::RoadWidths w;
            bank::SetLegWidth(w,0,4,1,bank::Sides(3,8));       // travel is -z from #4 to #1: its left is +x, its right -x
            const auto c = Surface(f,w);
            True(flip ? "reversed loop: closing leg" : "loop: closing leg keeps its sides",
                 Covered(c,-7.5,20) && !Covered(c,3.5,20) && Covered(c,2.5,20));
        }
    }
    {   // bank: each edge at its own distance from the line, and the bake agrees
        independent::RoadSettings opt; opt.bankPct = 10; opt.radius = 25;
        stake::Feature f; f.area = 0; f.elementId = 1;
        f.pts = {{0,0,10,1,1},{50,0,12,2,2},{50,50,14,3,3}};
        bank::RoadWidths w;
        bank::SetLegWidth(w,0,1,2,bank::Sides(3,5)); bank::SetLegWidth(w,0,2,3,bank::Sides(3,5));
        const auto c = Surface(f,w,opt);
        const double mid = (c.cv[0].sPC+c.cv[0].sPT)*.5, q = bank::Cross(c,mid);
        double x,z,y,tx,tz;
        bank::At(c,mid,&x,&z,&y,&tx,&tz);
        bank::Edges(c,mid,4,&l,&r);
        Near("left edge height", l.y, y+3*q); Near("right edge height", r.y, y-5*q);
        Near("automatic runoff uses the wider side", c.cv[0].len, std::max(opt.runoff,bank::AutoRunoff(10,.1,0)));
        bake::Options o; o.width = 6;
        const auto b = bake::Bake(c,o);
        True("one-sided road bakes", b.ok);
        const auto check = bake::Verify(c,b.pts,bake::PadTin(b.pts),6);
        True("baked pad matches the road", check.ok);
        stake::Feature pad; std::string why;
        True("strip bakes", road_strip::Build(c,6,&pad,&why));
        bool edges = true;
        for (size_t i = 0; i < pad.pts.size(); ++i) {
            bank::Where at;
            bank::Locate(c,pad.pts[i].x,pad.pts[i].z,&at);
            edges = edges && std::fabs(at.off-(i < pad.pts.size()/2 ? -5 : 3)) < 1e-6;
        }
        True("strip edges sit 3 m left and 5 m right", edges);
        // a left turn folds only when its left side is too wide
        opt.radius = 6;
        bank::RoadWidths out, in;
        for (int i = 1; i < 3; ++i) { bank::SetLegWidth(out,0,i,i+1,bank::Sides(3,9)); bank::SetLegWidth(in,0,i,i+1,bank::Sides(9,3)); }
        True("widening the outside of a tight bend bakes", bake::Bake(Surface(f,out,opt),o).ok);
        True("widening its inside is refused", !bake::Bake(Surface(f,in,opt),o).ok);
    }
    {   // a corner without a curve: the mitre keeps each side's width
        auto a = independent::RoadAlignment({}, 0, {});
        a.pts = {{0,0,10,1,1},{20,0,10,2,2},{20,20,10,3,3}};
        a.bends.resize(1);
        const std::vector<bank::Width> legs{bank::Sides(2,4),bank::Sides(2,4)};
        const auto c = bank::Make(a,nullptr,0,1,nullptr,legs);
        True("mitre", bake::EdgePair(c,20,3,&l,&r));
        Near("mitre: left x", l.x, 18); Near("mitre: left z", l.z, 2);
        Near("mitre: right x", r.x, 24); Near("mitre: right z", r.z, -4);
    }
    {   // a branch leaves through the wide side, and its own centre is still its survey line
        for (const double side : {3.,8.}) {
            junction::Road main{Surface(road,widths),6}, branch;
            stake::Feature f; f.area = 1; f.elementId = 2;
            const double sign = side == 8 ? -1 : 1;
            f.pts = {{30,0,10,1,21},{30,40*sign,10,2,22}};
            bank::RoadWidths bw; bank::SetLegWidth(bw,1,21,22,bank::Sides(2,4));
            branch = {Surface(f,bw),6};
            junction::Fork fork; std::string why;
            const bool ok = junction::Build(main,branch,{},&fork,&why);
            True(ok ? "fork fits" : why.c_str(), ok);
            if (!ok) continue;
            Near("branch clears the road at that side's edge", fork.exit, side, 1e-4);
            Near("branch centre", fork.Point(20,0).x, 30);
            Near("branch left and right", std::fabs(fork.Point(20,1).x-fork.Point(20,-1).x), 6);
            Near("branch left edge", std::fabs(fork.Point(20,1).x-30), 2);
        }
    }
    {   // authoring: insert, resize, connect in the other direction, save and load
        using E = independent::Event;
        independent::Editor ed;
        auto& p = ed.project;
        p.Create(0,false).pts = road.pts;
        p.nextId = 10;
        independent::Ref selected{0,2};
        independent::Options opt;
        std::string error;
        auto apply = [&](E e) {
            return ed.Apply(independent::Design(p),e,selected,opt,40,[](const auto& q,auto&) {
                const auto text = independent::Encode(q);
                independent::Project back;
                return !text.empty() && independent::Decode(text,&back) && back.widths == q.widths && independent::Encode(back) == text;
            },error);
        };
        auto sides = [&](uint32_t a, uint32_t b) { return bank::LegSides(p.widths,p.features.front().area,a,b,6); };
        E e{E::SegmentSides}; e.refs = {{0,2},{0,9}}; e.x = 3; e.z = 8;
        True("set both sides", apply(e) && sides(2,9) == bank::SeenSides(3,8) && sides(9,2) == bank::SeenSides(8,3));
        {   // by the compass, whatever the code calls its sides: heading east the right is south, and north is -z
            const auto typed = Surface(p.features.front(),p.widths);
            True("typing RIGHT 8 widens the south edge of an eastbound road", Covered(typed,30,7.9) && !Covered(typed,30,-3.1) && Covered(typed,30,-2.9));
        }
        True("one-sided roads need project version 12", independent::ProjectVersion(p) == 12);
        e.refs = {{0,9},{0,2}}; e.x = 8; e.z = 3;
        auto same = p;
        True("naming the leg the other way swaps left and right", independent::PathEdit(same,e,selected,opt,error) && same.widths == p.widths);
        e.x = 0; True("an edge on the survey line is refused", !apply(e));
        e.x = 20; e.z = 6; True("over 25 m in total is refused", !apply(e));
        E full{E::SegmentWidth}; full.refs = {{0,2},{0,9}}; full.value = "12";
        True("a new full width keeps the difference", apply(full) && sides(2,9) == bank::SeenSides(3.5,8.5));
        full.value = "4";
        True("a narrow full width keeps both sides positive", apply(full) && sides(2,9).Left() > 0 && sides(2,9).total == 4);
        True("undo", apply(E{E::Undo}) && apply(E{E::Undo}) && sides(2,9) == bank::SeenSides(3,8));
        independent::InsertPoint(p,p.features.front(),2,{30,0,10,0,10});
        independent::RetainWidths(p); p.nextId = 11;
        True("a point added in the bay keeps the sides of both halves", sides(2,10) == bank::SeenSides(3,8) && sides(10,9) == bank::SeenSides(3,8));
        independent::Project copy;
        copy.Create(0,false).pts = {{0,90,10,0,1}}; copy.nextId = 2;
        const bool imported = independent::AppendProject(copy,p,error);
        True(imported ? "import" : error.c_str(), imported);
        const auto& f = copy.features.back();
        True("import renumbers without swapping sides", bank::LegSides(copy.widths,f.area,f.pts[1].id,f.pts[2].id,6) == bank::SeenSides(3,8));
        E whole{E::WholeRoadWidth}; whole.refs = {{0,2}}; whole.value = "7";
        True("whole road width evens every leg", apply(whole) && p.widths.size() == 1 && bank::LegSides(p.widths,0,0,0,6) == 7. && independent::ProjectVersion(p) == 6);
        auto bad = p; bad.widths[{0,2,10}] = {6,4};
        True("an edge past the survey line is invalid", !independent::Validate(bad));
    }
    printf("%d failures\n", g_fail);
    return g_fail != 0;
}
