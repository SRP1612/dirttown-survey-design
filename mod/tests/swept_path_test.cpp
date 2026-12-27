// Swept path, vehicle measurement and library scans. All definitions here are made up for the test.
//   swept_path_test.exe <workshop-mods folder>   print what a scan reads from a private local collection
#include "../src/vehicle_library.h"
#include "../src/settings_spec.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

static int fails;
#define CHECK(test) do { if (!(test)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #test); } } while (0)
using namespace rig;
static bool Near(double a, double b, double e = 1e-6) { return std::fabs(a - b) < e; }

// Front steer axle 7, drive axles 1 and -1, fifth wheel 1 m ahead of the tandem centre.
static const char* kTractor = R"(name = "Test tractor"   # comment = "ignored"
[[body]]
name = "frame"
shape = [
  { box = [1.0, 0.5, 4.5], at = [0, 1, 3.5] },   # -1 .. 8
  { box = [1.25, 1.0, 1.0], at = [0, 2, 5] },
]
[[body]]
name = "fifth_plate"
origin = [0, 1.5, 1.0]
shape = [{ box = [0.5, 0.05, 0.3], at = [0, 1.5, 1.0] }]
[[joint]]
name = "rock"
kind = "hinge"
parent = "frame"
child = "fifth_plate"
at = [0, 1.5, 1]
axis = [1, 0, 0]
min_deg = -10
max_deg = 10
[wheels]
radius = 0.5
width = 0.5
[[axle]]
body = "frame"
z = 7
track = 2
[[axle]]
body = "frame"
z = 1.0
track = 2
[[axle]]
body = "frame"
z = -1.0
track = 2
[[road_drive]]
throttle = "throttle.value"
steer = "steer.value"
steer_max_deg = 40
[[hitch]]
body = "frame"
at = [0, 1, -1.5]
takes = ["trailer", "bale_trailer"]
)";
// Modelled backwards, with a kingpin made of turned boxes: pin -2, axles 9, 10 and 11, right a side box out to x = -2.
static const char* kLowboy = R"([[body]]
name = "deck"
shape = [
  { box = [1.5, 0.2, 7.0], at = [0, 1, 6] },
  { box = [0.1, 0.1, 0.1], at = [-1.9, 1, 9] },
  { box = [0.1, 0.1, 0.04], at = [0, 1.4, -2.0], rot_deg = [0, 0, 0] },
  { box = [0.1, 0.1, 0.04], at = [0, 1.4, -2.0], rot_deg = [0, 45, 0] },
  { box = [0.1, 0.1, 0.04], at = [0, 1.4, -2.0], rot_deg = [0, 90, 0] },
]
[wheels]
radius = 0.5
width = 0.6
[[axle]]
body = "deck"
z = 9
track = 2.4
[[axle]]
body = "deck"
z = 11
track = 2.4
[[axle]]
body = "deck"
z = 10
track = 2.4
[[recovery]]
body = "deck"
side = "front"
at = [0, 1, -2.4]
[[recovery]]
body = "deck"
side = "rear"
at = [0, 1, 12.5]
[[road_drive]]
throttle = 0.0
steer = 0.0
steer_max_deg = 1
)";
// A dolly pulled by its eye, and a reach on a turntable whose rear wheels are free hubs.
static const char* kPole = R"([tow_eye]
eye = [0, 0.8, 3.4]
yaw_max_deg = 72
like = "trailer"
[[body]]
name = "dolly"
shape = [{ box = [0.5, 0.2, 1.7], at = [0, 1, 1.7] }]
[[body]]
name = "reach"
shape = [{ box = [1.4, 0.2, 5.5], at = [0, 1.5, -5] }]
[[body]]
name = "wheel"
[[joint]]
name = "turntable"
kind = "articulation"
parent = "dolly"
child = "reach"
at = [0, 1.2, 0]
axes = [{ name = "swing", axis = [0, 1, 0], min_deg = -80, max_deg = 80 }, { name = "rock", axis = [1, 0, 0], min_deg = -9, max_deg = 9 }]
[[joint]]
name = "hub"
kind = "hinge"
parent = "reach"
child = "wheel"
at = [1.4, 0.7, -10]
axis = [1, 0, 0]
turns = true
[wheels]
radius = 0.7
width = 0.5
[[axle]]
body = "dolly"
z = 0
track = 2.8
)";
static string Loader(double lock) {
    return "[[body]]\nname='rear'\nshape=[{box=[1.2,1,2],at=[0,1,-3]}]\n[[body]]\nname='front'\nshape=[{box=[1.5,1,2],at=[0,1,3]}]\n"
           "[[joint]]\nname='hitch'\nkind='articulation'\nparent='rear'\nchild='front'\nat=[0,1,0]\n"
           "axes=[{name='steer',axis=[0,-1,0],min_deg=-" + std::to_string(lock) + ",max_deg=" + std::to_string(lock) + "}]\n"
           "[[steer]]\njoint='hitch.steer'\nask='steer.value'\n[wheels]\nradius=1\nwidth=0.8\n"
           "[[axle]]\nbody='front'\nz=2\ntrack=2.4\n[[axle]]\nbody='rear'\nz=-2\ntrack=2.4\n[[wheel_drive]]\nname='drive'\n";
}
static string Swap(string s, const string& a, const string& b) { const auto i = s.find(a); return i == s.npos ? s : s.replace(i, a.size(), b); }
static std::vector<stake::P> Circle(double r) {
    std::vector<stake::P> path;
    for (int i = 0; i < 800; ++i) { const Point q = Unit(2 * turn::kPi * i / 800) * r; path.push_back({q.x, q.z}); }
    path.push_back(path.front());
    return path;
}

