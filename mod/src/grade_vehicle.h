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
inline bool Holding(uintptr_t m) {
    uint8_t on = 0;
    return m && dtg::Rd(m + 0x5BC + dtg::g_machShift, &on) && on == 1;
}
}
