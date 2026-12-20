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
    {   // a road's sticks numbered along the road, idx = the game's list index (edits go by idx, never n)
        // placed east to west: the game links them west to east, so R1 is the last placed
        stake::Stick s[4] = {{30, 0, 1, 1, 0, 1}, {20, 0, 2, 2, 0, 2}, {10, 0, 3, 3, 0, 3}, {0, 0, 4, 4, 0, 4}};
        stake::Design d; stake::AddArea(d, 0, false, s, 4);
        const auto& p = d.f[0].pts;
        bool ok = p.size() == 4;
        for (size_t k = 0; ok && k < 4; k++) ok = p[k].n == int(k + 1) && p[k].idx == int(3 - k) && p[k].id == uint32_t(4 - k) && p[k].y == 4.0 - double(k);
        Check(ok, "road: n 1..4 along the road, idx / id / mark the placed stick's");
        // the 2026-12-14 dump: red R1..R5 placed, R4 added at the start and R5 in the middle; the game links R4 R1 R5 R2 R3
        stake::Stick r[5] = {{58.97f, 69.33f, 1, 1, 0, 10}, {64.90f, 42.11f, 2, 2, 0, 11}, {93.48f, 39.09f, 3, 3, 0, 12},
                             {59.07f, 74.21f, 4, 4, 0, 13}, {73.65f, 66.44f, 5, 5, 0, 14}};
        stake::Design dr; stake::AddArea(dr, 0, false, r, 5);
        const auto& q = dr.f[0].pts;
        const int want[5] = {3, 0, 4, 1, 2};
        ok = q.size() == 5;
        for (size_t k = 0; ok && k < 5; k++) ok = q[k].n == int(k + 1) && q[k].idx == want[k] && q[k].id == uint32_t(10 + want[k]);
        Check(ok, "dump: R4 R1 R5 R2 R3 numbered 1..5 along the road, idx 3 0 4 1 2");
        // the middle stick (placed 5th) is now 3 of 5, with a stick either side; the end is the last placed-third
        Check(q.size() == 5 && q[2].idx == 4 && q[2].n == 3 && q.back().idx == 2 && q.back().n == 5, "dump: the middle stick is 3 of 5, the end 5 of 5");
        // a pad keeps its placing numbers
        stake::Stick pd[4] = {{0, 0, 1, 1, 0, 1}, {20, 20, 1, 1, 0, 2}, {20, 0, 1, 1, 0, 3}, {0, 20, 1, 1, 0, 4}};
        stake::Design dp; stake::AddArea(dp, 3, true, pd, 4);
        ok = dp.f[0].pts.size() == 4;
        for (auto& x : dp.f[0].pts) ok = ok && x.n == x.idx + 1 && x.id == uint32_t(x.n);
        Check(ok, "pad: n is the placing number, idx its list index");
        // a share file's road: numbered along the road, idx its place among the colour's rows
        stake::Share sh; sh.sticks = {{0, true, 30, 0, 1}, {0, true, 0, 0, 2}, {0, true, 15, 0, 3}};
        const stake::Design ds = stake::ShareDesign(sh);
        ok = ds.f.size() == 1 && ds.f[0].pts.size() == 3;
        const int ws[3] = {1, 2, 0};
        for (size_t k = 0; ok && k < 3; k++) ok = ds.f[0].pts[k].n == int(k + 1) && ds.f[0].pts[k].idx == ws[k];
        Check(ok, "share road: n 1..3 along the road, idx the file order");
    }
    {   // pads: a stick inside is a peak, not a dent in the outline
        stake::Stick s[5] = {{0, 0, 10, 10, 0, 1}, {20, 0, 10, 10, 0, 2}, {10, 10, 14, 10, 200, 5}, {20, 20, 10, 10, 0, 3}, {0, 20, 10, 10, 0, 4}};
        stake::Design d; stake::AddArea(d, 3, true, s, 5);
        const auto& f = d.f[0];
        Check(f.ring == 4 && f.pts.size() == 5 && f.pts[4].n == 3, "the hull is the outline, the middle stick after it");
        Check(f.tri.size() == 4, "four triangles round the peak");
        double y = 0; std::string on;
        Check(stake::Elevation(d, 10, 10, 0, &y, &on) && std::fabs(y - 14) < 1e-6, "the peak's height in the middle");
        Check(stake::Elevation(d, 5, 10, 0, &y, &on) && std::fabs(y - 12) < 1e-6, "halfway to an edge: halfway down");
        Check(!stake::Elevation(d, 25, 10, 0, &y, &on), "outside the hull: no pad");
        // a concave set of sticks: the game fills the hull
        stake::Stick c[5] = {{0, 0, 5, 5, 0, 1}, {20, 0, 5, 5, 0, 2}, {20, 20, 5, 5, 0, 3}, {10, 5, 5, 5, 0, 4}, {0, 20, 5, 5, 0, 5}};
        stake::Design d2; stake::AddArea(d2, 3, true, c, 5);
        Check(d2.f[0].ring == 4 && stake::Elevation(d2, 10, 2, 0, &y, &on), "a notch is filled: hull outline, inside counts");
        // the mod's export read back: GreenPad (closed ring) + GreenPadInner (the peak) make one pyramid
        stake::Design dx;
        stake::ReadLandXml("<PlanFeatures><PlanFeature name=\"GreenPad\"><CoordGeom>"
                           "<Line><Start>0 0 10</Start><End>0 20 10</End></Line><Line><Start>0 20 10</Start><End>-20 20 10</End></Line>"
                           "<Line><Start>-20 20 10</Start><End>-20 0 10</End></Line><Line><Start>-20 0 10</Start><End>0 0 10</End></Line>"
                           "</CoordGeom></PlanFeature><PlanFeature name=\"GreenPadInner\"><CoordGeom><PntList3D>-10 10 14</PntList3D>"
                           "</CoordGeom></PlanFeature></PlanFeatures>", 0, 0, dx);
        stake::JoinInner(dx);
        Check(dx.f.size() == 1 && dx.f[0].ring == 4 && dx.f[0].pts.size() == 5, "export read back: GreenPadInner joins GreenPad");
        Check(stake::Elevation(dx, 10, 10, 0, &y, &on) && std::fabs(y - 14) < 1e-6, "export read back: the peak is there");
        // 3 sticks: one triangle
        stake::Design d3; stake::AddArea(d3, 0, true, s, 3);
        Check(d3.f[0].ring == 3 && d3.f[0].tri.size() == 1, "three sticks: one triangle");
    }
    {
        stake::Share s, read; std::string err;
        s.sticks = {{1,true,0,0,0}, {1,true,10,0,0}, {1,true,20,0,0}, {2,false,0,1,2}};
        s.sticks[0].grade = 0;
        s.sticks[1].gradeRadius = 200;
        s.sticks[1].r = 20; s.sticks[1].b = 0;
        s.sticks[2].grade = 30;
        for (double trim : {-1., 0., 2., 20.5, 1000.}) {
            s.padMaxEdge = trim;
            Check(stake::ReadShare(stake::ShareText(s), &read, &err) && read.padMaxEdge == trim &&
                  read.sticks[0].grade == 0 && read.sticks[1].gradeRadius == 200 &&
                  read.sticks[1].grade == -1 && read.sticks[1].b == 0 && read.sticks[2].grade == 30,
                  "manual grades, bank and optional pad trim survive sharing");
        }
        Check(stake::ShareDesign(read).f[0].pts[1].gradeRadius == 200, "grade follows design point");
        const double savedTrim = stake::g_padMaxEdge;
        stake::g_padMaxEdge = 12;
        Check(stake::ShareDesign(read).f[1].padEdgeLimit == 12 && stake::g_padMaxEdge == 12 &&
              read.padMaxEdge == 1000, "preview keeps local trim and leaves the file's suggestion separate");
        stake::g_padMaxEdge = savedTrim;
        const std::string road = "green,road,1,2,3\n";
        for (auto bad : {"grade_length_m 31", "grade_radius_m nan", "grade_radius_m 201", "grade_length_m -1",
                         "grade_radius_m 0\ngrade_length_m 5", "pad_max_edge_m 1", "pad_max_edge_m 1001"})
            Check(!stake::ReadShare(road + bad, &read, &err), "invalid share metadata rejected");
        Check(stake::ReadShare(road, &read, &err) && read.padMaxEdge < 0 && read.sticks[0].grade < 0 &&
              read.sticks[0].gradeRadius < 0, "legacy shares leave settings alone");
    }
    {   // share files (.dtdesign): round trip, CRLF + BOM, the plain .sticks.csv, and refusals
        stake::Share s; s.site = "Red Hill"; s.exported = "2026-12-13 14:02"; s.mod = "0.5.0";
        s.sticks = {{3, false, 10, -20, 5.24}, {3, false, 12.5, -20, 5.24}, {1, true, -100.125, 300, 12}};
        stake::Share r; std::string err;
        Check(stake::ReadShare(stake::ShareText(s), &r, &err), "share: round trip reads");
        Check(r.version == 1 && r.site == "Red Hill" && r.exported == "2026-12-13 14:02" && r.mod == "0.5.0", "share: header read back");
        Check(r.sticks.size() == 3 && r.sticks[2].colour == 1 && r.sticks[2].road && std::fabs(r.sticks[2].x + 100.125) < 1e-9 &&
              r.sticks[0].colour == 3 && !r.sticks[0].road && std::fabs(r.sticks[0].y - 5.24) < 1e-9, "share: sticks read back");
        {   // the map grid and the ground under each stick, and the terrain check
            stake::Share m = s; m.map = {512, 1024, -256, -512, 0.25};
            for (auto& k : m.sticks) k.g = k.y - 1;
            stake::Share q; std::string e2;
            Check(stake::ReadShare(stake::ShareText(m), &q, &e2) && q.map.Known() && q.map.w == 512 && q.map.oz == -512 &&
                  std::fabs(q.sticks[1].g - 4.24) < 1e-3, "share: map line and ground column read back");
            stake::Share v = m; v.source = "my quarry/versions/ab12/my quarry.toml"; v.sourceHash = "0123456789abcdef";
            stake::Share w; std::string e3;
            Check(stake::ReadShare(stake::ShareText(v), &w, &e3) && w.source == v.source && w.sourceHash == v.sourceHash,
                  "share: source line (map file with spaces + hash) read back");
            v.sourceHash.clear();
            Check(stake::ReadShare(stake::ShareText(v), &w, &e3) && w.source == v.source && w.sourceHash.empty(), "share: source without hash");
            Check(stake::ShareText(m).find("source ") == std::string::npos, "share: no source line when unknown");
            auto same = [](double, double, double* y) { *y = 4.24; return true; };
            auto far = [](double, double, double* y) { *y = 40; return true; };
            auto off = [](double, double, double*) { return false; };
            q.sticks[2].g = 4.24;                             // all three on 4.24 ground
            Check(stake::TerrainFit(q, q.map, same).verdict == stake::Fit::kSame, "fit: same grid, same ground");
            Check(stake::TerrainFit(q, stake::ShareMap{}, same).verdict == stake::Fit::kSame, "fit: grid unknown here, same ground");
            Check(stake::TerrainFit(q, q.map, far).verdict == stake::Fit::kOther, "fit: ground differs");
            Check(stake::TerrainFit(q, stake::ShareMap{256, 256, 0, 0, 0.25}, same).verdict == stake::Fit::kOther, "fit: another grid");
            Check(stake::TerrainFit(q, q.map, off).verdict == stake::Fit::kOther, "fit: sticks off this map");
            Check(stake::TerrainFit(s, stake::ShareMap{}, same).verdict == stake::Fit::kUnsure, "fit: old file, nothing to compare");
        }
        Check(stake::ReadShare("\xEF\xBB\xBF# Survey and Design design v1\r\nsite  Yard 2 \r\n\r\n# a note\r\nRED , Road, 1, 2, 3\r\nauthor someone\r\n", &r, &err) &&
              r.site == "Yard 2" && r.sticks.size() == 1 && r.sticks[0].colour == 0 && r.sticks[0].road, "share: BOM, CRLF, case, spaces, unknown keys");
        Check(stake::ReadShare("colour,mode,x,z,elev\ngreen,pad,1,2,3\ncyan,road,4,5,6", &r, &err) && r.version == 0 &&
              r.site.empty() && r.sticks.size() == 2 && r.sticks[1].colour == 7, "share: plain .sticks.csv");
        Check(!stake::ReadShare("# Survey and Design design v4\ngreen,pad,1,2,3\n", &r, &err) && err.find("newer") != std::string::npos, "share: newer version refused");
        {   // bend radii: a trailing column, empty for the default; files without it still read
            stake::Share v = s; v.sticks[1].r = 25; v.sticks[2].g = 11.5; v.sticks[2].r = 7.5;
            const std::string t = stake::ShareText(v);
            Check(t.find("design v2") != std::string::npos && t.find(",-20.0000,5.2400,,25\n") != std::string::npos, "radius: v2, empty ground before it");
            Check(stake::ShareText(s).find("design v1") != std::string::npos, "radius: none, still written as v1");
            Check(stake::ReadShare(t, &r, &err) && r.version == 2 && r.sticks[0].r == 0 && r.sticks[1].r == 25 && !std::isfinite(r.sticks[1].g) &&
                  r.sticks[2].r == 7.5 && std::fabs(r.sticks[2].g - 11.5) < 1e-9, "radius: read back");
            Check(stake::ReadShare("colour,mode,x,z,elev,radius\nblack,road,1,2,3,\nblack,road,9,2,3,30\nblack,road,20,2,3\n", &r, &err) &&
                  r.sticks.size() == 3 && r.sticks[0].r == 0 && r.sticks[1].r == 30 && !std::isfinite(r.sticks[1].g) && r.sticks[2].r == 0,
                  "radius: .sticks.csv column by its header (not the ground)");
            Check(stake::ReadShare("colour,mode,x,z,elev\nblack,road,1,2,3\n", &r, &err) && r.sticks[0].r == 0, "radius: old .sticks.csv without it");
            Check(stake::ReadShare("black,road,1,2,3,4,-5\nblack,road,5,2,3,4,abc\n", &r, &err) && r.sticks[0].r == 0 && r.sticks[1].r == 0, "radius: odd values ignored");
            Check(!stake::ReadShare("black,road,1,2,3,4,5,6,7\n", &r, &err), "radius: too many fields");
            {   // bend banks: an 8th column, v3; empty = not set (auto / default), 0 = set level
                stake::Share b = v; b.sticks[0].b = 6.5; b.sticks[1].b = 0;
                const std::string tb = stake::ShareText(b);
                Check(tb.find("design v3") != std::string::npos && tb.find(",5.2400,,25,0\n") != std::string::npos &&
                      tb.find(",,,6.5\n") != std::string::npos, "bank: v3, empty ground / radius before it");
                Check(stake::ShareText(v).find("design v2") != std::string::npos && stake::ShareText(v).find(",25,") == std::string::npos, "bank: none set, still v2 and 7 columns at most");
                stake::Share rb; std::string eb;
                Check(stake::ReadShare(tb, &rb, &eb) && rb.version == 3 && rb.sticks[0].b == 6.5 && rb.sticks[1].b == 0 && rb.sticks[1].r == 25 &&
                      rb.sticks[2].b < 0 && rb.sticks[2].r == 7.5, "bank: read back (6.5 set, 0 set level, none)");
                Check(stake::ReadShare("colour,mode,x,z,elev,radius,bank\nblack,road,1,2,3,,\nblack,road,9,2,3,30,4\nblack,road,20,2,3\n", &rb, &eb) &&
                      rb.sticks[0].b < 0 && rb.sticks[1].b == 4 && rb.sticks[1].r == 30 && rb.sticks[2].b < 0, "bank: .sticks.csv column by its header");
                Check(stake::ReadShare("colour,mode,x,z,elev,bank,radius\nblack,road,9,2,3,5,30\n", &rb, &eb) && rb.sticks[0].b == 5 && rb.sticks[0].r == 30,
                      "bank: header order decides");
                Check(stake::ReadShare("black,road,1,2,3,,,-2\nblack,road,5,2,3,,,abc\nblack,road,9,2,3,,,101\nblack,road,10,2,3,,,100\n", &rb, &eb) &&
                      rb.sticks[0].b < 0 && rb.sticks[1].b < 0 && rb.sticks[2].b < 0 && rb.sticks[3].b == 100, "bank: accept 100 (45 deg) and ignore invalid values");
                b.sticks[0].b = 99.999123456789;
                Check(stake::ReadShare(stake::ShareText(b), &rb, &eb) && rb.sticks[0].b == b.sticks[0].b, "bank: preserve fractional slopes above 84");
                Check(stake::ReadShare("colour,mode,x,z,elev,radius\nblack,road,9,2,3,30\n", &rb, &eb) && rb.sticks[0].b < 0, "bank: older .sticks.csv without it");
                Check(stake::ReadShare("black,road,0,0,1\nblack,road,20,0,1,,15,3.5\nblack,road,10,0,1\n", &rb, &eb), "bank: design text reads");
                const stake::Design db = stake::ShareDesign(rb);
                Check(db.f.size() == 1 && db.f[0].pts.size() == 3 && db.f[0].pts[2].b == 3.5 && db.f[0].pts[1].b < 0, "bank: ShareDesign keeps it on its stick");
            }
            // as a design file: one feature per colour, area -1, the road in link order with each stick's radius on it (numbered along the road; idx = file order)
            Check(stake::ReadShare("black,road,0,0,1\nblack,road,20,0,1,,15\nblack,road,10,0,1\ngreen,pad,0,5,1\n", &r, &err), "radius: design text reads");
            const stake::Design d = stake::ShareDesign(r);
            Check(d.f.size() == 2 && d.f[0].name == "Green pad" && d.f[0].pad && d.f[1].name == "Black road" && d.f[1].area == -1 &&
                  d.f[1].pts.size() == 3 && d.f[1].pts[2].x == 20 && d.f[1].pts[2].n == 3 && d.f[1].pts[2].idx == 1 && d.f[1].pts[2].r == 15 && d.f[1].pts[1].r == 0,
                  "radius: ShareDesign keeps it on its stick");
        }
        Check(!stake::ReadShare("green,pad,1,2,3\nmauve,pad,1,2,3\n", &r, &err) && err.find("line 2") == 0, "share: unknown colour, with its line");
        Check(!stake::ReadShare("green,ramp,1,2,3\n", &r, &err), "share: bad mode");
        Check(!stake::ReadShare("green,pad,nan,2,3\n", &r, &err) && !stake::ReadShare("green,pad,1,2x,3\n", &r, &err) &&
              !stake::ReadShare("green,pad,1,,3\n", &r, &err), "share: bad numbers");
        Check(!stake::ReadShare("green,pad,100000,2,3\n", &r, &err), "share: off the map");
        Check(!stake::ReadShare("green,pad,1,2\n", &r, &err), "share: too few fields");
        Check(!stake::ReadShare("green,pad,1,2,3\ngreen,road,5,2,3\n", &r, &err), "share: a colour both pad and road");
        Check(!stake::ReadShare("# Survey and Design design v1\nsite x\n", &r, &err) && err == "no sticks in the file", "share: no sticks");
        {   // Issue #24: closed loop save -> export -> import round-trip preserves loop order and closed geometry
            // Place 6 sticks around a hexagon in a non-sequential order where RoadOrder would cut across instead of looping
            const stake::Stick raw[6] = {
                {0, 0, 10, 10, 0, 101},
                {20, 0, 10, 10, 0, 102},
                {30, 15, 10, 10, 0, 103},
                {20, 30, 10, 10, 0, 104},
                {0, 30, 10, 10, 0, 105},
                {-10, 15, 10, 10, 0, 106},
            };
            // Save a custom loop order in loop::Set (persave _loops.txt round-trip)
            loop::Set savedLoops;
            savedLoops.on[0] = true;
            savedLoops.ids[0] = {101, 102, 103, 104, 105, 106};
            const loop::Set reloadedLoops = loop::Read(loop::Write(savedLoops));
            Check(reloadedLoops.on[0] && reloadedLoops.ids[0] == savedLoops.ids[0], "loop: _loops.txt round-trip");

            stake::Design orig;
            stake::AddArea(orig, 0, false, raw, 6, &reloadedLoops.ids[0]);
            Check(orig.f.size() == 1 && orig.f[0].closed && orig.f[0].pts.size() == 6, "loop: original design is closed");

            // ExportDesign -> Share -> ShareText
            std::vector<stake::P> line, every;
            stake::ExportPoints(orig.f[0], &line, &every);
            Check(line.size() == 7 && every.size() == 6, "loop: ExportPoints closes line but keeps 6 sticks");
            stake::Share exp; exp.site = "Loop Site"; exp.loop[0] = orig.f[0].closed;
            for (const auto& q : every) exp.sticks.push_back({0, true, q.x, q.z, q.y});
            const std::string text = stake::ShareText(exp);
            Check(text.find("loop red\n") != std::string::npos, "loop: ShareText writes loop metadata");
            Check(text.find("design v1\n") != std::string::npos, "loop: ShareText stays v1 compatible");

            // Import -> ReadShare -> ShareDesign & simulated live planting with new IDs
            stake::Share imp; std::string ierr;
            Check(stake::ReadShare(text, &imp, &ierr) && imp.loop[0] && imp.sticks.size() == 6, "loop: ReadShare restores loop flag");
            const stake::Design preview = stake::ShareDesign(imp);
            Check(preview.f.size() == 1 && preview.f[0].closed && preview.f[0].pts.size() == 6, "loop: ShareDesign keeps closed loop");
            bool previewMatch = preview.f.size() == 1 && preview.f[0].pts.size() == orig.f[0].pts.size();
            for (size_t i = 0; previewMatch && i < 6; i++)
                previewMatch &= std::fabs(preview.f[0].pts[i].x - orig.f[0].pts[i].x) < 1e-3 &&
                                std::fabs(preview.f[0].pts[i].z - orig.f[0].pts[i].z) < 1e-3;
            Check(previewMatch, "loop: ShareDesign preserves exact loop vertex order");

            // Simulated live import: newly planted sticks get brand-new IDs (501..506)
            std::vector<stake::Stick> planted;
            loop::Set impLoops;
            impLoops.on[0] = imp.loop[0];
            for (size_t i = 0; i < imp.sticks.size(); i++) {
                const uint32_t newId = uint32_t(501 + i);
                planted.push_back({float(imp.sticks[i].x), float(imp.sticks[i].z), float(imp.sticks[i].y), float(imp.sticks[i].y), 0, newId});
                impLoops.ids[0].push_back(newId);
            }
            stake::Design afterImp;
            stake::AddArea(afterImp, 0, false, planted.data(), planted.size(), impLoops.on[0] ? &impLoops.ids[0] : nullptr);
            Check(afterImp.f.size() == 1 && afterImp.f[0].closed && afterImp.f[0].pts.size() == 6, "loop: imported live design is closed immediately");
            bool liveMatch = afterImp.f.size() == 1 && afterImp.f[0].pts.size() == orig.f[0].pts.size();
            for (size_t i = 0; liveMatch && i < 6; i++)
                liveMatch &= std::fabs(afterImp.f[0].pts[i].x - orig.f[0].pts[i].x) < 1e-3 &&
                             std::fabs(afterImp.f[0].pts[i].z - orig.f[0].pts[i].z) < 1e-3;
            Check(liveMatch, "loop: imported live design matches original geometry without Ctrl+Num7");

            // Validation edge cases
            Check(!stake::ReadShare("loop mauve\nred,road,0,0,1\n", &imp, &ierr), "loop: unknown loop colour refused");
            Check(!stake::ReadShare("loop green\ngreen,pad,0,0,1\n", &imp, &ierr), "loop: loop on pad refused");
        }
    }
    printf(fails ? "%d failed\n" : "stakeout: all passed\n", fails);
    return fails ? 1 : 0;
}