static void TestMeasure() {
    bool vehicle = false;
    const auto tractor = Measure("tractor", kTractor, &vehicle);
    CHECK(vehicle && tractor.problem.empty() && tractor.name == "Test tractor" && tractor.steer == Steer::Front);
    CHECK(tractor.sec.size() == 1 && Near(tractor.sec[0].pivot, 7) && Near(tractor.sec[0].axle, 0) && Near(tractor.lock, 40));
    CHECK(Near(tractor.sec[0].Front(), 8) && Near(tractor.sec[0].Back(), -1.5) && Near(tractor.sec[0].Half(), 1.25));
    CHECK(tractor.hitches.size() == 2 && Near(tractor.hitches[0].at, -1.5) && tractor.hitches[1].plate && Near(tractor.hitches[1].at, 1));
    CHECK(Near(MinRadius(tractor), 7 / std::tan(40 * kDeg) + 1.25));

    const auto lowboy = Measure("lowboy", kLowboy, &vehicle);
    CHECK(lowboy.problem.empty() && lowboy.Trailer() && lowboy.plate && lowboy.sec.size() == 1);
    CHECK(Near(lowboy.sec[0].pivot, 2, .006) && Near(lowboy.sec[0].axle, -10) && Near(lowboy.sec[0].Back(), -13));
    // Game +x is left of +z, so x = -2 is on the left of a trailer travelling towards -z. The outline must not be mirrored.
    double left = 0, right = 0;
    for (auto p : lowboy.sec[0].hull) { left = std::max(left, -p.z); right = std::max(right, p.z); }
    CHECK(Near(left, 2.0) && Near(right, 1.5));
    CHECK(Coupling(tractor, lowboy) == &tractor.hitches[1]);

    const auto pole = Measure("pole", kPole, &vehicle);
    CHECK(pole.problem.empty() && pole.Trailer() && !pole.plate && pole.sec.size() == 2 && pole.like == "trailer");
    CHECK(pole.sec.size() == 2 && Near(pole.sec[0].Span(), 3.4) && Near(pole.sec[1].Span(), 10) && Near(pole.sec[1].limit, 80) && Near(pole.sec[0].limit, 72));
    CHECK(Coupling(tractor, pole) == &tractor.hitches[0]);
    auto stranger = pole; stranger.like = "other";
    CHECK(!Coupling(tractor, stranger) && !Combine(tractor, &stranger).Ok());
    CHECK(!Coupling(tractor, tractor) && !Combine(lowboy).Ok());

    const auto loader = Measure("loader", Loader(38), &vehicle);
    CHECK(loader.problem.empty() && loader.steer == Steer::Hinge && loader.sec.size() == 2 && Near(loader.lock, 38));
    CHECK(loader.sec.size() == 2 && loader.sec[0].Span() == 0 && Near(loader.sec[0].next, 0) && Near(loader.sec[1].Span(), 2));
    CHECK(Near(MinRadius(loader), 2 / std::tan(19 * kDeg) + 1.6));
    CHECK(!Measure("reversed", Swap(Loader(38), "body='front'\nz=2", "body='front'\nz=-0.5"), &vehicle).problem.empty());   // hinge ahead of the front axle

    const auto dozer = Measure("dozer", "[[body]]\nname='hull'\nshape=[{box=[1,1,2],at=[0,0,0]},{profile=[[0,3],[1,3.4]],width=5,at=[0,0,0]}]\n"
        "[[track_pair]]\nx=1\nwidth=0.6\nstations=6\nspacing=0.6\nradius=0.4\n[[hitch]]\nat=[0,0,-2.2]\n", &vehicle);
    CHECK(dozer.problem.empty() && dozer.steer == Steer::Tracks && Near(dozer.sec[0].Front(), 3.4) && Near(dozer.sec[0].Half(), 2.5));

    // Anything the file does not state is refused with a reason, never filled with a guess.
    Measure("bucket", "name='bucket'\n[[body]]\nname='b'\n", &vehicle);
    CHECK(!vehicle);
    auto problem = [&](const string& text) { const auto v = Measure("x", text, &vehicle); CHECK(vehicle && v.sec.empty() && v.hitches.empty()); return v.problem; };
    CHECK(!problem("[[axle]\nz = 1").empty());
    CHECK(!problem(string(kTractor).substr(0, 400)).empty());
    CHECK(!problem(Swap(kTractor, "steer_max_deg = 40", "steer_max_deg = 0")).empty());
    CHECK(!problem(Swap(kTractor, "z = 7", "z = 700")).empty());
    CHECK(problem(Swap(kLowboy, "rot_deg = [0, 45, 0]", "rot_deg = [0, 0, 0]")) == "No tow eye or kingpin in its file.");
    CHECK(!problem(string(200, '[')).empty());
    CHECK(!problem("[[axle]]\na = " + string(200, '[')).empty());
}

