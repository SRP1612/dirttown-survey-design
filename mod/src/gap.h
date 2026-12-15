// gap.h - the game's minimum gap between grade sticks (0.5 m, `min_gap`, checked against every stick of all 8
// colours when it plants one). The game checks it only when planting: a stick the mod moves (map drag, move here,
// the snaps) was poked in place, so it could end up closer than that. Then that layout cannot be planted back:
// undoing a Clear All on 2026-12-14 lost 3 blue sticks that sat 0.16 to 0.43 m from a neighbour. So every move
// keeps the gap: a drag or move here is pushed out to it, a snap (which must land on its spot) is refused.
// Header only, no game.
#pragma once
#include <cmath>
#include <vector>

namespace gap {

struct Pt { double x, z; };
enum Result { Ok = 0, Moved = 1, Refused = -1 };
constexpr double kDefault = 0.5;           // the game's value when it cannot be read
constexpr double kMargin = 0.02;           // pushed out to the gap plus this (float rounding in the game's records)

// the stick nearest (x, z) closer than minGap; -1: none
inline int TooClose(const std::vector<Pt>& others, double minGap, double x, double z, double* dist = nullptr) {
    int best = -1; double bd = minGap;
    for (size_t i = 0; i < others.size(); i++) {
        const double d = std::hypot(x - others[i].x, z - others[i].z);
        if (d < bd) { bd = d; best = int(i); }
    }
    if (dist) *dist = bd;
    return best;
}
// keep (x, z) at least minGap from every other stick. nudge: push it straight away from the stick it is too close to
// (a few rounds, for a spot between two sticks); else refuse. *hit: the first stick it was too close to (or -1).
inline Result Keep(const std::vector<Pt>& others, double minGap, bool nudge, double* x, double* z, int* hit = nullptr) {
    if (hit) *hit = -1;
    if (!(minGap > 0) || !std::isfinite(*x) || !std::isfinite(*z)) return Ok;
    bool moved = false;
    for (int round = 0; round < 8; round++) {
        double d = 0;
        const int i = TooClose(others, minGap, *x, *z, &d);
        if (i < 0) return moved ? Moved : Ok;
        if (hit && *hit < 0) *hit = i;
        if (!nudge) return Refused;
        double ux = *x - others[i].x, uz = *z - others[i].z;
        if (d < 1e-6) { ux = 1; uz = 0; d = 1; }             // right on top of it: push east
        *x = others[i].x + ux / d * (minGap + kMargin);
        *z = others[i].z + uz / d * (minGap + kMargin);
        moved = true;
    }
    return TooClose(others, minGap, *x, *z) < 0 ? Moved : Refused;   // boxed in by sticks on every side
}

}  // namespace gap
