// Only for simulated public-profile inputs. Never select a production build.
#pragma once
#include "../src/dt_game.h"
#include <cstdlib>
namespace trial { struct alignas(32) Edge; }
namespace fixture {
inline int oldSlotCalls{};
inline bool WrongSlot(uintptr_t, trial::Edge*) { ++oldSlotCalls; return false; }
struct Profile {
    const dtg::Build* build = dtg::g_b;
    const MLApi* api = dtg::g_ml;
    uint8_t* image = dtg::g_ib;
    uint32_t shift = dtg::g_machShift, areas = dtg::g_areasOff, cam = dtg::g_renderCam,
             grid = dtg::g_gridOff, gridShift = dtg::g_gridShift;
    staging5::Capabilities caps = dtg::capabilities;
    staging5::Context context = dtg::bound;
    uintptr_t tick = dtg::tickSite;
    int previous = oldSlotCalls;
    Profile() {
        dtg::g_b = &dtg::kPublic;
        dtg::g_machShift = 0x30;
        dtg::g_areasOff = 0x1650;
        dtg::capabilities = {};
        dtg::capabilities.edge = dtg::capabilities.stakeRead = true;
    }
    ~Profile() {
        if (oldSlotCalls != previous) { fprintf(stderr,"FAIL legacy edge slot called %d times\n",oldSlotCalls-previous); std::abort(); }
        dtg::g_b=build; dtg::g_ml=api; dtg::g_ib=image;
        dtg::g_machShift=shift; dtg::g_areasOff=areas; dtg::g_renderCam=cam;
        dtg::g_gridOff=grid; dtg::g_gridShift=gridShift; dtg::capabilities=caps;
        dtg::bound=context; dtg::tickSite=tick;
    }
};
}