static void TestLibrary() {
    const Library stock;
    CHECK(!stock.scanned && stock.all.size() == turn::kPresets + 5);
    for (const auto& v : stock.all) {
        CHECK(v.stock && v.problem.empty() && !v.sec.empty());
        for (const auto& s : v.sec) CHECK(s.hull.size() >= 4 && (v.steer == Steer::Tracks || v.steer == Steer::Hinge || s.Span() > 1));
    }
    for (const auto& p : turn::kPreset) {
        const auto v = FromPreset(p);
        const auto r = Combine(v);
        CHECK(r.Ok() && Near(Length(r), p.length, .001) && Near(Width(r), p.width));
        if (!turn::Pivots(p)) CHECK(Near(MinRadius(v), turn::MinRadius(p)));
    }
    CHECK(Combine(*stock.Find("truck"), stock.Find("trailer")).Ok());
    CHECK(!Combine(*stock.Find("hooklift"), stock.Find("trailer")).Ok());    // the game gives it no tow hitch
    const auto custom = FromPreset(turn::Make("pickup", 5, 0, 9, 0));
    CHECK(Near(custom.sec[0].Span(), 5) && Near(custom.hitches[0].at, custom.sec[0].Back()) && !custom.note.empty());

    std::map<string, string> files{
        {"a/mod.toml", "format=2\nid='pack'\nversion=3\n[[item]]\nid='tractor'\nfile='t.toml'\n[[item]]\nid='bucket'\nfile='b.toml'\n"},
        {"a/t.toml", kTractor}, {"a/b.toml", "name='b'\n[[body]]\nname='b'\n"},
        {"b/mod.toml", "id='low'\nversion=1\n[[item]]\nid='lowboy'\nname='Low # boy'\nfile='l.toml'\n"}, {"b/l.toml", kLowboy},
        {"c/mod.toml", "id='odd'\nversion=1\n[[item]]\nid='odd'\nfile='../t.toml'\n[[item]]\nid='truck'\nfile='t.toml'\n"}, {"c/t.toml", kTractor}};
    auto read = [&](const string& p) { const auto it = files.find(p); return it == files.end() ? string() : it->second; };
    auto lib = Scan({"a", "b", "A", "a", "c", "gone"}, {"delivered_lowboy", "tractor_12", "truck"}, read);
    CHECK(lib.scanned && lib.measured == 3 && lib.unavailable == 1 && lib.tools == 1);
    CHECK(lib.all.size() == stock.all.size() + 4);
    CHECK(lib.Find("tractor") && lib.Find("tractor")->onSite && lib.Find("tractor")->source == "pack v3");
    CHECK(lib.Find("lowboy") && lib.Find("lowboy")->onSite && lib.Find("lowboy")->name == "Low   boy");
    CHECK(lib.Find("odd") && !lib.Find("odd")->problem.empty());             // a path outside the mod is never opened
    CHECK(lib.Find("truck")->stock && lib.Find("mod:truck") && !lib.Find("mod:truck")->stock);
    CHECK(lib.all[0].onSite && lib.all[2].onSite && !lib.all[3].onSite);
    CHECK(Match(lib, "delivered_tractor_2") == lib.Find("tractor") && !Match(lib, "walker"));
    const auto again = Scan({"a", "b", "c"}, {}, read);
    CHECK(again.all.size() == lib.all.size());                               // a rescan never adds a second copy
    files["a/t.toml"] = Swap(kTractor, "z = 7", "z = 6");
    const auto updated = Scan({"a"}, {}, read);
    CHECK(Near(updated.Find("tractor")->sec[0].Span(), 6) && !updated.Find("lowboy") && updated.all.size() == stock.all.size() + 1);
    files["d/mod.toml"] = "id='copy'\n[[item]]\nid='tractor'\nfile='t.toml'\n"; files["d/t.toml"] = kTractor;
    const auto twice = Scan({"a", "d"}, {}, read);
    CHECK(twice.all.size() == stock.all.size() + 1 && twice.Find("tractor")->problem.starts_with("Two loaded mods"));
    CHECK(twice.unavailable == 1 && twice.measured == 0);
    CHECK(Scan({}, {}, read).all.size() == stock.all.size());
}

