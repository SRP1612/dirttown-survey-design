#include "../src/fpselect.h"
#include <cstdio>
using namespace fpselect;
int main() {
    int failures = 0, count = 0;
    auto check = [&](bool ok, const char* name) { ++count; if (!ok) ++failures; std::printf("%s %s\n", ok ? "ok" : "FAIL", name); };
    std::vector<Point> p = {{{1,2},{0,0,10}}, {{2,2},{0,0,5}}, {{3,3},{1,0,10}}, {{4,4},{0,0,-1}}};
    auto c = Targets(p,{0,0,0},{0,0,1},0.2);
    check(c.size()==3 && c[0].ref == Ref{2,2} && c[1].ref == Ref{1,2}, "cone and distance tie");
    check(Cycle(c,{2,2}) == Ref{1,2} && Cycle(c,{3,3}) == Ref{2,2}, "cycle and wrap");
    check(Targets(p,{0,0,0},{0,0,0},0.2).empty(), "zero direction");
    {   // R2 #14: sway keeps a cycled target; a real turn or a lost target resets it.
        Vec anchor{0,0,1};
        Ref t = Cycle(c,{2,2});
        bool held = true;
        for (int i = 0; i < 20; ++i) {
            Vec sway{0.003*((i%3)-1), 0.002*((i%2)?1:-1), 1};
            t = Keep(c, t, AimMoved(anchor, sway));
            held = held && t == Ref{1,2};
        }
        check(held, "sway keeps the cycled target");
        check(Keep(c, t, AimMoved(anchor, {0.05,0,1})) == Ref{2,2}, "a real turn resets to the nearest");
        check(Keep(c, Ref{9,9}, false) == Ref{2,2} && Keep({}, Ref{1,2}, false) == Ref{-1,0}, "lost target resets");
    }
    check(Enabled(false, false, true, false, true), "mouse capture does not cancel open radial");
    check(!Enabled(false, false, true, false, false), "mouse capture blocks opening");
    check(Target(c, Ref{1,2}, true, true, true) == Ref{1,2}, "open radial freezes target");
    Hold h;
    check(h.Update(true,0,0.25)==Gesture::None && h.Update(false,0.2,0.25)==Gesture::Tap, "tap");
    check(h.Update(true,1,0.25)==Gesture::None && h.Update(true,1.25,0.25)==Gesture::Open && h.Update(false,1.3,0.25,true,true)==Gesture::Pick, "hold and pick");
    check(h.Update(true,2,0.25)==Gesture::None && h.Update(false,2.3,0.25)==Gesture::Cancel, "late release without menu does not tap");
    check(h.Update(true,3,0.25)==Gesture::None && h.Update(true,3.1,0.25,false)==Gesture::Cancel && h.Update(false,3.2,0.25)==Gesture::None, "input conflict cancels gesture");
    std::printf("fpselect: %d checks, %d failed\n", count, failures);
    return failures ? 1 : 0;
}
