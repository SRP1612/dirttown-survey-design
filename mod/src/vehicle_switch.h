// Solo machine selection. The public game's own cycle command checks eligibility
// at 9684C3 and requests the seat at 9684F9. Never assign seat or simulator fields.
#pragma once
#include "dt_game.h"

namespace vehicle_switch {
constexpr uint32_t kEligible = 0xD61250, kEnter = 0xDB1C90;
using Eligible = bool (*)(uintptr_t, uint64_t);
using Enter = void (*)(uintptr_t, uint64_t);

inline bool Supported() {
    return dtg::g_b == &dtg::kPublic && dtg::g_ib &&
        dtg::Is(0x9684C3, "e8888d3f00488b54243084c07525") &&
        dtg::Is(0x9684F6, "488b0ee892974400") &&
        dtg::Is(kEligible, "56534883ec284c8b81685701004889ce4889d34c39c2") &&
        dtg::Is(kEnter, "41565756534883ec38488b81185c01004c8b81685701") &&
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
        const auto& b = dtg::kPublic;
        uint8_t online = 1;
        int player = -1, mode = 0, pending = 0;
        uint64_t n = 0, nr = 0, ns = 0, first = 0;
        if (!s || dtg::g_b != &b || !Rd(s + 0x163B8, &online) || online ||
            !Rd(s + b.player, &player) || player != 0 ||
            !Rd(s + b.seat + 4, &mode) || mode != 2 ||
            !Rd(s + 0x15E28, &pending) || pending != -1 ||
            !Rd(s + b.mach + 8, &n) || !n || n > 4096 ||
            !Rd(s + b.walkers, &first) || first >= n || !dtg::MachineAt(s, first) ||
            !Rd(s + 0x15778, &records) || !records || !Rd(s + 0x15780, &nr) || nr < n ||
            !Rd(s + 0x15C18, &simulators) || !simulators || !Rd(s + 0x15C20, &ns) || ns < n ||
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

// For a verified distant seat transfer, let the chase camera's own filter
// take its reset branch once for each of its two positional anchors.
struct CameraJump {
    uintptr_t site=0;
    Seat target;
    uint64_t until=0;
    unsigned remaining=0;
    double x=0, z=0;

    void Arm(uintptr_t s,Seat seat,uint64_t now,const double pos[3],const double eye[3]) {
        *this={};
        const double distance=std::hypot(pos[0]-eye[0],pos[2]-eye[2]);
        if (!s || !seat.machine || !std::isfinite(distance) || distance<45) return;
        *this={s,seat,now+750,3,pos[0],pos[2]};
    }
    bool Consume(uintptr_t s,Seat seat,uint64_t now,unsigned anchor,double px,double pz) {
        if (!remaining || now>=until || s!=site || seat!=target ||
            !(std::hypot(x-px,z-pz)<30) || !(remaining&anchor)) return false;
        remaining&=~anchor;
        return true;
    }
};
inline CameraJump cameraJump;
inline constexpr uint32_t kCameraState=0x35800, kSmoothCamera=0x1BAD140;
using SmoothCamera=void (*)(uintptr_t,const double*,const void*,uint32_t,float,float,float,int);
inline SmoothCamera cameraFilter[2]{};

template<unsigned Anchor>
inline void Smooth(uintptr_t state,const double* pos,const void* velocity,uint32_t step,
                   float lag,float velocityLag,float dt,int reset) {
    const auto now=GetTickCount64();
    if (cameraJump.remaining && now>=cameraJump.until) cameraJump={};
    if (cameraJump.remaining && state==cameraJump.site+kCameraState+(Anchor==0 ? 0x60 : 0xE0)) {
        int mode=-1, replay=0;
        uint8_t explicitBlend=1;
        float blend=0;
        double x=0,z=0;
        Fleet current;
        if (dtg::Rd(cameraJump.site+kCameraState,&mode) && mode==0 &&
            dtg::Rd(cameraJump.site+0x23E4,&replay) && replay<0 &&
            dtg::Rd(cameraJump.site+0x16D20,&explicitBlend) &&
            (!explicitBlend || (dtg::Rd(cameraJump.site+0x16D80,&blend) && blend==0)) &&
            current.Read(cameraJump.site) && dtg::Rd(uintptr_t(pos),&x) && dtg::Rd(uintptr_t(pos)+16,&z) &&
            cameraJump.Consume(current.site,current.current,now,1u<<Anchor,x,z))
            reset=1;
    }
    cameraFilter[Anchor](state,pos,velocity,step,lag,velocityLag,dt,reset);
}

inline bool InstallCamera(const MLApi* api,const char* mod) {
    if (!api || api->version<2 || !api->HookCall || !Supported() ||
        !dtg::Is(0x96D15D,"498d8600580300") ||
        !dtg::Is(0x973FA7,"e8042cfdff") ||
        !dtg::Is(0x943023,"488d4b60") || !dtg::Is(0x9430A2,"488d8be0000000") ||
        !dtg::Is(kSmoothCamera,"4881ec98000000c5f811b42480000000") ||
        !dtg::Is(0x1BAD15D,"80bc24d8000000000f85e5000000") ||
        !dtg::Is(0x1BAD25B,"c5fd114920c5fd1109")) return false;
    return api->HookCall(mod,0x943084,kSmoothCamera,(void*)Smooth<0>,(void**)&cameraFilter[0]) && cameraFilter[0] &&
           api->HookCall(mod,0x9430E9,kSmoothCamera,(void*)Smooth<1>,(void**)&cameraFilter[1]) && cameraFilter[1];
}
} // namespace vehicle_switch