// The footprint and bend checks take their numbers from the same measured sections as the swept path.
static void TestFootprint() {
    bool vehicle = false;
    const auto tractor = Measure("tractor", kTractor, &vehicle);
    const auto t = Footprint(tractor);
    CHECK(Near(t.wheelbase, 7) && Near(t.length, 9.5) && Near(t.width, 2.5) && Near(t.steer, 40) && !t.articulated && Near(t.frontOver, 1));
    CHECK(Near(turn::MinRadius(t), MinRadius(tractor)));
    const double turnR = 7 / std::tan(40 * kDeg);           // the bumper's corner or the front tyre's, whichever is further out
    CHECK(Near(turn::SweptRadius(t), std::max(std::hypot(8, turnR + 1), std::hypot(7.5, turnR + 1.25))));
    // A blade wider than the tyres widens the footprint and the turning circle, not the bend the wheels need.
    auto grader = tractor;
    for (double z : {-3.5, 3.5}) grader.sec[0].hull.push_back({4, z});
    grader.sec[0].hull = Hull(grader.sec[0].hull);
    CHECK(Near(Footprint(grader).width, 7) && Near(MinRadius(grader), MinRadius(tractor)) && turn::SweptRadius(Footprint(grader)) > turn::SweptRadius(t));
    // A scraper bends right over its front axle. The front axle's circle is span / sin(lock).
    const auto scraper = Measure("scraper", Swap(Swap(Loader(75), "body='front'\nz=2", "body='front'\nz=0"), "body='rear'\nz=-2", "body='rear'\nz=-9"), &vehicle);
    CHECK(scraper.problem.empty() && scraper.steer == Steer::Hinge);
    CHECK(Near(MinRadius(scraper), 9 / std::sin(75 * kDeg) + 1.6));
    CHECK(turn::TooTight(Footprint(scraper), 8) && !turn::TooTight(Footprint(scraper), 12));
    auto dozer = FromPreset(turn::kPreset[5]);
    CHECK(turn::Pivots(Footprint(dozer)) && MinRadius(dozer) == 0 && Footprint(dozer).swept > 0);
    // Stock machines give the presets' own limits either way.
    for (const auto& p : turn::kPreset) CHECK(Near(turn::MinRadius(Footprint(FromPreset(p))), turn::MinRadius(p)));
}

