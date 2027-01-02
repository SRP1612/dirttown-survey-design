// Solo machine selection uses the game eligibility and enter routines. Never assign seat or simulator fields.
#pragma once
#include "dt_game.h"

namespace vehicle_switch {
using Eligible = bool (*)(uintptr_t, uint64_t);
using Enter = void (*)(uintptr_t, uint64_t);

inline bool Supported() {
    if (dtg::Staging()) {
        return dtg::g_ib &&
            dtg::Is(0x91775A, "e881053600448b4c244084c074a1") &&
            dtg::Is(0x917768, "488b0b4489cae81de13800") &&
            dtg::Is(dtg::g_b->eligible, "56534883ec284c8b81281801004889ce4889d34c39c2") &&
            dtg::Is(dtg::g_b->enter, "415741564154555756534883ec40488b81181b01004c8b8128180100") &&
            dtg::Is(0xCA5BE3, "c783501a01000200000089b34c1a0100");
    }
    return dtg::g_b == &dtg::kPublic && dtg::g_ib &&
        dtg::Is(0x9684C3, "e8888d3f00488b54243084c07525") &&
        dtg::Is(0x9684F6, "488b0ee892974400") &&
        dtg::Is(dtg::g_b->eligible, "56534883ec284c8b81685701004889ce4889d34c39c2") &&
        dtg::Is(dtg::g_b->enter, "41565756534883ec38488b81185c01004c8b81685701") &&
        dtg::Is(0xDB1E19, "c783605b01000200000089b35c5b0100");
}

struct Seat {
    int index = -1;
    uintptr_t machine = 0; // identity check only, never dereference a remembered value
    bool operator==(const Seat&) const = default;
};
struct Fleet {
    uintptr_t site = 0, records = 0, simulators = 0;
    int count = 0, walker = -1;
    Seat current;

    // The native enter routine indexes the simulator and record lists without
    // checking their lengths. Check both, even on a locally simulated site.
    bool Read(uintptr_t s) {
        *this = {};
        using dtg::Rd;
        if (!dtg::SupportedBuild()) return false;
        const auto& b = *dtg::g_b;
        uint8_t online = 1;
        int player = -1, mode = 0, pending = 0;
        uint64_t n = 0, nr = 0, ns = 0, first = 0;
        if (!s || !Rd(s + b.online, &online) || online ||
            !Rd(s + b.player, &player) || player != 0 ||
            !Rd(s + b.seat + 4, &mode) || mode != 2 ||
            !Rd(s + b.pending, &pending) || pending != -1 ||
            !Rd(s + b.mach + 8, &n) || !n || n > 4096 ||
            !Rd(s + b.walkers, &first) || first >= n || !dtg::MachineAt(s, first) ||
            !Rd(s + b.mach + 0x18, &records) || !records || !Rd(s + b.mach + 0x20, &nr) || nr < n ||
            !Rd(s + b.player + 4, &simulators) || !simulators || !Rd(s + b.player + 12, &ns) || ns < n ||
            !Rd(s + b.seat, &current.index) || !(current.machine = dtg::MachineAt(s, current.index)))
            return false;
        site = s;
        count = int(n);
        walker = int(first);
        return true;
    }

    Seat At(int index, Eligible allowed) const {
        if (index < 0 || index >= count || index == walker || index == current.index) return {};
        const uintptr_t m = dtg::MachineAt(site, index);
        uintptr_t record = 0;
        int owner = -1;
        if (!m || m == current.machine || !dtg::Rd(records + 8*index, &record) || !record ||
            !dtg::Rd(simulators + 4*index, &owner) || owner != 0 || !allowed(site, index)) return {};
        return {index, m};
    }
    Seat Cycle(int direction, Eligible allowed) const {
        for (int step = 1; step < count; ++step) {
            auto candidate = At((current.index + direction*step + count) % count, allowed);
            if (candidate.machine) return candidate;
        }
        return {};
    }
    template<class Release>
    bool Transfer(Seat target, Eligible allowed, Enter enter, Release release) const {
        Fleet fresh;
        if (!target.machine || !fresh.Read(site) || fresh.current != current ||
            fresh.At(target.index, allowed) != target) return false;
        release();
        enter(site, target.index);
        Fleet after;
        return after.Read(site) && after.current == target;
    }
};

// The game glides its chase camera to a new target at 20 m/s (0.3 s minimum), so
// a machine 300 m away takes 15 s. After an S&D switch, keep the short glide for
// a nearby machine and cut straight to a distant one. The game already resets its
// own follow filters on a target change. Other target changes keep native timing.
struct CameraJump {
    uintptr_t site=0;
    Seat target;
    uint64_t until=0;
    double x=0, z=0;
    bool cut=false;

