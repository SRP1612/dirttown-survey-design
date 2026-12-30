#define NOMINMAX
#include "../src/live_vehicles.h"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
using namespace vehicle_markers;
using ReadPos = void* (*)(double*,uintptr_t);
struct FakeMachine {
    ReadPos* table;
    double x, z;
    float yaw = 0;                                       // from south (+Z) toward east (+X)
};
static int reads = 0;
void* PositionAt(double* p, uintptr_t m) {
    ++reads;
    const auto& v = *reinterpret_cast<FakeMachine*>(m);
    p[0] = v.x; p[1] = 0; p[2] = v.z;
    return p;
}
// Slot 31 as the game fills it: three float columns, then a double position at 0x40. Simulated, not game code.
void* TransformAt(double* out, uintptr_t m) {
    const auto& v = *reinterpret_cast<FakeMachine*>(m);
    const float c = std::cos(v.yaw), s = std::sin(v.yaw);
    const float columns[12]{c,0,-s,0, 0,1,0,0, s,0,c,0};
    const double at[4]{v.x,0,v.z,1};
    memcpy(out,columns,sizeof columns); memcpy(out+8,at,sizeof at);
    return out;
}
void* Unfilled(double* out, uintptr_t) { return out; }
void* Skewed(double* out, uintptr_t m) { TransformAt(out,m); reinterpret_cast<float*>(out)[8] = 3; return out; }
void* Faults(double*, uintptr_t) { return *reinterpret_cast<void* volatile*>(8); }
float* Walking(float* q, uintptr_t) { q[3] = 1; return q; } // the walking figure's routine: never right for a machine
constexpr float kEast = 1.57079633f;
uintptr_t Controlled(uintptr_t s) {
    int index = -1;
    if (!dtg::Rd(s+dtg::kStaging.seat,&index)) return 0;
    return dtg::MachineAt(s,index);
}

void TestFleet() {
    const auto& b = dtg::kStaging;
    dtg::g_b = &b;
    dtg::g_rot = Walking;
    MLApi api{};
    api.Controlled = Controlled;
    ReadPos vehicle[33]{}, walker[33]{};
    vehicle[31] = walker[31] = PositionAt;
    vehicle[32] = TransformAt;
    FakeMachine me{vehicle,1,2,kEast}, other{vehicle,4,5}, bad{vehicle,NAN,4};
    FakeMachine person{walker,0,0}, guest{walker,0,0};
    uintptr_t list[]{uintptr_t(&me),uintptr_t(&person),uintptr_t(&guest),uintptr_t(&other),0,uintptr_t(&bad)};
    std::vector<unsigned char> site(b.player+16);
    const auto s = uintptr_t(site.data());
    auto put = [&](uint32_t off, auto value) { memcpy(site.data()+off,&value,sizeof value); };
    put(b.mach,uintptr_t(list)); put(b.mach+8,uint64_t(6));
    put(b.walkers,int64_t(1)); put(b.player,1); put(b.seat,0); put(b.seat+4,2);
    MapFleet fleet;
    auto frame = fleet.Read(s,&api,{1,2},100);
    assert(frame && frame->seated && frame->directed && reads == 3);
    assert(std::abs(frame->fx-1)<1e-5 && std::abs(frame->fz)<1e-5);
    assert(frame->others.size() == 1 && frame->others[0].x == 4 && frame->others[0].z == 5);
    // No stale heading after a failed read. Surrounding vehicles update at 8 Hz.
    vehicle[32] = nullptr;
    other.x = 13;
    frame = fleet.Read(s,&api,{1,2},120);
    assert(frame && frame->seated && !frame->directed && reads == 4);
    assert(frame->others[0].x == 4);
    frame = fleet.Read(s,&api,{1,2},225);
    assert(frame && frame->others[0].x == 13);
    assert(!fleet.Read(s,&api,{0,0},226)->seated); // walker position fallback
    put(b.seat,3);
    frame = fleet.Read(s,&api,{13,5},227);
    assert(frame && frame->seated && frame->others.size() == 1 && frame->others[0].x == 1);
    put(b.seat,2);
    frame = fleet.Read(s,&api,{0,0},228);
    assert(frame && !frame->seated && frame->others.size() == 2);
    put(b.seat+4,0);
    assert(!fleet.Read(s,&api,{0,0},229));
    put(b.seat+4,2);
    list[0] = 0;
    assert(fleet.Read(s,&api,{0,0},230)->others.size() == 1);
    // Names come from the loader's own reader. Attached tools and loads are not machines.
    static const char* id = "";
    api.MachineName = [](uintptr_t,char* out,int n) { return snprintf(out,size_t(n),"%s",id); };
    uint64_t at = 1000;
    auto named = [&](const char* name) { id = name; return fleet.Read(s,&api,{0,0},at += 200); };
    assert(named("dozer_3")->others[0].kind == Kind::Dozer);
    assert(named("")->others[0].kind == Kind::Unknown);
    assert(named("large_loader_2_bucket")->others.empty());
    assert(named("delivered_volvo_l350h_2")->others[0].kind == Kind::Named);
    // The stand-alone API has no Simulator function. A current seat can
    // still be observed, and two nearby dozers have distinct identities.
    api.version=5;
    list[0]=uintptr_t(&me);
    api.MachineName=[](uintptr_t m,char* out,int n) {
        return snprintf(out,size_t(n),"%s",reinterpret_cast<FakeMachine*>(m)->x==1 ? "dozer" : "dozer_2");
    };
    assert(ReadSeat(s,&api,1).walking && !ReadSeat(s,&api,0).machine.Valid());
    put(b.seat,0);
    const auto seated=ReadSeat(s,&api,1);
    assert(seated.machine==driver_seats::Identify(0,"dozer") && seated.simulator==-1 && !seated.walking);
    put(b.seat+4,0);
    assert(!ReadSeat(s,&api,1).machine.Valid());
    put(b.seat+4,2); put(b.seat,2);
    const auto second=driver_seats::Identify(3,"dozer_2");
    driver_seats::Roster roster;
    roster.Add({99,0,second});
    auto show=[&] { return fleet.Read(s,&api,{0,0},at+=130,roster); };
    frame=show();
    assert(frame->others.size()==2 && frame->others[0].driver==-1 && frame->others[1].driver==0);
    static int sim=2;
    api.Simulator=[](uintptr_t,uintptr_t) { return sim; };
    assert(show()->others[1].driver==-1); // handover conflict
    sim=-2;
    assert(show()->others[1].driver==-1);
    sim=0;
    frame=show();
    assert(frame->others[1].driver==0 && frame->others[0].driver==-1);
    roster={};
    assert(fleet.Read(s,&api,{0,0},at+1,roster)->others[1].driver==-1); // vacated before next sample
    roster.Add({99,2,driver_seats::Identify(3,"dozer")});
    assert(roster.Driver(second)==-1);
    roster={};
    roster.Add({99,2,second}); roster.Add({99,3,second});
    assert(roster.Driver(second)==-1);
    roster={};
    roster.Add({99,2,second}); roster.Add({99,2,seated.machine});
    assert(roster.Driver(second)==-1 && roster.Driver(seated.machine)==-1);
    put(b.mach+8,uint64_t(4097));
    assert(!fleet.Read(s,&api,{0,0},231));
    dtg::g_b = nullptr;
    put(b.mach+8,uint64_t(6));
    assert(!fleet.Read(s,&api,{0,0},232));
}