// One saved choice: a stock name or a loaded mod's vehicle. It steps through every vehicle that drives.
static void TestDesignVehicle() {
    std::map<string, string> files{
        {"a/mod.toml", "id='pack'\n[[item]]\nid='Tractor'\nfile='t.toml'\n[[item]]\nid='lowboy'\nfile='l.toml'\n[[item]]\nid='bad'\nfile='gone.toml'\n[[item]]\nid='hauler'\nfile='t.toml'\n"},
        {"a/t.toml", kTractor}, {"a/l.toml", kLowboy}};
    auto read = [&](const string& p) { const auto it = files.find(p); return it == files.end() ? string() : it->second; };
    const Library stock;
    const auto lib = Scan({"a"}, {}, read);
    for (const char* key : {"haul truck", "dump truck", "loader", "excavator", "pickup", "dozer"}) {
        const auto* v = FindKey(lib, key);
        CHECK(v && v->stock && Key(*v) == key && Missing(lib, key).empty());
    }
    CHECK(FindKey(lib, "3") == FindKey(lib, "loader") && FindKey(lib, "") == FindKey(lib, "haul truck"));   // as an older ini has it
    const auto* v = FindKey(lib, "mod:tractor");
    CHECK(v && !v->stock && Key(*v) == "mod:Tractor" && Missing(lib, "mod:tractor").empty());
    const auto* own = FindKey(lib, "mod:hauler");        // a mod's vehicle with a stock ID stays its own
    CHECK(own && !own->stock && Key(*own) == "mod:hauler" && FindKey(lib, "haul truck")->stock);
    CHECK(Missing(lib, "mod:lowboy").find("is a trailer") != string::npos);
    CHECK(Missing(lib, "mod:bad").find("can no longer be measured") != string::npos);
    CHECK(Missing(stock, "mod:tractor") == "tractor is no longer loaded." && !FindKey(stock, "mod:tractor"));

    size_t drives = 0;
    for (const auto& x : lib.all) drives += Drives(x);
    CHECK(drives == turn::kPresets + 2);
    for (int by : {1, -1}) {
        std::set<string> seen;
        string key = "haul truck";
        for (size_t i = 0; i < drives; ++i) { seen.insert(key); CHECK(Drives(*FindKey(lib, key))); key = Step(lib, key, by); }
        CHECK(seen.size() == drives && key == "haul truck");
    }
    CHECK(Step(stock, "haul truck", 1) == "dump truck" && Step(stock, "haul truck", -1) == "dozer");
    CHECK(Step(stock, "mod:gone", 1) == "haul truck" && Step(stock, "mod:gone", -1) == "dozer");

    using settings_spec::ValidateSetting;
    CHECK(ValidateSetting("design vehicle", "mod:Cat_24M.v2").normalizedValue == "mod:Cat_24M.v2");
    CHECK(ValidateSetting("design vehicle", " Loader ").normalizedValue == "loader");
    for (const char* bad : {"mod:", "mod:../x", "mod:a b", "crane"}) CHECK(!ValidateSetting("design vehicle", bad).ok);
    CHECK(ShortName("short") == "short" && ShortName(string(50, 'x')).size() == 34);
}