    void Arm(uintptr_t s,Seat seat,uint64_t now,const double pos[3],const double eye[3]) {
        *this={};
        const double distance=std::hypot(pos[0]-eye[0],pos[2]-eye[2]);
        if (!s || !seat.machine || !std::isfinite(distance)) return;
        *this={s,seat,now+750,pos[0],pos[2],distance>=45};
    }
    // One transition per switch, and only toward the machine that was chosen.
    bool Consume(uintptr_t s,Seat seat,uint64_t now,double px,double pz) {
        if (!site || now>=until || s!=site || seat!=target || !(std::hypot(x-px,z-pz)<30)) return false;
        site=0;
        return true;
    }
};
inline CameraJump cameraJump;
// Staging5 moved replay and blend state into separate objects.
inline constexpr uint32_t kReplay=0xAE8, kBlend=0xDC48;
inline bool FreeCamera(uintptr_t site) {
    int replay=0;
    uint8_t explicitBlend=1;
    float blend=0;
    if (dtg::Staging()) {
        uintptr_t replays=0,blends=0;
        return dtg::Rd(site+kReplay,&replays) && replays && dtg::Rd(replays,&replay) && replay<0 &&
            dtg::Rd(site+kBlend,&blends) && blends && dtg::Rd(blends+0x20,&explicitBlend) &&
            (!explicitBlend || (dtg::Rd(blends+0x80,&blend) && blend==0));
    }
    return dtg::Rd(site+0x23E4,&replay) && replay<0 &&
        dtg::Rd(site+0x16D20,&explicitBlend) &&
        (!explicitBlend || (dtg::Rd(site+0x16D80,&blend) && blend==0));
}
// duration = max(minimum, travel/speed). The game treats a speed of zero as a cut.
using StartTransition=void (*)(uintptr_t,const double*,const double*,float,float,float,float,float);
inline StartTransition cameraTransition=nullptr;

inline void Transition(uintptr_t state,const double* pivot,const double* look,float yaw,float pitch,
                       float distance,float speed,float minimum) {
    const auto now=GetTickCount64();
    if (cameraJump.site && now>=cameraJump.until) cameraJump={};
    if (cameraJump.site && dtg::SupportedBuild() && state==cameraJump.site+dtg::g_b->cameraState+0x240) {
        int mode=-1;
        double x=0,z=0;
        Fleet current;
        if (dtg::Rd(cameraJump.site+dtg::g_b->cameraState,&mode) && mode==0 &&
            FreeCamera(cameraJump.site) &&
            current.Read(cameraJump.site) && dtg::Rd(uintptr_t(pivot),&x) && dtg::Rd(uintptr_t(pivot)+16,&z) &&
            cameraJump.Consume(current.site,current.current,now,x,z))
            speed=cameraJump.cut ? 0.f : 1e6f;
    }
    cameraTransition(state,pivot,look,yaw,pitch,distance,speed,minimum);
}

inline bool InstallCamera(const MLApi* api,const char* mod) {
    if (dtg::Staging()) {
        if (!api || api->version<2 || !api->HookCall || !Supported() ||
            !dtg::Is(0x919C59,"498d8620380200") ||            // camera state in the site
            !dtg::Is(0x922F74,"e81741feff") ||
            !dtg::Is(0x9032F6,"4c8dab40020000") ||            // transition state in the camera
            !dtg::Is(0x903C32,"c5fa11442430c5fa115c2428c57811e3c5f877") || // speed, distance, yaw
            !dtg::Is(dtg::g_b->cameraTransition,"534883ec60c5f811742430c5f8117c2440c57811442450c5fd104140") ||
            !dtg::Is(0x35753,"c5c25ec5c5fa10ac24a8000000c5d25fc8")) return false; // max(minimum, travel/speed)
        return api->HookCall(mod,0x903C45,dtg::g_b->cameraTransition,(void*)Transition,(void**)&cameraTransition) && cameraTransition;
    }
    if (!api || api->version<2 || !api->HookCall || !Supported() ||
        !dtg::Is(0x96D15D,"498d8600580300") ||            // camera state in the site
        !dtg::Is(0x973FA7,"e8042cfdff") ||
        !dtg::Is(0x943409,"4c8dbb40020000") ||            // transition state in the camera
        !dtg::Is(0x943D92,"c5fa11442430c5fa115c2428c57811e3c5f877") || // speed, distance, yaw
        !dtg::Is(dtg::g_b->cameraTransition,"534883ec60c5f811742430c5f8117c2440c57811442450c5fd104140") ||
        !dtg::Is(0x37313,"c5c25ec5c5fa10ac24a8000000c5d25fc8")) return false; // max(minimum, travel/speed)
    return api->HookCall(mod,0x943DA5,dtg::g_b->cameraTransition,(void*)Transition,(void**)&cameraTransition) && cameraTransition;
}
} // namespace vehicle_switch
