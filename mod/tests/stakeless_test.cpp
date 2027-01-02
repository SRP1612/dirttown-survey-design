// Exercise the real control, nearest, capture and readout hooks with no game or stick records.
#define NOMINMAX
#include "../src/bladehook.h"
#include "../src/independent_fork.h"
#include "../src/proj.h"
#include "../src/dig_pass.h"
#include <cassert>
#include <cstdio>

static trial::Edge edge{};
static uintptr_t machine;
static int toggles;

// The 25c7 simulation refreshes grade before the next readout. An empty
// native area returns false, which releases the hold immediately.
static bool Refresh(uintptr_t site, uintptr_t m) {
    const bool ok = blade::Hook<0>((void*)(site+0x1618), (void*)(site+0x1710), (void*)(site+0x1A3C),
        float(edge.x), float(edge.z), (float*)(m+0x5C0), (float*)(m+0x5D0), (float*)(m+0x5D4));
    if (!ok) *reinterpret_cast<uint8_t*>(m+0x5BC) = 0;
    return ok;
}
static bool Pose(uintptr_t m, trial::Edge* out) {
    assert(m == machine);
    *out = edge;
    return true;
}
static int Toggle(uintptr_t site) {
    ++toggles;
    auto& holding = *reinterpret_cast<uint8_t*>(machine + 0x5BC);
    if (holding) { holding = 0; return 1; }
    // An empty area causes HoldOnSticks to ask for Nearest before sampling.
    const int a = blade::NearHook<1>((void*)site, float(edge.x), float(edge.z));
    assert(a == 0);
    float h = 0;
    assert(blade::Hook<5>((void*)(site+0x1618), (void*)(site+0x1710), (void*)(site+0x1A3C),
                          float(edge.x), float(edge.z), &h, nullptr, nullptr));
    assert(std::abs(h - 10) < 1e-5);
    holding = 1;
    return 0;
}
struct Result { int valid; trial::Errors err; float telemetry[4]; };
static_assert(sizeof(Result) == 32);
static void* EmptyRead(void* out, void*, void*) {
    *static_cast<Result*>(out) = {0, {}, {1,2,3,4}};
    return out;
}
int main() {
    std::vector<uint8_t> world(0x2000), vehicle(0x700), other(0x700);
    const auto site = uintptr_t(world.data());
    const float step = .02f;
    memcpy(world.data()+0x1A3C, &step, 4);
    // The site points at its stake object. Keep both in one buffer so any write to either shows up.
    const uintptr_t stakeObject = site + 0x1610;
    memcpy(world.data()+dtg::kStakes, &stakeObject, 8);
    uintptr_t table[90]{};
    table[0x280/8] = uintptr_t(&Pose);
    auto ptr = uintptr_t(table);
    memcpy(vehicle.data(), &ptr, 8);
    const int nearest = -1;
    memcpy(vehicle.data()+0x5DC, &nearest, 4);
    machine = uintptr_t(vehicle.data());
    MLApi api{};
    api.Controlled = [](uintptr_t){return machine;};
    dtg::g_ml = &api;
    dtg::Build layout{};
    layout.poseSlot = 0x280;
    layout.seat = 32; layout.walkers = 40; layout.player = 48;
    dtg::g_b = &layout;
    world[36] = 2; world[40] = 6;
    const auto saved = world;
    edge = {100,10.125,200,0, 0,0,1,0, 4};
    auto f = trial::Road(edge,90,10);
    assert(f.area < 0 && f.pts.size() == 3);
    auto road = trial::Surface(trial::Alignment(f));
    assert(road.Banked() && road.cv.size()==1);
    assert(std::abs(road.cv[0].e-.06)<1e-8);
    auto run = std::make_shared<trial::Run>(trial::Run{site,machine,road});
    auto& ctl = blade::control;
    blade::toggleGrade = &Toggle;
    blade::originalRead = &EmptyRead;
    blade::g_nearOrig[1] = [](void*, float, float){return -1;};
    ctl.Seat(site, machine);
    assert(!toggles && !ctl.owned);
    Result out{};
    auto read = [&] { blade::ReadHook(&out,world.data(),vehicle.data()); };
    read();
    assert(!out.valid);
    trial::active.store(run);
    blade::g_on = true;
    blade::g_stdTracking = true;
    ctl.Request(100);
    blade::ReadHook(&out,world.data(),other.data());
    ctl.Capture(101);
    assert(!out.valid && !toggles);
    read();
    assert(out.valid && out.err.centre == .125f && out.err.plus == out.err.minus);
    assert(out.telemetry[0] == 1 && out.telemetry[3] == 4);
    ctl.Capture(102); ctl.Capture(103);
    assert(ctl.owned && toggles==1 && trial::captures==1);
    assert(Refresh(site,machine) && blade::Holding(machine));
    assert(*reinterpret_cast<float*>(machine+0x5C0)==10);
    assert(!Refresh(site,uintptr_t(other.data())));
    float grid = -1, gx = -1, gz = -1;
    assert(!blade::Hook<0>(world.data()+0x1618, world.data()+0x1710, world.data()+0x1A3C,100,200,&grid,&gx,&gz));
    assert(grid == -1 && gx == -1 && gz == -1);
    assert(blade::NearHook<1>(world.data(),100,200)==-1);
    float stepDummy = 0;
    assert(!blade::Hook<5>(world.data()+0x1618, world.data()+0x1710, world.data()+0x1A3C,100,200,&stepDummy,nullptr,nullptr));
    puts("PASS explicit capture, empty areas, unrelated machines, native fallback and telemetry");

    // Move forward to the PC at full bank. A 4 m blade spans 24 cm of fall.
    edge.x += 15;
    float offset = .05f;
    memcpy(vehicle.data()+0x5D8, &offset, 4);
    read();
    assert(out.valid && blade::Following(GetTickCount64()));
    assert(std::abs(out.err.centre - .075f)<1e-5 && std::abs(out.err.plus-.195f)<1e-5 &&
           std::abs(out.err.minus+.045f)<1e-5);
    for (int k = 0; k <= 20; ++k) {
        double dx, dz;
        bank::ArcAt(road.el[1], align::kPi*k/40, &edge.x, &edge.z, &dx, &dz);
        edge.dx = float(-dz); edge.dz = float(dx);
        assert(Refresh(site,machine));
        const float sx = *reinterpret_cast<float*>(machine+0x5D0);
        const float sz = *reinterpret_cast<float*>(machine+0x5D4);
        assert(std::abs(sx*edge.dx + sz*edge.dz + .06f)<1e-4);
        read();
        assert(out.valid && std::abs(out.err.plus - out.err.minus - .24f) < 1e-4);
    }
    // Follow the same bank with the actual blade rolled to the target.
    edge.y = 10 + offset;
    edge.dy = -.06f / std::sqrt(1.f + .06f*.06f);
    edge.dx = -1.f / std::sqrt(1.f + .06f*.06f);
    read();
    assert(out.valid && std::abs(out.err.plus)<1e-5 && std::abs(out.err.minus)<1e-5);
    assert(toggles==1 && saved == world && trial::refreshes == 22);
    // Reproduce the 4.08 m blade in the live dumps. The hold must survive
    // successive ticks on a straight without issuing new toggle requests.
    edge = {100,10.522,200,0,0,0,1,0,4.08f};
    for (int tick=0; tick<120; ++tick) {
        assert(Refresh(site,machine));
        read();
        assert(out.valid && blade::Holding(machine) && blade::Following(GetTickCount64()));
    }
    assert(toggles==1 && trial::captures==1 && trial::refreshes==142);
    puts("PASS hold survives tick refresh, rotating 6% cross slope, no grid or other machine overrides");
    puts("PASS 21 arc positions, signed blade tip errors, centre, grade offset and zero area changes");

    edge.x += 100;
    read();
    assert(!out.valid && trial::lost);
    ctl.Release(); ctl.Capture(200);
    assert(!ctl.owned && !blade::Holding(machine) && toggles==2);
    assert(!trial::heldMachine && !Refresh(site,machine));
    trial::lost=false;
    edge = {100,10,200,0,0,0,1,0,4};
    edge.z+=3;
    read(); // One tip outside, never a partial answer.
    assert(!out.valid && trial::lost);
    edge.z-=3;
    trial::lost=false;
    world[0x1620 + 7*32] = 24;
    read();
    assert(!out.valid && trial::lost);
    world[0x1620 + 7*32] = 0;
    trial::lost=false;
    vehicle[0x5DC]=0;
    read();
    assert(!out.valid && trial::lost);
    trial::active.store(nullptr);
    puts("PASS off-road, partial coverage, native stake and selector changes");

    // Capture on the through road while the selected source is the descending
    // branch. Every sample must use the linked surface in both directions.
    independent::Project project;
    project.features.resize(2);
    for (auto& f : project.features) f.elementId = project.nextElementId++;
    project.features[0].pts = {{-40,0,10},{0,0,10},{40,0,10}};
    project.features[1].pts = {{0,0,10},{0,45,6}};
    for (int i=0; i<2; ++i) {
        project.features[i].area=i;
        for (auto& p : project.features[i].pts) p.id=project.nextId++;
    }
    project.forks.push_back({2,4});
    auto fork = std::make_shared<junction::Fork>();
    assert(independent::Validate(project) && independent::FitFork(project,project.forks[0],{},fork.get()));
    auto network = std::make_shared<junction::Network>();
    network->Add(fork);
    auto joined = std::make_shared<trial::Run>(trial::Run{site,machine,fork->branch.surface,network});
    memcpy(vehicle.data()+0x5DC,&nearest,4);
    trial::active.store(joined);
    trial::lost=false;
    edge = {0,10,2,0,1,0,0,0,4};
    ctl.Request(300);
    read(); ctl.Capture(301);
    assert(ctl.owned && toggles==3 && trial::captures==2);
    for (int i=0; i<=200; ++i) {
        edge.z = 2 + (100-std::abs(i-100))*.125;
        double h,gx,gz;
        assert(fork->HeightGrad(edge.x,edge.z,&h,&gx,&gz));
        assert(Refresh(site,machine));
        assert(std::abs(*reinterpret_cast<float*>(machine+0x5C0)-h)<1e-5);
        assert(std::abs(*reinterpret_cast<float*>(machine+0x5D0)-gx)<1e-5);
        assert(std::abs(*reinterpret_cast<float*>(machine+0x5D4)-gz)<1e-5);
        read();
        assert(out.valid && std::abs(out.err.centre-(edge.y-h-offset))<1e-5);
        assert(std::abs(out.err.plus-out.err.minus)<1e-5 && !trial::lost);
    }
    assert(toggles==3 && saved==world);
    edge.x=12; edge.z=12;
    read();
    assert(!out.valid && trial::lost);
    ctl.Release(); ctl.Capture(600);
    trial::active.store(nullptr);
    assert(!ctl.owned && toggles==4);
    puts("PASS fork capture, 201 bidirectional grade refreshes, blade readout and target loss");

    // DT-0442. The stage shown is the one under the blade, not the road that was selected.
    for (const bool rough : {false,true}) {
        auto mixed = project;
        mixed.features[0].rough = rough; mixed.features[1].rough = !rough;
        auto fit = std::make_shared<junction::Fork>();
        assert(independent::Validate(mixed) && independent::FitFork(mixed,mixed.forks[0],{},fit.get()));
        auto links = std::make_shared<junction::Network>();
        links->Add(fit);
        for (const auto* selected : {&fit->branch.surface,&fit->main.surface}) {
            const trial::Run run{site,machine,*selected,links};
            assert(trial::RoughUnder(run,{-30,10,0,0,1,0,0,0,4}) == rough);
            assert(trial::RoughUnder(run,{0,7,35,0,1,0,0,0,4}) == !rough);
        }
        assert(trial::RoughUnder(trial::Run{site,machine,fit->branch.surface},{0,7,35,0,1,0,0,0,4}) == !rough);
    }

    // Every native group is occupied. Even group zero has a valid, unrelated
    // grade. Grid and other machines must keep it throughout the crossing.
    uint8_t sticks[8][24]{};
    for (int i=0;i<8;++i) {
        uintptr_t v[] = {uintptr_t(sticks[i]),uintptr_t(sticks[i])+24,uintptr_t(sticks[i])+24};
        memcpy(world.data()+0x1618+i*32,v,sizeof v);
    }
    const auto populated = world;
    assert(trial::SiteReady(site,true) && !trial::Empty(site));
    blade::originalRead = [](void* result,void*,void*) -> void* {
        *static_cast<Result*>(result) = {1,{8,9,10},{1,2,3,4}};
        return result;
    };
    blade::g_orig[0] = [](const void*,const void*,const void*,float,float,float* h,float*,float*) {
        *h = 55; return true;
    };
    blade::g_nearOrig[1] = [](void*,float,float){return 6;};
    independent::Project yard;
    yard.Create(65,false).pts = {{100,200,11,1,1},{140,200,11,2,2}};
    yard.Create(0,true).pts = {{90,190,10,1,3},{100,190,10,2,4},{100,210,10,3,5},{90,210,10,4,6}};
    yard.nextId = 7;
    yard.pads.push_back({1,2});
    auto pad = std::make_shared<junction::PadTransition>();
    assert(independent::Validate(yard) && independent::FitPad(yard,yard.pads.front(),{},pad.get()));
    auto design = proj::Build(independent::Design(yard),{pad->road.surface});
    proj::Attach(design,pad);
    auto mixed = std::make_shared<trial::Run>(trial::Run{site,machine,pad->road.surface});
    mixed->project = true;
    mixed->pad = pad;
    trial::active.store(mixed);
    trial::lost=false;
    edge = {100,10,200,0,0,0,1,0,4};
    ctl.Request(700);
    read();
    assert(out.valid && std::abs(out.err.centre+offset)<1e-5 && out.telemetry[3]==4);
    ctl.Capture(701);
    assert(ctl.owned && trial::heldMachine==machine && trial::nativeReadouts>0);
    assert(blade::NearHook<1>(world.data(),100,200)==6);
    blade::ReadHook(&out,world.data(),other.data());
    assert(out.valid && out.err.centre==10);
    assert(blade::Hook<0>(world.data()+0x1618,world.data()+0x1710,world.data()+0x1A3C,100,200,&grid,&gx,&gz) && grid==55);
    for (int i=0;i<=160;i++) {
        edge.x = 95 + (80-std::abs(i-80))*.25;
        double h;
        std::string on;
        assert(proj::Elevation(design,edge.x,edge.z,3,&h,&on));
        assert(Refresh(site,machine));
        assert(std::abs(*reinterpret_cast<float*>(machine+0x5C0)-h)<1e-5);
        read();
        assert(out.valid && std::abs(out.err.centre-(edge.y-h-offset))<1e-5 && !trial::lost);
    }
    edge.z+=50;
    read();
    assert(!out.valid && trial::lost);
    assert(!Refresh(site,machine) && trial::rejectedRefreshes==1);
    assert(*reinterpret_cast<float*>(machine+0x5C0)!=55);
    ctl.Release();
    trial::active.store(nullptr);
    read();
    assert(out.valid && out.err.centre==10 && world==populated);
    puts("PASS native coexistence, pad crossing, no native fallback at coverage loss and clean release");

    dig::Plan plan;
    // Flower Hill R01, F8 #48. Next moves the current target, ending at grade.
    assert(plan.Start(.5,6.2420998176114075) && plan.Last()==12);
    assert(std::abs(plan.Offset()-5.742)<1e-8);
    assert(plan.Preview().first==0 && plan.Preview().count==5 && plan.OffsetAt(-1)==plan.Offset());
    assert(std::abs(plan.OffsetAt(7)-2.242)<1e-8 && plan.index==0 && plan.OffsetAt(0)==plan.Offset());
    plan.Step(12); assert(plan.Offset()==0);
    assert(plan.Preview().first==8 && plan.OffsetAt(12)==0 && plan.OffsetAt(13)==0);
    plan.Step(-1); assert(std::abs(plan.Offset()-.242)<1e-8);
    assert(!plan.Start(0,2.5) && !plan.Start(.5,NAN));
    assert(plan.FromOffset(.25,1.1) && plan.Last()==5 && plan.Offset()==1.1);
    assert(!plan.FromOffset(.25,-.1) && !plan.FromOffset(-.5,1));
    assert(plan.Start(.5,2.500001) && plan.Last()==4 && plan.Offset()==2);
    plan.Step(-1); assert(plan.index==0);
    plan.Step(1); assert(plan.Offset()==1.5);
    plan.Finish(); plan.Step(1); assert(plan.Offset()==0 && plan.index==4);
    assert(plan.Start(.5,2.2) && plan.Last()==4);
    assert(std::abs(plan.OffsetAt(3)-.2)<1e-8 && plan.OffsetAt(4)==0 && plan.index==0);
    plan.Step(3); assert(std::abs(plan.Offset()-.2)<1e-8);
    plan.Step(1); assert(plan.Offset()==0);
    assert(plan.Start(.5,.1) && !plan.Last() && !plan.Offset());
    assert(plan.Preview().first==0 && plan.Preview().count==1 && plan.OffsetAt(0)==0);
    assert(plan.FromOffset(10000,10000) && plan.Preview().count==2 && plan.OffsetAt(1)==0);
    assert(plan.FromOffset(.01,100000) && plan.Last()==10000000 && plan.OffsetAt(0)==100000);
    plan.Step(2); assert(plan.Preview().first==0);
    plan.Step(1); assert(plan.Preview().first==1 && plan.Preview().count==5);
    plan.Finish(); plan.Step(-1);
    assert(plan.Preview().first==9999996 && plan.Preview().count==5);
    assert(std::abs(plan.Offset()-.01)<1e-8 && plan.OffsetAt(plan.index+1)==0);
    auto scan = [](const trial::Run& run, float ground) {
        dig::Scan s;
        while (!s.done && !s.failed) s.Advance(run,[&](float,float,float* y){*y=ground;return true;},3);
        assert(s.done && !s.failed && !s.lines.empty());
        return s.maxCut;
    };
    assert(std::abs(scan(*joined,12)-6)<1e-5);
    mixed->road.halfWidth = pad->road.width/2;
    assert(std::abs(scan(*mixed,12.5)-2.5)<1e-5);
    // A pad planned alone: every triangle is measured and only its own outline is drawn.
    trial::Run alone{site,machine,{}};
    alone.project = true;
    stake::Feature slab; slab.area = 9; slab.pad = true;
    slab.pts = {{0,0,3},{20,0,3},{20,10,4},{0,10,4}};
    stake::ShapePad(slab);
    alone.directPad = std::make_shared<trial::PadSurface>(5,slab);
    assert(slab.tri.size()==2 && std::abs(scan(alone,6)-3)<1e-5 && scan(alone,2)==0);
    dig::Scan high;
    // One high spot inside the pad sets the first pass. Ground outside it is never read.
    while (!high.done && !high.failed) high.Advance(alone,[](float x,float z,float* y) {
        assert(x>=-1e-3f && x<=20.001f && z>=-1e-3f && z<=10.001f);
        *y = std::hypot(x-10,z-5)<1.5f ? 7.5f : 3.f; return true; });
    assert(high.done && high.maxCut>3.8 && high.maxCut<4.2);
    for (const auto& line : high.lines) assert(line.area==9);
    dig::Scan hole;
    hole.Advance(alone,[](float,float,float*){return false;});
    assert(hole.failed && !hole.done);
    dig::Scan missing;
    missing.Advance(*mixed,[](float,float,float*){return false;});
    assert(missing.failed && !missing.done);
    {
        // A tight S-bend narrows to one lane past a T junction. Near the bend the wide road's inside edge is
        // closest to the narrow leg, outside its surface. That used to fail the whole plan, with a fork only.
        independent::Project p;
        auto road = [&](std::vector<stake::P> pts) {
            auto& f = p.Create(int(p.features.size()),false);
            for (auto& q : pts) { q.id = p.nextId++; f.pts.push_back(q); }
        };
        road({{0,0,10},{60,0,10},{120,0,10},{120,40,10},{180,40,10}});
        road({{60,0,10},{60,-80,10}});
        p.forks.push_back({2,6,0});
        p.widths[{0,3,4}] = {4,0};
        independent::RoadSettings settings;
        settings.width = 14; settings.radius = 6;
        auto fork = std::make_shared<junction::Fork>();
        assert(independent::FitFork(p,p.forks.front(),settings,fork.get()));
        auto network = std::make_shared<junction::Network>();
        network->Add(fork);
        trial::Run joinedRoads{};
        joinedRoads.road = network->roads.front()->surface;
        joinedRoads.fork = network;
        assert(std::abs(scan(joinedRoads,12)-2)<1e-5);
        // Missing terrain still refuses, and names the road that lacks it.
        dig::Scan edgeOfMap;
        while (!edgeOfMap.done && !edgeOfMap.failed)
            edgeOfMap.Advance(joinedRoads,[](float,float z,float* y){*y=12;return z>-60;});
        assert(edgeOfMap.failed && edgeOfMap.failedArea==1);
    }
    auto verify = [](trial::Run run,trial::Edge e) {
        double y,gx,gz,raised,rx,rz;
        trial::Errors a{},b{};
        assert(trial::Gradient(run,e.x,e.z,&y,&gx,&gz) && trial::Sample(run,e,0,&a));
        run.workingOffset = 1.25;
        assert(trial::Target(run,e.x,e.z,&raised) && std::abs(raised-y-1.25)<1e-6);
        assert(trial::Gradient(run,e.x,e.z,&raised,&rx,&rz) && gx==rx && gz==rz && std::abs(raised-y-1.25)<1e-6);
        assert(trial::Sample(run,e,0,&b) && std::abs(a.centre-b.centre-1.25)<1e-5 &&
            std::abs(a.plus-b.plus-1.25)<1e-5 && std::abs(a.minus-b.minus-1.25)<1e-5);
    };
    verify(*joined,{0,10,2,0,1,0,0,0,4});
    verify(*mixed,{95,10,200,0,0,0,1,0,4});
    verify(alone,{10,8,5,0,1,0,0,0,4});
    verify(*run,{100,10,200,0,0,0,1,0,4});
    puts("PASS stepped cuts, incomplete ground, joined target offsets and unchanged slope");
}
