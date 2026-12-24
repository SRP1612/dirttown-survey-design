#pragma once
#include "dt_game.h"
namespace grade_vehicle {
inline uintptr_t Vehicle(uintptr_t site) {
    if (!site || !dtg::g_b || !dtg::g_ml || !dtg::g_ml->Controlled) return 0;
    int mode = 0;
    if (!dtg::Rd(site + dtg::g_b->seat + 4, &mode) || mode != 2) return 0;
    // Controlled also returns the local walker on foot in control mode 2.
    int seat = -1, player = -1;
    int64_t walkers = -1;
    if (!dtg::Rd(site + dtg::g_b->seat, &seat) || seat < 0 ||
        !dtg::Rd(site + dtg::g_b->player, &player) || player < 0 ||
        !dtg::Rd(site + dtg::g_b->walkers, &walkers) || walkers < 0 ||
        walkers == int64_t(seat) - player) return 0;
    return dtg::g_ml->Controlled(site);
}
// Steam 27535554. Read the same attachment list and carrier pointer
// used for "carries" in state.txt, without requesting a debug export.
inline bool MountLayout() {
    return dtg::g_b==&dtg::kPublic &&
        dtg::Is(0x116E631,"498b97f01b0100") && dtg::Is(0x116E648,"498b87e81b0100") &&
        dtg::Is(0x116E68A,"4d8b064939985010000075e7");
}
inline bool Mounted(uintptr_t site,uintptr_t carrier,uintptr_t& matched) {
    uintptr_t list=0, tool=0;
    uint64_t count=0;
    if (dtg::g_b == &dtg::kStaging4 || !site || !carrier || !dtg::Rd(site+0x11BE8,&list) ||
        !dtg::Rd(site+0x11BF0,&count) || count>4096 || (count && !list)) return false;
    for (uint64_t i=0;i<count;++i) {
        uintptr_t item=0, owner=0;
        if (!dtg::Rd(list+i*sizeof(item),&item) || !item || !dtg::Rd(item+0x1050,&owner)) return false;
        if (owner!=carrier) continue;
        if (tool || item==carrier) return false; // ambiguous, never guess the tool
        tool=item;
    }
    matched=tool;
    return true;
}
inline bool Holding(uintptr_t m) {
    uint8_t on = 0;
    return dtg::g_b != &dtg::kStaging4 && m && dtg::Rd(m + 0x5BC + dtg::g_machShift, &on) && on == 1;
}
}
