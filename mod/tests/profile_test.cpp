#include "../src/profile.h"
#include "../src/road_section.h"
#include <cassert>
#include <cstdio>
#include <cmath>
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
    // arc chainage (WAVE5 task 5): on a curved road the profile runs along the arcs, as volumes and the overlay do
    {
        stake::Feature r; r.pts = {{0,0,10,1,1},{40,0,12,2,2},{40,40,8,3,3}};   // one 90 degree bend at stick 2
        auto al = align::Build(r, 0, [](const stake::P&) { return 15.0; }, 5);
        auto bs = bank::Make(al, 0.0, 20.0);
        assert(bs.Curved() && bs.total > 0);
        auto chord = profile::Build(r, original, current, 2);
        auto arc = profile::Build(r, original, current, 2, &bs);
        assert(std::fabs(chord.sticks.back().chain - 80) < 1e-9);
        assert(chord.start == 0 && arc.start == 0);
        assert(std::fabs(arc.sticks.back().chain - bs.total) < 0.01 && arc.sticks.back().chain < 80 - 1);   // the arc cuts the corner
        double worst = 0, last = -1;
        for (const auto& q : arc.samples) {                    // every sample: its chainage is its station on the alignment
            bank::Where w; assert(bank::Locate(bs, q.x, q.z, &w));
            worst = std::max(worst, std::fabs(w.s - q.chain));
            assert(w.d < 0.01 && q.chain >= last); last = q.chain;
            double h; assert(bank::Height(bs, q.x, q.z, &h) && std::fabs(h - q.proposed) < 0.01);   // the design height volumes use
        }
        printf("arc chainage: worst %.4f m over %zu samples, length %.2f (chords 80)\n", worst, arc.samples.size(), bs.total);
        assert(worst < 0.01 && std::fabs(arc.samples.back().chain - bs.total) < 0.01);
        // against align.h's geometry, worked out by hand: R 15, 90 degrees: tangent T = 15, arc L = 15 pi / 2
        const double pi = 3.14159265358979, L = 15 * pi / 2;
        assert(std::fabs(al.bends[0].R - 15) < 1e-9 && std::fabs(al.bends[0].L - L) < 1e-9);
        assert(std::fabs(arc.sticks.back().chain - (25 + L + 25)) < 0.01);
        assert(std::fabs(arc.sticks[1].chain - (25 + L / 2)) < 0.01);   // the bend's stick: the middle of its arc
        assert(arc.grades.size() == 2 && std::fabs(arc.grades[0] - 100 * 2 / arc.sticks[1].chain) < 1e-9);
        bank::Surface none; assert(profile::Build(r, original, current, 2, &none).sticks.back().chain == 80);   // no pieces: chords
    }
    // a road that comes back past its own bend stick (1 m from it, nearer than the arc's middle at 6.2 m): the stick
    // stays on its own bend, the sticks in order
    {
        stake::Feature r; r.pts = {{0,0,1,1,1},{40,0,1,2,2},{40,40,1,3,3},{41,40,1,4,4},{41,-20,1,5,5}};
        auto al = align::Build(r, 0, [](const stake::P&) { return 15.0; }, 5);
        auto bs = bank::Make(al, 0.0, 20.0);
        auto p = profile::Build(r, {}, {}, 2, &bs);
        const double pi = 3.14159265358979;
        assert(p.sticks.size() == 5 && std::fabs(p.sticks[1].chain - (25 + 15 * pi / 4)) < 0.01);
        for (size_t k = 1; k < p.sticks.size(); ++k) assert(p.sticks[k].chain > p.sticks[k - 1].chain);
    }
    // tied to another road at the start: the chart is the whole surface (the tie before stick 1), stick 1 on its arc
    {
        stake::Feature r; r.pts = {{0,0,1,1,1},{40,0,1,2,2}};
        align::Tie t; t.on = true; t.dx = 0; t.dz = 1; t.avail = 30;   // the other road comes in from z = -30
        auto al = align::Build(r, 0, [](const stake::P&) { return 15.0; }, 5, 2, t);
        auto bs = bank::Make(al, 0.0, 20.0);
        assert(al.tieStart && bs.Curved());
        auto p = profile::Build(r, {}, {}, 2, &bs);
        const double pi = 3.14159265358979, L = 15 * pi / 2;
        assert(std::fabs(p.samples.front().chain) < 1e-9 && std::fabs(p.samples.back().chain - bs.total) < 1e-9);
        assert(std::fabs(bs.total - (15 + L + 25)) < 0.01);
        assert(std::fabs(p.sticks[0].chain - (15 + L / 2)) < 0.01 && std::fabs(p.sticks[1].chain - bs.total) < 0.01);
    }
    // a loop: stick 1 at 0 and again at the full length, sticks in order round it
    {
        stake::Feature lp; lp.closed = true; lp.pts = {{0,0,5,1,1},{40,0,5,2,2},{40,40,5,3,3},{0,40,5,4,4}};
        auto al = align::Build(lp, 0, [](const stake::P&) { return 10.0; }, 5);
        auto bs = bank::Make(al, 0.0, 20.0);
        assert(bs.closed && bs.Curved());
        auto p = profile::Build(lp, {}, {}, 2, &bs);
        assert(p.sticks.size() == 5 && p.sticks.front().chain == 0 && p.sticks.back().id == 1 && std::fabs(p.sticks.back().chain - bs.total) < 1e-9);
        for (size_t k = 1; k < p.sticks.size(); ++k) assert(p.sticks[k].chain > p.sticks[k - 1].chain);
        assert(std::fabs(p.sticks[1].chain - bs.total / 4) < 0.01 && std::fabs(p.sticks[2].chain - bs.total / 2) < 0.01);   // a square: quarter by quarter
        assert(std::fabs(p.samples.back().chain - bs.total) < 1e-9 && p.grades.size() == 4);
        // the chart starts at stick 1, the alignment may not: start takes a chainage to its cross-section
        for (const auto& q : p.samples) {
            road_section::Section cut;
            assert(road_section::Cut(bs, p.start + q.chain, 6, &cut));
            assert(std::hypot(cut.line.x - q.x, cut.line.z - q.z) < 1e-6 && std::fabs(cut.line.y - q.proposed) < 1e-6);
        }
        double a, b; assert(profile::StretchSpan(p, 1, 3, &a, &b) && a == 0 && std::fabs(b - p.sticks[2].chain) < 1e-12);
    }
    puts("profile tests passed");
}