// Simulated site: the game appends a new machine after the walkers. Vehicles there from the start and ones spawned
// later must both appear, move and leave without a reload.
void TestLateSpawns() {
    const auto& b = dtg::kStaging;
    dtg::g_b = &b;
    MLApi api{};
    api.Controlled = Controlled;
    ReadPos vehicle[33]{}, walker[33]{};
    vehicle[31] = walker[31] = PositionAt;
    vehicle[32] = TransformAt;
    FakeMachine first{vehicle,10,10}, person{walker,0,0}, guest{walker,0,0}, late{vehicle,20,20,kEast}, later{vehicle,30,30};
    uintptr_t list[8]{uintptr_t(&first),uintptr_t(&person),uintptr_t(&guest)}, grown[8]{};
    std::vector<unsigned char> site(b.player+16);
    const auto s = uintptr_t(site.data());
    auto put = [&](uint32_t off, auto value) { memcpy(site.data()+off,&value,sizeof value); };
    put(b.mach,uintptr_t(list)); put(b.mach+8,uint64_t(3));
    put(b.walkers,int64_t(1)); put(b.player,0); put(b.seat,1); put(b.seat+4,2);
    auto at = [](const Snapshot* f, size_t i, double x, double z) { return f && i < f->others.size() && f->others[i].x == x && f->others[i].z == z; };
    MapFleet fleet;
    auto frame = fleet.Read(s,&api,{0,0},1000);
    assert(frame && frame->others.size() == 1 && at(frame,0,10,10));
    list[3] = uintptr_t(&late); put(b.mach+8,uint64_t(4));      // spawned: on the very next frame, not the next refresh
    frame = fleet.Read(s,&api,{0,0},1001);
    assert(frame && frame->others.size() == 2 && at(frame,0,10,10) && at(frame,1,20,20));
    memcpy(grown,list,sizeof list);                             // and again when the game moves its list
    grown[4] = uintptr_t(&later); put(b.mach,uintptr_t(grown)); put(b.mach+8,uint64_t(5));
    frame = fleet.Read(s,&api,{0,0},1002);
    assert(frame && frame->others.size() == 3 && at(frame,2,30,30));
    // Position refresh on its own: nothing about the list changes, whoever drives.
    first.x = 11; late.x = 21;
    frame = fleet.Read(s,&api,{0,0},1126);
    assert(at(frame,0,10,10) && at(frame,1,20,20));
    frame = fleet.Read(s,&api,{0,0},1127);
    assert(at(frame,0,11,10) && at(frame,1,21,20) && at(frame,2,30,30));
    late.z = 25;                                                // after the map was closed for a while
    frame = fleet.Read(s,&api,{0,0},60000);
    assert(frame->others.size() == 3 && at(frame,1,21,25));
    // Seated in the late one: it becomes the player's symbol, with its own heading.
    put(b.seat,3);
    frame = fleet.Read(s,&api,{21,25},60001);
    assert(frame && frame->seated && frame->directed && std::abs(frame->fx-1) < 1e-5 && frame->others.size() == 2);
    put(b.seat,1); put(b.mach+8,uint64_t(4));                   // removed
    frame = fleet.Read(s,&api,{0,0},60002);
    assert(frame && !frame->seated && frame->others.size() == 2);
}

