// loop.h - closed roads ("loops"): the order the mod links a loop colour's sticks in, instead of the game's.
//
// The game links a road's sticks by position (stakeout.h GameRoadOrder): it starts from the two sticks farthest
// apart, so a ring of sticks becomes an open road that cuts across or doubles back. A colour marked as a loop is
// instead linked in an order the mod keeps per save (a list of stick ids) and closed from its last stick back to its
// first. The blade hook (bladehook.h) then grades the machines to that loop, not to the game's road.
//
//   - Marking a colour as a loop starts from the order the sticks were placed (the game's list order).
//   - A stick added later goes where it adds the least length to the loop (between its two nearest neighbours on
//     the loop, usually); a deleted stick simply leaves the order.
//   - Tidy: the shortest loop through the sticks (farthest insertion, then 2-opt), for sticks placed in any order.
//   - Later: one stick swapped with the next one along the loop, to fix a single stick by hand.
// Pure logic: no game, no settings, no files. Tested by tests/loop_test.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace loop {

struct Pt { double x = 0, z = 0; uint32_t id = 0; };

inline double D(const Pt& a, const Pt& b) { return std::hypot(a.x - b.x, a.z - b.z); }

// the loop's length in plan, closing leg included
inline double Length(const std::vector<Pt>& p, const std::vector<size_t>& o) {
    double L = 0;
    for (size_t i = 0; i < o.size(); i++) L += D(p[o[i]], p[o[(i + 1) % o.size()]]);
    return o.size() > 1 ? L : 0;
}

// put stick k into the closed order where it adds the least length (ties: the earliest place)
inline void Insert(const std::vector<Pt>& p, std::vector<size_t>& o, size_t k) {
    if (o.size() < 2) { o.push_back(k); return; }
    size_t at = o.size(); double best = 1e300;
    for (size_t i = 0; i < o.size(); i++) {
        const size_t a = o[i], b = o[(i + 1) % o.size()];
        const double c = D(p[a], p[k]) + D(p[k], p[b]) - D(p[a], p[b]);
        if (c < best - 1e-9) { best = c; at = i + 1; }
    }
    o.insert(o.begin() + at, k);
}

// The loop order (indices into p, which is in the game's list order = placing order): the stored ids that still
// exist, in their stored order; then every stick not in it, in placing order, slotted in where it adds the least.
// Nothing stored: the placing order.
inline std::vector<size_t> Order(const std::vector<Pt>& p, const std::vector<uint32_t>& stored) {
    std::vector<size_t> o;
    std::vector<bool> used(p.size(), false);
    for (uint32_t id : stored)
        for (size_t k = 0; k < p.size(); k++)
            if (!used[k] && p[k].id == id) { o.push_back(k); used[k] = true; break; }
    const bool fresh = o.empty();
    for (size_t k = 0; k < p.size(); k++) {
        if (used[k]) continue;
        if (fresh) o.push_back(k); else Insert(p, o, k);
        used[k] = true;
    }
    return o;
}

// do legs a-b and c-d cross (properly, not at a shared end)?
inline bool Cross(const Pt& a, const Pt& b, const Pt& c, const Pt& d) {
    auto s = [](const Pt& p, const Pt& q, const Pt& r) { return (q.x - p.x) * (r.z - p.z) - (q.z - p.z) * (r.x - p.x); };
    const double d1 = s(a, b, c), d2 = s(a, b, d), d3 = s(c, d, a), d4 = s(c, d, b);
    return ((d1 > 1e-9 && d2 < -1e-9) || (d1 < -1e-9 && d2 > 1e-9)) && ((d3 > 1e-9 && d4 < -1e-9) || (d3 < -1e-9 && d4 > 1e-9));
}
// how many times the loop crosses itself (0 for a plain ring; a figure eight has 1)
inline int Crossings(const std::vector<Pt>& p, const std::vector<size_t>& o) {
    const size_t n = o.size(); int c = 0;
    if (n < 4) return 0;
    for (size_t i = 0; i < n; i++)
        for (size_t j = i + 2; j < n; j++) {
            if (i == 0 && j == n - 1) continue;                      // neighbours across the closing leg
            if (Cross(p[o[i]], p[o[(i + 1) % n]], p[o[j]], p[o[(j + 1) % n]])) c++;
        }
    return c;
}

