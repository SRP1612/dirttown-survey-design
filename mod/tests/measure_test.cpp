#include "../src/measure.h"
#include <cstdio>

int main() {
    int failed = 0;
    auto check = [&](const char* name, bool ok) {
        if (!ok) { ++failed; printf("FAIL: %s\n", name); }
    };
    auto same = [](double a, double b) { return std::abs(a-b) < 1e-8; };
    auto radius = [](const stake::P&) { return 5.; };
    stake::Feature f;
    f.pts = {{0,0,0}, {20,0,15}, {20,20,0}};
    check("horizontal legs ignore rise", same(measure::RoadLength(f, nullptr), 40));
    check("nearest leg", same(measure::RoadDistance(f, nullptr, 18, 8), 2));
    check("past end clamps to endpoint", same(measure::RoadDistance(f, nullptr, 23, 24), 5));
    auto a = align::Build(f, 0, radius, 3);
    check("exact quarter arc", same(measure::RoadLength(f, &a), 30 + 2.5*align::kPi));
    check("arc pick skips the original corner", measure::RoadDistance(f, &a, 20, 0) > 2);
    const auto& mid = a.path[a.path.size()/2];
    check("pick displayed curve", same(measure::RoadDistance(f, &a, mid.x, mid.z), 0));
    a = align::Build(f, 0, [](const stake::P&) { return 50.; }, 3);
    check("reduced radius", same(measure::RoadLength(f, &a), 10*align::kPi));

    f.pts.push_back({0,20,0});
    f.closed = true;
    check("raw loop", same(measure::RoadLength(f, nullptr), 80));
    check("pick closing leg", same(measure::RoadDistance(f, nullptr, -1, 10), 1));
    a = align::Build(f, 0, radius, 3);
    check("fitted loop counts seam once", same(measure::RoadLength(f, &a), 40 + 10*align::kPi));

    f.closed = false;
    f.pts = {{0,0,0}, {0,20,0}};
    align::Tie tie;
    tie.on = true; tie.dx = 1; tie.avail = 70;
    a = align::Build(f, 0, radius, 3, 2, tie, tie);
    check("ties include arcs and exclude virtual approaches",
          same(measure::RoadLength(f, &a), 10 + 5*align::kPi));
    check("no pick on virtual approach", same(measure::RoadDistance(f, &a, -25, 0), 20));
    tie.dx = 0; tie.dz = 1;
    a = align::Build(f, 0, radius, 3, 2, tie, tie);
    check("straight ties", same(measure::RoadLength(f, &a), 20));

    auto rejected = [&] {
        return measure::RoadLength(f, nullptr) == 0 && std::isinf(measure::RoadDistance(f, nullptr, 0, 0));
    };
    f.pad = true;
    check("pads excluded", rejected());
    f.pad = false; f.unlinked = true;
    check("unlinked excluded", rejected());
    f.unlinked = false; f.pts.resize(1);
    check("one point excluded", rejected());
    f.pts.push_back({0,0,9});
    check("zero length excluded", rejected());
    printf("measure: %d failed\n", failed);
    return failed ? 1 : 0;
}
