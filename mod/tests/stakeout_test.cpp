// stakeout_test.cpp - design file parsing: malformed LandXML must not hang or crash; attributes on tags are read
#define NOMINMAX
#include "../src/stakeout.h"
#include <cstdio>
static int fails = 0;
static void Check(bool ok, const char* what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); if (!ok) fails++; }
int main() {
    {   // truncated PntList3D: used to wrap i to 0 and loop forever
        stake::Design d; stake::ReadLandXml("<PlanFeatures><PlanFeature name=\"a\"><CoordGeom><PntList3D>10 20 5 11 21 6"
                                            "</CoordGeom></PlanFeature></PlanFeatures>", 0, 0, d);
        Check(true, "truncated PntList3D returns");
    }
    {   // Start / End with attributes, a self-closing feature before a real one
        stake::Design d;
        stake::ReadLandXml("<PlanFeatures><PlanFeature name=\"empty\"/><PlanFeature name=\"Green road\"><CoordGeom>"
                           "<Line><Start pntRef=\"1\">100 200 5</Start><End pntRef=\"2\">100 210 6</End></Line>"
                           "</CoordGeom></PlanFeature></PlanFeatures>", 0, 0, d);
        Check(d.f.size() == 1 && d.f[0].name == "Green road" && d.f[0].pts.size() == 2, "attributes on Start / End, self-closing feature skipped");
        if (d.f.size() == 1 && d.f[0].pts.size() == 2) Check(d.f[0].pts[1].x == 210 && d.f[0].pts[1].z == -100, "N E Z to x z");
    }
    {   // a curve with a bad centre is a straight line, a huge radius is capped
        stake::Design d;
        stake::ReadLandXml("<PlanFeatures><PlanFeature name=\"r\"><CoordGeom><Curve rot=\"ccw\"><Start>0 0 0</Start>"
                           "<Center>nan x</Center><End>0 10 0</End></Curve><Curve rot=\"ccw\"><Start>0 10 0</Start>"
                           "<Center>1e12 10</Center><End>0 20 0</End></Curve></CoordGeom></PlanFeature></PlanFeatures>", 0, 0, d);
        size_t n = d.f.empty() ? 0 : d.f[0].pts.size();
        Check(!d.f.empty() && n <= 1030, "bad / huge curve centres stay bounded");
    }
    {   // PNEZD with a BOM and trailing spaces in descriptions
        stake::Design d;
        stake::ReadPnezd("\xEF\xBB\xBF" "1,100,200,5,GREEN PAD \n2,110,200,5,GREEN PAD\n3,110,210,5, GREEN PAD\n", 0, 0, d);
        Check(d.f.size() == 1 && d.f[0].pts.size() == 3, "PNEZD: BOM line kept, descriptions trimmed");
    }
    {   // the game's road link order: the blue road of the 2026-12-13 dump, placed B1, B2 (at the junction), B3, B4
        std::vector<stake::P> b = {{11.08, -25.97, 0}, {41.08, -15.33, 0}, {30.49, -29.23, 0}, {40.52, -17.42, 0}};
        auto o = stake::GameRoadOrder(b);
        Check(o.size() == 4 && o[0] == 0 && o[1] == 2 && o[2] == 3 && o[3] == 1, "game order B1 B3 B4 B2 (not placement order)");
        // placed east to west: still runs west to east
        std::vector<stake::P> r = {{30, 0, 0}, {20, 0, 0}, {10, 0, 0}, {0, 0, 0}};
        auto o2 = stake::GameRoadOrder(r);
        Check(o2.size() == 4 && o2[0] == 3 && o2[1] == 2 && o2[2] == 1 && o2[3] == 0, "roads run from smaller x to larger x");
        // a U: farthest pair are the two tips; the bottom goes between
        std::vector<stake::P> u = {{0, 0, 0}, {0, 20, 0}, {10, 25, 0}, {20, 20, 0}, {20, 0, 0}};
        auto o3 = stake::GameRoadOrder(u);
        printf("     U order: "); for (auto k : o3) printf("%zu ", k); printf("\n");
        std::vector<bool> seen(5, false); for (auto k : o3) if (k < 5) seen[k] = true;
        Check(o3.size() == 5 && seen[0] && seen[1] && seen[2] && seen[3] && seen[4], "every stick once");
    }
    printf(fails ? "%d failed\n" : "stakeout: all passed\n", fails);
    return fails ? 1 : 0;
}
