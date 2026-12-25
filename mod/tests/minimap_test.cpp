#include "../src/minimap.h"
#include <cassert>

int main() {
    minimap::Position at{false, 0, 0, false, 0};
    assert(!at.Valid());
    at.have = true;
    assert(at.Valid()); // a heading isn't required for the position dot
    at.z = NAN;
    assert(!at.Valid());
    minimap::Zoom zoom;
    assert(zoom.Current().widthM == 100);
    assert(zoom.Current().GridMetres(false) == 10 && std::abs(zoom.Current().GridMetres(true) - 15.24) < 1e-9);
    for (int width : {50, 25, 25}) {
        zoom.Step(true, false);
        assert(zoom.Current().widthM == width);
    }
    for (int width : {25, 50, 100, 200, 400, 1000, 2000, 2000}) {
        zoom.Step(true, true);
        zoom.Step(false, false);
        const auto scale = zoom.Current();
        assert(scale.widthM == width);
        for (bool feet : {false, true}) {
            const auto cells = width / scale.GridMetres(feet);
            assert(cells >= 6 && cells <= 13.2);
        }
        zoom.Step(false, true);
    }

    stake::Design design;
    slots::Mask hidden;
    std::vector<align::Alignment> roads;
    using Segment = std::array<double, 4>;
    std::vector<Segment> lines;
    auto draw = [&](bool curves = true) {
        lines.clear();
        minimap::Lines(design, roads, hidden, curves, [&](const auto&, const stake::P& a, const stake::P& b) {
            lines.push_back({a.x, a.z, b.x, b.z});
            return true;
        });
    };
    draw();
    assert(lines.empty());
    stake::Feature pad;
    pad.pad = true;
    pad.area = 80;
    pad.pts = {{0,0}, {8,0}, {8,8}, {4,4}, {0,8}, {2,2}};
    pad.ring = 5;
    design.f = {pad};
    draw();
    assert(lines.size() == 5 && lines[2] == (Segment{8,8,4,4}) && lines.back() == (Segment{0,8,0,0}));

    // The short triangle survives trimming. Don't draw the chord to the far point.
    pad.pts = {{0,0}, {5,0}, {0,5}, {30,30}};
    pad.ring = 4;
    pad.tri = {{0,1,2}, {1,2,3}};
    stake::TrimPad(pad, 10);
    design.f = {pad};
    draw();
    assert(lines.size() == 3);
    for (const auto& line : lines) for (double x : line) assert(x <= 5);
    hidden.Set(80);
    draw();
    assert(lines.empty());

    stake::Feature road;
    road.area = 2;
    road.pts = {{0,0}, {20,0}, {20,20}};
    design.f.push_back(road);
    draw();
    assert(lines.size() == 2);
    road.closed = true;
    design.f[1] = road;
    roads.push_back(align::Build(road, 1, [](const stake::P&){ return 4.0; }, 2));
    draw(false);
    assert(lines.size() == 3 && lines.back() == (Segment{20,20,0,0}));
    draw();
    assert(lines.size() > 3 && lines.size() == roads[0].path.size() - 1);
    assert(lines.front()[0] == lines.back()[2] && lines.front()[1] == lines.back()[3]);
    hidden.Set(2);
    draw();
    assert(lines.empty());

    // No connection between independent chains unless a same-colour anchor is present.
    hidden = {};
    roads.clear();
    road.closed = false;
    road.pts[1].id = 10;
    stake::Feature branch;
    branch.area = 2;
    branch.pts = {{25,5}, {30,5}};
    branch.tieStartId = 10;
    design.f = {road, branch};
    draw();
    assert(lines.size() == 4 && lines.back() == (Segment{20,0,25,5}));
    design.f[1].area = 3;
    draw();
    assert(lines.size() == 3);
    design.f[1].unlinked = true;
    draw();
    assert(lines.size() == 2);

    // A dense design must stop at the draw budget, including in the middle of a feature.
    design.f.front().pts.resize(100000);
    int calls = 0;
    minimap::Lines(design, roads, hidden, false, [&](const auto&, const auto&, const auto&){ return ++calls < 7; });
    assert(calls == 7);
    puts("Minimap geometry passed");
}