// the shortest loop the mod can find: farthest insertion, then 2-opt (reverse a stretch while that shortens it).
// Starts at the first placed stick and keeps the direction of the placing order where it can.
inline std::vector<size_t> Tidy(const std::vector<Pt>& p) {
    const size_t n = p.size();
    std::vector<size_t> o;
    if (n < 4) { for (size_t k = 0; k < n; k++) o.push_back(k); return o; }
    size_t bi = 0, bj = 1; double farD = -1;
    for (size_t i = 0; i < n; i++) for (size_t j = i + 1; j < n; j++) if (D(p[i], p[j]) > farD) { farD = D(p[i], p[j]); bi = i; bj = j; }
    o = {bi, bj};
    std::vector<bool> in(n, false); in[bi] = in[bj] = true;
    for (size_t step = 2; step < n; step++) {
        size_t k = n; double fd = -1;
        for (size_t c = 0; c < n; c++) {
            if (in[c]) continue;
            double nd = 1e300; for (size_t q : o) nd = std::min(nd, D(p[c], p[q]));
            if (nd > fd) { fd = nd; k = c; }
        }
        Insert(p, o, k); in[k] = true;
    }
    for (int pass = 0; pass < 100; pass++) {                       // 2-opt
        bool better = false;
        for (size_t i = 0; i + 1 < n; i++)
            for (size_t j = i + 2; j < n; j++) {
                if (i == 0 && j == n - 1) continue;
                const size_t a = o[i], b = o[i + 1], c = o[j], d = o[(j + 1) % n];
                if (D(p[a], p[c]) + D(p[b], p[d]) < D(p[a], p[b]) + D(p[c], p[d]) - 1e-9) {
                    std::reverse(o.begin() + i + 1, o.begin() + j + 1); better = true;
                }
            }
        if (!better) break;
    }
    // start at the first placed stick; run the way the placing order mostly runs
    std::rotate(o.begin(), std::find(o.begin(), o.end(), size_t(0)), o.end());
    std::vector<size_t> pos(n); for (size_t i = 0; i < n; i++) pos[o[i]] = i;
    int fwd = 0;
    for (size_t k = 0; k + 1 < n; k++) { const size_t d = (pos[k + 1] + n - pos[k]) % n; if (d == 1) fwd++; else if (d == n - 1) fwd--; }
    if (fwd < 0) std::reverse(o.begin() + 1, o.end());
    return o;
}

inline std::vector<uint32_t> Ids(const std::vector<Pt>& p, const std::vector<size_t>& o) {
    std::vector<uint32_t> v; v.reserve(o.size());
    for (size_t k : o) v.push_back(p[k].id);
    return v;
}

// the stored loop names none of the colour's sticks now (all of them deleted, a new road planted in the colour):
// the loop is stale. Stick ids are not reused within a save. Nothing stored or no sticks: not stale.
inline bool Stale(const std::vector<uint32_t>& stored, const std::vector<uint32_t>& now) {
    if (stored.empty() || now.empty()) return false;
    for (uint32_t id : now) if (std::find(stored.begin(), stored.end(), id) != stored.end()) return false;
    return true;
}
// the same over n records with an .id (the game's sticks), with no list built: it runs every frame (R-LOOP-3)
template <class T> bool StaleIds(const std::vector<uint32_t>& stored, const T* p, size_t n) {
    if (stored.empty() || !n) return false;
    for (size_t i = 0; i < n; i++) if (std::find(stored.begin(), stored.end(), uint32_t(p[i].id)) != stored.end()) return false;
    return true;
}

// swap stick id with the next one along the loop (the last with the first); false if id is not in the loop
inline bool Later(std::vector<uint32_t>& ids, uint32_t id) {
    for (size_t i = 0; i < ids.size(); i++)
        if (ids[i] == id) { std::swap(ids[i], ids[(i + 1) % ids.size()]); return ids.size() > 1; }
    return false;
}