void TestForward() {
    dtg::g_b = &dtg::kStaging;
    ReadPos table[33]{};
    FakeMachine m{table,5,6,kEast};
    const auto p = uintptr_t(&m);
    float f[3]{};
    assert(!dtg::MachineForward(0,f) && !dtg::MachineForward(p,f));
    table[32] = TransformAt;
    assert(dtg::MachineForward(p,f) && std::abs(f[0]-1) < 1e-5 && std::abs(f[2]) < 1e-5);
    m.yaw = 2*kEast;
    assert(dtg::MachineForward(p,f) && std::abs(f[2]+1) < 1e-5);
    m.yaw = 0;                                                  // the base class's "no rotation" is not a heading
    assert(!dtg::MachineForward(p,f));
    m.yaw = kEast;
    for (ReadPos broken : {Unfilled,Skewed,Faults}) { table[32] = broken; assert(!dtg::MachineForward(p,f)); }
    table[32] = TransformAt;
    dtg::g_b = nullptr;                                         // the slots are known for the public build only
    assert(!dtg::MachineForward(p,f));
}
} // namespace

int main() {
    TestFleet();
    TestLateSpawns();
    TestForward();
    Snapshot frame{};
    assert(frame.Direction(0,1) && frame.fx == 0 && frame.fz == 1);
    assert(frame.Direction(0,-.5f) && frame.fx == 0 && frame.fz == -1);
    assert(!frame.Direction(NAN,0) && !frame.Direction(0,.001f));
    Visible visible{};
    assert(visible.Add(0,0,1) && !visible.Add(22,8,1) && visible.Add(23,8,1));
    assert(visible.marks[0].more == 1 && visible.marks[1].more == 0);
    for (int i = 2; i < Visible::limit; ++i) assert(visible.Add(23*i,0,1));
    assert(!visible.Add(10000,0,1) && visible.count == Visible::limit);
    assert(!visible.Add(1,0,1) && visible.marks[0].more == 2); // still counted when full

    auto kind = [](const char* id) { Machine m; Identify(id,m); return m.kind; };
    auto name = [](const char* id) { Machine m; Identify(id,m); return std::string_view(m.kind == Kind::Named ? m.name : "?") == id; };
    assert(kind("hauler") == Kind::Haul && kind("delivered_hauler_12") == Kind::Haul && kind("truck_2") == Kind::Pickup);
    assert(kind("hooklift") == Kind::Dump && kind("medium_loader") == Kind::Loader && kind("dirtbike_6") == Kind::Bike);
    for (const char* tool : {"large_loader_bucket","excavator_own_bucket","excavator_2_own_bucket","delivered_pipe_12",
                             "delivered_pipe_small_2","hooklift_tipper","truck_forward_station","breaker","delivered_planing_bucket"})
        assert(kind(tool) == Kind::Tool);
    // A mod keeps its own ID, numbers included. Never a stock name that merely looks alike.
    for (const char* mod : {"hauler_l60d","excavator_x","dozer_","bulldozer_d11","cat_797","d12_blade","my_bucket"}) assert(kind(mod) == Kind::Named);
    Machine m;
    Identify("delivered_volvo_l350h_2",m);
    assert(!strcmp(m.name,"volvo l350h 2"));
    Identify("delivered_a_very_long_machine_identifier",m);
    assert(m.kind == Kind::Named && strlen(m.name) == sizeof m.name - 1 && std::string_view(m.name).ends_with("..."));
    assert(name("tc100"));
    for (const char* bad : {"","delivered_","123","_","bad\x01id","caf\xc3\xa9","50%d"}) assert(kind(bad) == Kind::Unknown);
    puts("live vehicle markers OK");
}
