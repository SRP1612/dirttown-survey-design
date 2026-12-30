#include "../src/pad_outline.h"
#include <cstdio>
#include <cstdlib>
using namespace padline;
#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    const Point eye{0, 12, 0};
    int reads = 0;
    std::vector<Segment> out;
    auto all = [](const Point&, const Point&) { return true; };
    auto emit = [&](const Point& a, const Point& b) { out.push_back({a, b}); };
    auto run = [&](Point a, Point b, auto visible, auto height) {
        out.clear(); reads = 0;
        Drape(a, b, eye, visible, [&](double x, double z) { ++reads; return height(x, z); }, emit);
    };
    auto joined = [&](Point a, Point b) {
        if (out.empty() || out.front().a.x != a.x || std::fabs(out.back().b.x - b.x) > 1e-9) return false;
        for (size_t i = 1; i < out.size(); ++i)
            if (std::fabs(out[i].a.x - out[i-1].b.x) > 1e-9 || std::fabs(out[i].a.y - out[i-1].b.y) > 1e-9) return false;
        return true;
    };
    // A mound between two low corners buries a straight edge. The line goes over it and returns to design height.
    const Point a{-20, 10, 5}, b{20, 10, 5};
    auto mound = [](double x, double) { return 9 + 4 * std::exp(-x * x / 20); };
    run(a, b, all, mound);
    CHECK(joined(a, b));
    double top = 0;
    for (const auto& s : out) {
        CHECK(s.a.y >= 10 && s.a.y >= mound(s.a.x, 0) + cutfill::kDrapeLift - 1e-9);
        CHECK(std::hypot(s.b.x - s.a.x, s.b.z - s.a.z) <= 1 + 1e-9);
        top = std::max(top, s.a.y);
    }
    CHECK(top > 12.9 && out.front().a.y == 10);
    // Fill and unknown ground leave the design height alone.
    run(a, b, all, [](double, double) { return 5.; });
    for (const auto& s : out) CHECK(s.a.y == 10 && s.b.y == 10);
    run(a, b, all, [](double, double) { return NAN; });
    for (const auto& s : out) CHECK(s.a.y == 10 && s.b.y == 10);
    // Off screen: no ground reads. Far away: one straight segment, no reads.
    run(a, b, [](const Point&, const Point&) { return false; }, mound);
    CHECK(out.empty() && !reads);
    run({-200, 10, 400}, {200, 10, 400}, all, mound);
    CHECK(out.size() == 1 && !reads);
    // Detail falls with distance, with no gap where it changes or where draping stops.
    run({0, 10, 5}, {1000, 10, 5}, all, [](double, double) { return 5.; });
    CHECK(joined({0, 10, 5}, {1000, 10, 5}) && reads < 150 && std::fabs(out.back().b.x - out.back().a.x) > 700);
    run({0, 10, 0}, {1e9, 10, 0}, all, mound);
    CHECK(out.size() < 10000);
    run({0, 10, 0}, {NAN, 10, 0}, all, mound);
    CHECK(out.empty());

    // A sloped half-square over cut, fill and grade. Never paint the missing half.
    for (bool depth : {false,true}) {
        double area=0;
        int counts[3]{};
        bool valid=true;
        auto ground=[](double x,double z) { return 10+z+(x<3 ? -.5 : x<6 ? 0. : .5); };
        Tint({0,10,0},{12,10,0},{0,22,12},eye,depth,all,ground,[&](Point p,Point q,Point r,double delta) {
            for (auto v : {p,q,r}) {
                valid &= v.x>=0 && v.z>=0 && v.x+v.z<=12;
                const double y=10+v.z;
                valid &= std::abs(v.y-(depth ? cutfill::Drape(y,ground(v.x,v.z)) : y))<1e-8;
            }
            area+=((q.x-p.x)*(r.z-p.z)-(r.x-p.x)*(q.z-p.z))*.5;
            ++counts[cutfill::Side(delta)+1];
        });
        CHECK(valid && area==72 && counts[0] && counts[1] && counts[2]);
    }
    reads=0;
    for (double z : {0.,500.})
        Tint({0,0,z},{12,0,z},{0,0,z+12},eye,true,[&](Point,Point){return z>0;},
             [&](double,double){++reads; return 1.;},[](Point,Point,Point,double){});
    CHECK(!reads);
    // Ticks point into the pad on either winding, on its surface, and only near the eye.
    for (const double side : {1., -1.}) {
        out.clear();
        Ticks({-10, 10, 0}, {10, 10, 0}, {0, 12, side * 20}, eye, emit);
        CHECK(out.size() == 10);
        for (const auto& s : out) {
            CHECK(s.a.z == 0 && std::fabs(s.b.z - side * kTickLength) < 1e-9);
            CHECK(std::fabs(s.b.y - (10 + 0.1 * kTickLength)) < 1e-9);
        }
    }
    out.clear();
    Ticks({-10, 10, 500}, {10, 10, 500}, {0, 10, 520}, eye, emit);
    Ticks({-10, 10, 0}, {10, 10, 0}, {0, 10, 0}, eye, emit);     // flat triangle
    CHECK(out.empty());
    // Grass: the same sight line, clear of the blades, never far enough to come through a machine or a hill.
    const Point low{0, 2, 20}, seat{0, 5, 0};
    auto along = [&](const Point& p, const Point& q, const Point& from) {
        const double t = std::hypot(q.x - p.x, q.y - p.y, q.z - p.z) / std::hypot(from.x - p.x, from.y - p.y, from.z - p.z);
        const Point on = Mix(p, from, t);
        return std::hypot(on.x - q.x, on.y - q.y, on.z - q.z) < 1e-9;
    };
    const Point over = OverGrass(low, seat, 1.95);
    CHECK(along(low, over, seat) && std::fabs(over.y - (1.95 + kGrassTop)) < 1e-9 && over.z < low.z);
    for (const Point& from : {Point{0, 2.1, 0}, Point{0, -3, 0}, Point{0, 2, 0}}) {     // eye in the grass or below
        const Point q = OverGrass(low, from, 1.95);
        CHECK(along(low, q, from) && std::hypot(q.x - low.x, q.y - low.y, q.z - low.z) <= kGrassReach + 1e-9);
    }
    CHECK(OverGrass({0, 2, 1}, {0, 2, 0}, 1.95).z >= 0.5);                               // never up to the eye
    CHECK(OverGrass(low, seat, 1).z == low.z && OverGrass(low, seat, NAN).z == low.z);   // fill above the grass, no ground
    CHECK(OverGrass({0, 2, 400}, seat, 1.95).z == 400 && OverGrass(seat, seat, 5).y == 5);
    const std::vector<std::array<int, 3>> tri{{0, 1, 2}, {0, 2, 3}};
    CHECK(Facing(tri, 1, 0) == 2 && Facing(tri, 3, 0) == 2 && Facing(tri, 1, 3) == -1);
    puts("pad_outline: ok");
}
