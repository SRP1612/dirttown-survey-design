#define NOMINMAX
#include "../src/live_vehicles.h"
#include <cassert>
#include <cstdio>

namespace {
using namespace vehicle_markers;
using ReadPos = void* (*)(double*,uintptr_t);
struct Machine {
    ReadPos* table;
    double x, z;
};
static int reads = 0;
void* PositionAt(double* p, uintptr_t m) {
    ++reads;
    const auto& v = *reinterpret_cast<Machine*>(m);
    p[0] = v.x; p[1] = 0; p[2] = v.z;
    return p;
}
float* East(float* q, uintptr_t) {
    q[1] = q[3] = std::sqrt(.5f);
    return q;
}
uintptr_t Controlled(uintptr_t s) {
    int index = -1;
    if (!dtg::Rd(s+dtg::kPublic.seat,&index)) return 0;
    return dtg::MachineAt(s,index);
}

void TestFleet() {
    const auto& b = dtg::kPublic;
    dtg::g_b = &b;
    dtg::g_rot = East;
    MLApi api{};
    api.Controlled = Controlled;
    ReadPos vehicle[31]{}, walker[31]{};
    vehicle[30] = walker[30] = PositionAt;
    Machine me{vehicle,1,2}, other{vehicle,4,5}, bad{vehicle,NAN,4};
    Machine person{walker,0,0}, guest{walker,0,0};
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
    dtg::g_rot = nullptr;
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
    put(b.mach+8,uint64_t(4097));
    assert(!fleet.Read(s,&api,{0,0},231));
    dtg::g_b = nullptr;
    put(b.mach+8,uint64_t(6));
    assert(!fleet.Read(s,&api,{0,0},232));
}
} // namespace

int main() {
    TestFleet();
    Snapshot frame{};
    const float south[]{0,0,0,1}, north[]{0,1,0,0}, invalid[]{NAN,0,0,0};
    const float vertical[]{std::sqrt(.5f),0,0,std::sqrt(.5f)};
    assert(frame.Direction(south) && frame.fx == 0 && frame.fz == 1);
    assert(frame.Direction(north) && frame.fx == 0 && frame.fz == -1);
    assert(!frame.Direction(invalid) && !frame.Direction(vertical));
    Visible visible{};
    assert(visible.Add(0,0,1) && !visible.Add(10,8,1) && visible.Add(11,8,1));
    for (int i = 2; i < Visible::limit; ++i) assert(visible.Add(11*i,0,1));
    assert(!visible.Add(10000,0,1));
    puts("live vehicle markers OK");
}
