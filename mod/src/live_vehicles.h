// Read-only ML_FRAME sampling for the survey map. The site machine list is
// separate from the design vehicle and from any stored model definitions.
#pragma once
#include "dt_game.h"
#include "vehicle_markers.h"
#include "driver_seats.h"
#include <limits>

namespace vehicle_markers {
// Same build-specific position method as standalone/site.h MachPos. Never call
// it on a walker (its machine origin need not be where the player stands).
inline bool Position(uintptr_t machine, Point& out) {
    if (!machine || !dtg::SupportedBuild()) return false;
    const int posSlot = dtg::g_b == &dtg::kStaging ? 31 : 30;
    using ReadPos = void* (*)(double*, uintptr_t);
    constexpr double missing = std::numeric_limits<double>::quiet_NaN();
    alignas(32) double p[4]{missing, missing, missing, missing};
    __try {
        const auto table = *reinterpret_cast<ReadPos**>(machine);
        if (!table || !table[posSlot]) return false;
        table[posSlot](p, machine);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) return false;
    out = {p[0],p[2]};
    return true;
}
inline bool Facing(uintptr_t machine, Snapshot& frame) {
    float f[3];
    return dtg::MachineForward(machine,f) && frame.Direction(f[0],f[2]);
}

struct LocalSeat {
    driver_seats::Machine machine;
    int simulator = -1;
    bool walking = false;
    char name[224]{};
};
// Controlled also returns a walker on foot. Check the local slot, seat mode
// and machine table independently. A simulator alone never identifies a driver.
inline LocalSeat ReadSeat(uintptr_t site, const MLApi* api, int player) {
    if (!dtg::SupportedBuild()) return {};
    const auto& b=*dtg::g_b;
    int local=-1, index=-1, mode=0;
    uint64_t first=0;
    if (!site || !api || !api->Controlled || player<0 || player>=driver_seats::slots ||
        !dtg::Rd(site+b.player,&local) || local!=player || !dtg::Rd(site+b.seat,&index) || index<0 ||
        !dtg::Rd(site+b.seat+4,&mode) || mode!=2 || !dtg::Rd(site+b.walkers,&first) || first>=4096) return {};
    const auto walker=dtg::MachineAt(site,first+local), current=dtg::MachineAt(site,index);
    if (!walker || !current || current!=api->Controlled(site)) return {};
    LocalSeat seat;
    if (walker==current) { seat.walking=true; return seat; }
    uintptr_t wt=0,mt=0;
    if (!dtg::Rd(walker,&wt) || !wt || !dtg::Rd(current,&mt) || !mt || wt==mt ||
        !api->MachineName || api->MachineName(current,seat.name,sizeof seat.name)<=0) return {};
    Machine type;
    Identify(seat.name,type);
    if (type.kind==Kind::Unknown || type.kind==Kind::Tool) return {};
    seat.machine=driver_seats::Identify(index,seat.name);
    if (!seat.machine.Valid()) return {};
    if (api->version>=5 && api->Simulator) seat.simulator=api->Simulator(site,current);
    return seat;
}

struct MapFleet {
    Snapshot frame;
    uintptr_t site = 0, list = 0, control = 0; // compare identities only
    uint64_t count = 0, sampled = 0;
    driver_seats::Roster drivers;

    const Snapshot* Read(uintptr_t s, const MLApi* api, Point player, uint64_t now,
                         const driver_seats::Roster& reports = {}) {
        if (!dtg::SupportedBuild()) return nullptr;
        const auto& b = *dtg::g_b;
        uint64_t n = 0, first = 0;
        int local = -1, seat = -1, mode = 0;
        uintptr_t data = 0, walker = 0, walkerTable = 0, current = 0;
        if (!s || !api || !api->Controlled ||
            !dtg::Rd(s+b.mach,&data) || !data || !dtg::Rd(s+b.mach+8,&n) || !n || n > 4096 ||
            !dtg::Rd(s+b.player,&local) || local < 0 || !dtg::Rd(s+b.walkers,&first) ||
            first >= n || first + local >= n || !(walker = dtg::MachineAt(s,first+local)) ||
            !dtg::Rd(walker,&walkerTable) || !walkerTable ||
            !dtg::Rd(s+b.seat,&seat) || !dtg::Rd(s+b.seat+4,&mode) || mode != 2 ||
            !(current = api->Controlled(s)) || current != dtg::MachineAt(s,seat)) {
            site = 0;
            return nullptr;
        }
        // PlayerPos can fall back to the walker during a transition. Never
        // attach a vehicle symbol to that fallback or reuse a previous heading.
        Point centre{};
        frame.seated = current != walker && Position(current,centre) &&
            std::hypot(player.x-centre.x,player.z-centre.z) < .1;
        frame.directed = frame.seated && Facing(current,frame);

        // Refresh the surrounding fleet at 8 Hz, the controlled seat each frame.
        if (site != s || list != data || count != n || control != current || drivers!=reports || now - sampled >= 125) {
            drivers=reports;
            site = s; list = data; count = n; control = current; sampled = now;
            frame.others.clear();
            const bool labels=std::any_of(drivers.seats.begin(),drivers.seats.end(),[](auto m){ return m.Valid(); });
            for (uint64_t i = 0; i < n; ++i) {
                const auto m = dtg::MachineAt(s,i);
                uintptr_t table = 0;
                Point pos{};
                if (!m || m == current || !dtg::Rd(m,&table) || !table || table == walkerTable) continue;
                Machine found;
                char id[224]{};
                if (api->MachineName && api->MachineName(m,id,sizeof id) > 0) Identify(id,found);
                if (found.kind == Kind::Tool || !Position(m,pos)) continue;
                if (labels && found.kind!=Kind::Unknown) {
                    const int driver=drivers.Driver(driver_seats::Identify(uint32_t(i),id));
                    if (driver>=0 && driver!=local) {
                        const int sim=api->version>=5 && api->Simulator ? api->Simulator(s,m) : -1;
                        if (sim==-1 || sim==driver) found.driver=driver;
                    }
                }
                found.x = pos.x; found.z = pos.z;
                frame.others.push_back(found);
            }
        }
        return &frame;
    }
};
} // namespace vehicle_markers
