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
// Read the same attachment list and carrier pointer
// used for "carries" in state.txt, without requesting a debug export.
inline bool MountLayout() {
    if (dtg::Staging()) {
        return dtg::Is(0x106118D,"498b96e0e50000") && dtg::Is(0x10611A4,"498b86d8e50000") &&
            dtg::Is(0x10611D6,"4d8b074939986010000075e7");
    }
    return dtg::g_b==&dtg::kPublic &&
        dtg::Is(0x116E631,"498b97f01b0100") && dtg::Is(0x116E648,"498b87e81b0100") &&
        dtg::Is(0x116E68A,"4d8b064939985010000075e7");
}
inline bool Mounted(uintptr_t site,uintptr_t carrier,uintptr_t& matched) {
    uintptr_t list=0, tool=0;
    uint64_t count=0;
    if (!dtg::SupportedBuild() || !site || !carrier || !dtg::Rd(site+dtg::g_b->attachments,&list) ||
        !dtg::Rd(site+dtg::g_b->attachments+8,&count) || count>4096 || (count && !list)) return false;
    for (uint64_t i=0;i<count;++i) {
        uintptr_t item=0, owner=0;
        if (!dtg::Rd(list+i*sizeof(item),&item) || !item || !dtg::Rd(item+dtg::g_b->carrier,&owner)) return false;
        if (owner!=carrier) continue;
        if (tool || item==carrier) return false; // ambiguous, never guess the tool
        tool=item;
    }
    matched=tool;
    return true;
}
// Dirt Town's Hold Grade action validates the seat, tool and driver. Check the
// entry, branch to HoldOnSticks and release before allowing either operation.
// It is a toggle. Call it only on the main thread, right after reading Holding.
using ToggleHold = int (*)(uintptr_t site);
inline ToggleHold VerifiedToggle() {
    if (dtg::Staging()) {
        constexpr uint32_t action = 0xC497C0;
        return dtg::g_ib && dtg::Is(0xC49390, "5756534881ecd0000000488b02") &&
            dtg::Is(action, "4883ec384989c883b9501a0100020f857c000000") &&
            dtg::Is(0xC49836, "80baec0500000075214c89c14883c438e945fbffff") &&
            dtg::Is(0xC49860, "31c0c682ec05000000") ? ToggleHold(uintptr_t(dtg::g_ib) + action) : nullptr;
    }
    constexpr uint32_t action = 0xD2C1C0;
    return dtg::g_b == &dtg::kPublic && dtg::g_ib && dtg::Is(0xD2BDB0, "5756534881ecd0000000488b02") &&
        dtg::Is(action, "4883ec384989c883b9605b0100020f857c000000") &&
        dtg::Is(0xD2C236, "80baec0500000075214c89c14883c438e965fbffff") &&
        dtg::Is(0xD2C260, "31c0c682ec05000000") ? ToggleHold(uintptr_t(dtg::g_ib) + action) : nullptr;
}
inline bool Holding(uintptr_t m) {
    uint8_t on = 0;
    return m && dtg::Rd(m + 0x5BC + dtg::g_machShift, &on) && on == 1;
}
}