// ---------------------------------------------------------------- per-save file
// <save>_loops.txt: one line per loop colour, "area id id id ...". A colour with no line is an ordinary road.
struct Set {
    bool on[8] = {};
    std::vector<uint32_t> ids[8];
    bool Any() const { for (bool b : on) if (b) return true; return false; }
};
// A loop's order as built (a stick added since slotted in) becomes the one kept for the save. A stored id the
// built order lacks (a deleted stick) stays in its place, after the stored id before it: undo plants that stick back
// with a new id (Remap), and it goes back into the same slot rather than wherever it adds least. Order() skips such
// ids while they are gone; the game's save drops them (Prune).
// Not while a load settles (R-LOOP-1): the sticks read then may still be the last save's, and their order would
// overwrite this save's (a tidied or hand-swapped order lost). true: s changed (save it).
inline std::vector<uint32_t> Merge(const std::vector<uint32_t>& stored, const std::vector<uint32_t>& built) {
    std::vector<uint32_t> m = built;
    auto in = [](const std::vector<uint32_t>& v, uint32_t id) { return std::find(v.begin(), v.end(), id) != v.end(); };
    for (size_t k = 0; k < stored.size(); k++) {
        if (in(built, stored[k]) || in(m, stored[k])) continue;
        size_t at = 0;                                        // after the nearest earlier stored id already placed
        for (size_t j = k; j-- > 0;) {
            auto it = std::find(m.begin(), m.end(), stored[j]);
            if (it != m.end()) { at = size_t(it - m.begin()) + 1; break; }
        }
        m.insert(m.begin() + at, stored[k]);
    }
    return m;
}
inline bool Sync(Set& s, int area, const std::vector<uint32_t>& built, bool settling) {
    if (settling || area < 0 || area > 7 || !s.on[area]) return false;
    std::vector<uint32_t> m = Merge(s.ids[area], built);
    if (m == s.ids[area]) return false;
    s.ids[area].swap(m);
    return true;
}
// undo planted a deleted stick back: it has a new id, in the old one's place round the loop. true: s changed
inline bool Remap(Set& s, int area, uint32_t oldId, uint32_t newId) {
    if (area < 0 || area > 7 || !s.on[area] || !newId || oldId == newId) return false;
    bool got = false;
    for (auto& id : s.ids[area]) if (id == oldId) { id = newId; got = true; }
    return got;
}
// the game saved: ids it no longer holds go (none held now: kept, so undoing a CLEAR still finds them). true: changed
inline bool Prune(Set& s, int area, const std::vector<uint32_t>& now) {
    if (area < 0 || area > 7 || !s.on[area] || now.empty()) return false;
    auto& v = s.ids[area]; const size_t was = v.size();
    v.erase(std::remove_if(v.begin(), v.end(), [&](uint32_t id) { return std::find(now.begin(), now.end(), id) == now.end(); }), v.end());
    return v.size() != was;
}
// the loops file beside a save's radii file (<save>_curve_radii.txt -> <save>_loops.txt). Loops are per save only:
// never read from the legacy per-map file the radii may be seeded from (#10). "" when it is not a radii file.
inline std::string FileBeside(const std::string& radiiFile) {
    const std::string r = "_curve_radii.txt";
    if (radiiFile.size() < r.size() || radiiFile.compare(radiiFile.size() - r.size(), r.size(), r) != 0) return std::string();
    return radiiFile.substr(0, radiiFile.size() - r.size()) + "_loops.txt";
}
inline std::string Write(const Set& s) {
    std::string t;
    for (int a = 0; a < 8; a++) {
        if (!s.on[a]) continue;
        t += std::to_string(a);
        for (uint32_t id : s.ids[a]) t += " " + std::to_string(id);
        t += "\n";
    }
    return t;
}
inline Set Read(const std::string& text) {
    Set s; size_t pos = 0;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos); if (e == std::string::npos) e = text.size();
        const std::string l = text.substr(pos, e - pos); pos = e + 1;
        const char* c = l.c_str(); char* end = nullptr;
        const long a = strtol(c, &end, 10);
        if (end == c || a < 0 || a > 7) continue;
        s.on[a] = true; s.ids[a].clear();
        for (c = end;;) {
            const unsigned long id = strtoul(c, &end, 10);
            if (end == c) break;
            s.ids[a].push_back(uint32_t(id)); c = end;
        }
    }
    return s;
}

}  // namespace loop