// Simulated: two players with stock, one shared mod and one of their own each. Every list shows what that player has.
static void TestTwoPlayers() {
    const std::map<string, string> disk{
        {"H/mods/shared/mod.toml", "id='shared'\n[[item]]\nid='tractor'\nfile='t.toml'\n"}, {"H/mods/shared/t.toml", kTractor},
        {"H/mods/host/mod.toml", "id='host'\n[[item]]\nid='host_truck'\nfile='t.toml'\n"}, {"H/mods/host/t.toml", kTractor},
        {"G/workshop-mods/7/mod.toml", "id='shared'\n[[item]]\nid='tractor'\nfile='t.toml'\n"}, {"G/workshop-mods/7/t.toml", kTractor},
        {"G/mods/guest/mod.toml", "id='guest'\n[[item]]\nid='guest_lowboy'\nfile='l.toml'\n"}, {"G/mods/guest/l.toml", kLowboy},
        {"G/remote-mods/host-1/mod.toml", "id='host'\n[[item]]\nid='host_truck'\nfile='t.toml'\n"}, {"G/remote-mods/host-1/t.toml", kTractor}};
    auto read = [&](const string& p) { const auto it = disk.find(p); return it == disk.end() ? string() : it->second; };
    auto line = [](const char* dir) { return "mod: loaded 'x' 1 from " + string(dir) + "\n"; };
    // Everything on the site, the host's machine included, is on both maps either way.
    const std::vector<string> onSite{"tractor", "host_truck", "guest_lowboy", "dozer"};
    auto list = [&](const string& log, const char* account) {
        const auto lib = Scan(grade_profile::Loaded(log, account), onSite, read);
        std::vector<string> mods;
        size_t stock = 0;
        for (const auto& v : lib.all) if (v.stock) ++stock; else { CHECK(v.problem.empty()); mods.push_back(v.id); }
        CHECK(stock == Library{}.all.size());
        std::sort(mods.begin(), mods.end());
        return mods;
    };
    using Ids = std::vector<string>;
    const string hostLog = line("H/mods/shared") + line("H/mods/host") + "site 'hill' loaded in 1 s\n";
    const string guestLog = line("G/workshop-mods/7") + line("G/mods/guest") + "net: connected\n" + line("G/remote-mods/host-1") +
        "net: playing with the host's 2 mod(s), 2 of this game's own 2 off for the session\nsite 'hill' loaded in 1 s\n";
    CHECK(list(hostLog, "H") == Ids({"host_truck", "tractor"}));
    CHECK(list(guestLog, "G") == Ids({"guest_lowboy", "tractor"}));
    // One player removes a mod, restarts and rescans. The other's list does not change.
    CHECK(list(line("G/workshop-mods/7") + "site 'hill' loaded in 1 s\n", "G") == Ids({"tractor"}));
    CHECK(list(hostLog, "H") == Ids({"host_truck", "tractor"}));
    CHECK(list("site 'hill' loaded in 1 s\n", "G").empty());
}

static void TestSweep() {
    bool vehicle;
    const auto tractor = Measure("t", kTractor, &vehicle), lowboy = Measure("l", kLowboy, &vehicle), pole = Measure("p", kPole, &vehicle);
    const auto combo = Combine(tractor, &lowboy);
    CHECK(combo.Ok() && combo.sec.size() == 2 && Near(Length(combo), 8 - 1 + 2 + 13, .01));
    CHECK(Simulate(combo, {}, false).samples.empty() && Simulate({}, {}, false).samples.empty());
    std::vector<stake::P> path{{0,0}, {0,0}, {1000,0}};
    const auto original = path;
    Hit h;
    Nearest(h, {500,7}, path, false, 6);
    CHECK(!h.road);
    Nearest(h, {500,2}, path, false, 6);
    for (bool flip : {false, true}) {
        const auto t = Simulate(combo, h, flip);
        const auto p = t.samples[t.here].pose;
        CHECK(Near(p.front.x, 500, 1e-8) && Near(p.front.z, 0, 1e-8) && Near(Delta(p.h[0], p.h[1]), 0, 1e-8) && Near(t.cutIn, 0, 1e-8));
        CHECK(t.room.size() == 60 && t.Here());
        for (const auto& r : t.room) CHECK(Near(r.left, 2.0, .02) && Near(r.right, 1.5, .02));   // the sides follow travel, not the map
        CHECK((flip ? -1 : 1) * t.Here()->side.z > 0.99);
    }
    // On a circle every axle group settles on its own concentric circle. Compare with the closed form, both ways.
    const auto one = Combine(tractor), loader = Combine(Measure("w", Loader(38), &vehicle)), trio = Combine(tractor, &pole);
    for (const auto* r : {&one, &loader, &combo, &trio}) for (double radius : {25., 40.}) {
        path = Circle(radius);
        h = {};
        Nearest(h, {radius,0}, path, true, 6);
        double sq = radius * radius;
        for (size_t i = 0; i < r->sec.size(); ++i) {
            const auto& s = r->sec[i];
            sq -= s.Span() * s.Span();
            if (i + 1 < r->sec.size()) sq += (s.next - s.axle) * (s.next - s.axle);
        }
        for (bool flip : {false, true}) {
            const auto t = Simulate(*r, h, flip);
            const auto& p = t.samples[t.here].pose;
            const double inside = radius - std::sqrt(sq);
            printf("R %.0f, %zu sections, flip %d: cut-in %.3f m, analytic %.3f m\n", radius, r->sec.size(), int(flip), std::fabs(t.cutIn), inside);
            CHECK(Near(Group(*r, p, r->sec.size()-1).Len(), std::sqrt(sq), .05) && Near(std::fabs(t.cutIn), inside, .05));
            // +z is down the map, so this circle runs clockwise and turns right until flipped.
            const auto* room = t.Here();
            CHECK(inside < 0.05 || (t.cutIn > 0) == !flip);
            const double in = flip ? room->left : room->right, out = flip ? room->right : room->left;
            CHECK(in > inside + 1 && out > 1 && !t.folded && !t.overLock);
            if (r->sec.size() == 1) {                    // rigid: exact corners
                CHECK(Near(in, radius - (std::sqrt(sq) - 1.25), .08));
                CHECK(Near(out, std::hypot(std::sqrt(sq) + 1.0, 8) - radius, .35));
            }
        }
    }
    path = {{0,0}, {20,0}, {20,15}, {60,15}};            // a right turn, then a left turn
    h = {};
    Nearest(h, {20,14}, path, false, 6);
    const auto t = Simulate(combo, h, false);
    CHECK(Delta(t.samples[t.here].pose.h[0], t.samples[t.here].pose.h[1]) > 0.1 && t.overLock && t.cutIn > 0.5);
    CHECK(Delta(t.samples.back().pose.h[0], t.samples.back().pose.h[1]) < 0);
    auto fixed = combo; fixed.lock = 0;                  // unknown steering lock: no claim either way
    CHECK(!Simulate(fixed, h, false).overLock);
    auto tight = combo; tight.sec[1].limit = 10;
    CHECK(Simulate(tight, h, false).folded && !t.folded);
    h = {};
    Nearest(h, {0,0}, path, false, 6);
    CHECK(Simulate(combo, h, false).here == 0 && Simulate(combo, h, true).here > 0);
    // A hairpin's other leg is 8 m away. It must not claim any of the room.
    path = {{0,0}, {200,0}, {200,8}, {0,8}};
    h = {};
    Nearest(h, {100,0}, path, false, 3);
    for (const auto& r : Simulate(combo, h, false).room) CHECK(r.left < 2.1 && r.right < 2.1);
    path = original;
    h = {}; Nearest(h, {500,0}, path, false, 6); Simulate(combo, h, false);
    CHECK(path.size() == original.size() && std::equal(path.begin(), path.end(), original.begin(), [](auto& a, auto& b) { return a.x == b.x && a.z == b.z && a.y == b.y; }));

    path = Circle(25); h = {}; Nearest(h, {25,0}, path, true, 6);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 100; ++i) Simulate(combo, h, i % 2);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 100;
    printf("One swept path: %.2f ms\n", ms);
    CHECK(ms < 25);                                      // generous: this also runs beside other tests
}

