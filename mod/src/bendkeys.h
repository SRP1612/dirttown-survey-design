// bendkeys.h - drops chosen bend radii / banks whose stick is gone, so a later stick cannot inherit them.
// Keys are BendKey's: (colour + 1) << 32 | stick id for the game's sticks (colour 0..7); a design file's keys
// (1000 + feature) are never touched. The game numbers a colour's sticks from `next` (its next id), and after a
// load `next` is the save's highest id + 1: a key left in a radii file for a stick the save never had (planted,
// given a radius, quit without saving) would land on the next stick planted with that id.
#pragma once
#include <cstdint>
#include <map>
#include <vector>

namespace bendkeys {

struct Colour {
    bool known = false;                    // false: this colour was not read, its keys are kept
    uint32_t next = 0;                     // the game's next id for this colour (0 = not known)
    std::vector<uint32_t> ids;             // the sticks it holds now
};

enum Mode {
    kFuture,   // drop only ids the game has not handed out yet (>= next): safe at any time once the colour is read
    kAbsent,   // drop every id the colour does not hold now (also kFuture's): when the game saves its sticks
};

// removes the stale keys of the game's colours from m; returns how many went
template <class V>
size_t Prune(std::map<uint64_t, V>& m, const Colour (&c)[8], Mode mode) {
    size_t gone = 0;
    for (auto it = m.begin(); it != m.end();) {
        const uint64_t hi = it->first >> 32;
        const uint32_t id = uint32_t(it->first);
        bool drop = false;
        if (hi >= 1 && hi <= 8 && c[hi - 1].known) {
            const Colour& col = c[hi - 1];
            if (col.next && id >= col.next) drop = true;
            else if (mode == kAbsent) {
                drop = true;
                for (uint32_t k : col.ids) if (k == id) { drop = false; break; }
            }
        }
        if (drop) { it = m.erase(it); gone++; } else ++it;
    }
    return gone;
}

}  // namespace bendkeys
