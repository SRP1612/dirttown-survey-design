// mapview_compile.cpp - compile-only check: mapview.h builds with the mod's flags next to the mod's other headers.
// mapview_compile.bat compiles it (cl /c); nothing is linked or run.
#include "modloader.h"
#include "paper.h"
#include "../src/stakeout.h"
#include "../src/align.h"
#include "../src/contours.h"
#include "../src/mapview.h"

int MapViewCompileCheck(const stake::Design& design, const std::vector<align::Alignment>& aligns) {
    static mapview::MapState st;
    static bool open = true;
    mapview::MapInput in;
    in.design = &design; in.aligns = &aligns; in.selected = 0;
    in.have = true; in.px = 1; in.pz = 2; in.heading = 90; in.headingOk = true;
    in.e0 = 100; in.n0 = 200; in.roadHalf = 4; in.site = 1;
    in.ground = [](float x, float z, float* y) { *y = x + z; return true; };
    const int hit = mapview::Draw(st, in, &open);
    for (const mapview::MapEvent& e : st.events) if (e.kind == mapview::MapEvent::Select) return int(e.stake);
    return hit;
}