static int Print(const char* folder) {
    std::vector<string> dirs;
    for (const auto& e : std::filesystem::directory_iterator(folder)) if (e.is_directory()) dirs.push_back(e.path().generic_string());
    const auto lib = Scan(dirs, {}, [](const string& p) {
        std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf();
        return s.str().size() < 65536 ? s.str() : string();
    });
    const char* kinds[] = {"trailer", "front steer", "hinge", "tracks"};
    for (const auto& v : lib.all) {
        if (v.stock) continue;
        printf("%s (%s) %s\n", v.id.c_str(), v.source.c_str(), v.problem.empty() ? kinds[int(v.steer)] : v.problem.c_str());
        for (const auto& s : v.sec) printf("  front %.2f back %.2f width %.2f pivot %.3f axle %.3f next %.3f limit %.0f tyre %.2f, %zu points\n",
            s.Front(), s.Back(), 2 * s.Half(), s.pivot, s.axle, s.next, s.limit, s.tyre, s.hull.size());
        if (v.problem.empty()) printf("  lock %.0f R min %.1f %s\n", v.lock, MinRadius(v), v.note.c_str());
        for (const auto& h : v.hitches) printf("  hitch %.3f%s\n", h.at, h.plate ? " fifth wheel" : "");
        for (const auto& u : lib.all) if (Coupling(v, u)) printf("  pulls %s, %.2f m long\n", u.id.c_str(), Length(Combine(v, &u)));
    }
    printf("%d measured, %d unavailable, %d tools\n", lib.measured, lib.unavailable, lib.tools);
    return 0;
}
int main(int argc, char** argv) {
    if (argc > 1) return Print(argv[1]);
    TestMeasure(); TestFootprint(); TestDesignVehicle(); TestLibrary(); TestTwoPlayers(); TestSweep();
    printf("Swept path: %d failed\n", fails);
    return fails != 0;
}
