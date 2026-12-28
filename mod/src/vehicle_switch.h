// Solo machine selection. Staging4's own cycle command checks eligibility
// at 94EBC8 and requests the seat at 94EC01. Never assign seat or simulator fields.
#pragma once
#include "dt_game.h"

namespace vehicle_switch {
constexpr uint32_t kEligible = 0xCDC260, kEnter = 0xD12B30;
using Eligible = bool (*)(uintptr_t, uint64_t);
using Enter = void (*)(uintptr_t, uint64_t);

inline bool Supported() {
    return dtg::g_b == &dtg::kStaging && dtg::g_ib &&
        dtg::Is(0x94EBC8, "e893d6380084c0752a") &&
        dtg::Is(0x94EBFB, "488b0b4889f2e82a3f3c00") &&
        dtg::Is(kEligible, "56534883ec284c8b81781801004889ce4889d34c39c2") &&
        dtg::Is(kEnter, "5756534883ec40488b81381b01004c8b8178180100") &&
        dtg::Is(0xD12CDE, "c783881a01000200000089b3841a0100");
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
        const auto& b = dtg::kStaging;
        uint8_t online = 1;
        int player = -1, mode = 0, pending = 0;
        uint64_t n = 0, nr = 0, ns = 0, first = 0;
        if (!s || dtg::g_b != &b || !Rd(s + 0x121E0, &online) || online ||
            !Rd(s + b.player, &player) || player != 0 ||
            !Rd(s + b.seat + 4, &mode) || mode != 2 ||
            !Rd(s + 0x11D48, &pending) || pending != -1 ||
            !Rd(s + b.mach + 8, &n) || !n || n > 4096 ||
            !Rd(s + b.walkers, &first) || first >= n || !dtg::MachineAt(s, first) ||
            !Rd(s + 0x11888, &records) || !records || !Rd(s + 0x11890, &nr) || nr < n ||
            !Rd(s + 0x11B38, &simulators) || !simulators || !Rd(s + 0x11B40, &ns) || ns < n ||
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
inline constexpr uint32_t kCameraState=0x24BC0, kCameraTransition=0x34240;
// Session replay and scripted blends live in objects the site points to.
inline constexpr uint32_t kReplay=0xB28, kBlend=0xDC80;
// duration = max(minimum, travel/speed). The game treats a speed of zero as a cut.
using StartTransition=void (*)(uintptr_t,const double*,const double*,float,float,float,float,float);
inline StartTransition cameraTransition=nullptr;

inline void Transition(uintptr_t state,const double* pivot,const double* look,float yaw,float pitch,
                       float distance,float speed,float minimum) {
    const auto now=GetTickCount64();
    if (cameraJump.site && now>=cameraJump.until) cameraJump={};
    if (cameraJump.site && state==cameraJump.site+kCameraState+0x240) {
        int mode=-1, replay=0;
        uint8_t explicitBlend=1;
        float blend=0;
        uintptr_t replays=0,blends=0;
        double x=0,z=0;
        Fleet current;
        if (dtg::Rd(cameraJump.site+kCameraState,&mode) && mode==0 &&
            dtg::Rd(cameraJump.site+kReplay,&replays) && replays && dtg::Rd(replays,&replay) && replay<0 &&
            dtg::Rd(cameraJump.site+kBlend,&blends) && blends && dtg::Rd(blends+0x20,&explicitBlend) &&
            (!explicitBlend || (dtg::Rd(blends+0x80,&blend) && blend==0)) &&
            current.Read(cameraJump.site) && dtg::Rd(uintptr_t(pivot),&x) && dtg::Rd(uintptr_t(pivot)+16,&z) &&
            cameraJump.Consume(current.site,current.current,now,x,z))
            speed=cameraJump.cut ? 0.f : 1e6f;
    }
    cameraTransition(state,pivot,look,yaw,pitch,distance,speed,minimum);
}

inline bool InstallCamera(const MLApi* api,const char* mod) {
    if (!api || api->version<2 || !api->HookCall || !Supported() ||
        !dtg::Is(0x952F0F,"498d87c04b0200") ||            // camera state in the site
        !dtg::Is(0x95AA07,"e8140cfdff") ||
        !dtg::Is(0x927989,"4c8dbb40020000") ||            // transition state in the camera
        !dtg::Is(0x928312,"c5fa11442430c5fa115c2428c57811e3c5f877") || // speed, distance, yaw
        !dtg::Is(kCameraTransition,"534883ec60c5f811742430c5f8117c2440c57811442450c5fd104140") ||
        !dtg::Is(0x34353,"c5c25ec5c5fa10ac24a8000000c5d25fc8")) return false; // max(minimum, travel/speed)
    return api->HookCall(mod,0x928325,kCameraTransition,(void*)Transition,(void**)&cameraTransition) && cameraTransition;
}
} // namespace vehicle_switch
