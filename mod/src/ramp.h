// ramp.h - "ramp the road" (Numpad /) over part of a road: the map marks a FROM and a TO stick on one road colour,
// and the ramp then grades only the sticks between them (in the road's order), linearly by distance along the road
// (chainage) from the FROM height to the TO height. The two marked sticks keep their heights; every other stick of
// the road is left alone. With no range marked, the whole road ramps from its first stick to its last (as before).
// Header only, no game: the mod snaps each height to the game's 0.02 m steps when it writes it (SetHeights).
//
//     ramp::Mark m;                       // kept by the map window (MapState::ramp)
//     ramp::Put(m, area, id, false);      // FROM (another colour starts again)
//     ramp::Put(m, area, id, true);       // TO
//     ramp::Plan p = ramp::Make(road.pts, i, j);   // i, j: indices in the road's order, either way round
//     for (auto& t : p.to) ... set road.pts[t.first] to t.second
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace ramp {

// the marked range: a colour and two of its sticks, by the game's stick id (0: not marked). Ids, not indices: the
// game's list shifts when a stick is added or pulled.
struct Mark {
    int area = -1;
    uint32_t from = 0, to = 0;
};
inline void Clear(Mark& m) { m = Mark(); }
inline bool Any(const Mark& m) { return m.area >= 0 && (m.from || m.to); }
inline bool Full(const Mark& m) { return m.area >= 0 && m.from && m.to; }

// mark a stick as FROM (to = false) or TO. A stick of another colour starts a new range on that colour. Marking the
// stick already at the other end moves that end here (so FROM and TO are never the same stick).
inline void Put(Mark& m, int area, uint32_t id, bool to) {
    if (area < 0 || !id) return;
    if (m.area != area) { Clear(m); m.area = area; }
    if (to) { m.to = id; if (m.from == id) m.from = 0; }
    else { m.from = id; if (m.to == id) m.to = 0; }
}
// Ctrl+click on the map: FROM first, then TO; with both marked, a new FROM (the range starts again)
inline void Click(Mark& m, int area, uint32_t id) {
    if (area < 0 || !id) return;
    if (m.area != area || !m.from || (m.from && m.to)) { Clear(m); Put(m, area, id, false); return; }
    if (m.from == id) return;                             // the same stick again: nothing
    Put(m, area, id, true);
}
// the selection went to another colour: the range is dropped. True when it was.
inline bool Follow(Mark& m, int selArea) {
    if (m.area < 0 || selArea < 0 || selArea == m.area) return false;
    Clear(m);
    return true;
}
// a marked stick no longer there (pulled, or another load): that end is dropped; the colour too when both are
// gone. has(id) says whether the colour still has that stick. True when something was dropped.
template <class Has> bool Prune(Mark& m, Has&& has) {
    bool dropped = false;
    if (m.from && !has(m.from)) { m.from = 0; dropped = true; }
    if (m.to && !has(m.to)) { m.to = 0; dropped = true; }
    if (!m.from && !m.to) m.area = -1;
    return dropped;
}

// the index of the stick with this id in a list of points (anything with .id), -1 if none
template <class Pt> long Find(const std::vector<Pt>& pts, uint32_t id) {
    if (!id) return -1;
    for (size_t i = 0; i < pts.size(); i++) if (pts[i].id == id) return long(i);
    return -1;
}

// a height on the game's grid: base + a whole number of steps (the game's sticks: base + steps x 0.02 m)
inline double Snap(double y, double base, double step = 0.02) { return base + std::round((y - base) / step) * step; }

// what a ramp does to a road
struct Plan {
    bool ok = false;
    const char* why = "";                                 // when not ok: why, in a few words
    size_t lo = 0, hi = 0;                                // the two ends, in the road's order (lo < hi)
    double y0 = 0, y1 = 0;                                // their heights (kept)
    double len = 0;                                       // the distance along the road from lo to hi (m)
    std::vector<std::pair<size_t, double>> to;            // the sticks strictly between: index, new height (unsnapped)
    double Grade() const { return len > 0 ? (y1 - y0) / len : 0; }   // rise over run (0.02 = 2 %)
};

// the sticks between road points i and j (either order; the ends keep their heights) on an even slope by chainage:
// y = y(lo) + (y(hi) - y(lo)) x (distance along the road from lo) / (distance from lo to hi). Pt: anything with
// .x, .z (plan) and .y (height); pts in the road's order.
template <class Pt> Plan Make(const std::vector<Pt>& pts, size_t i, size_t j) {
    Plan p;
    if (i >= pts.size() || j >= pts.size()) { p.why = "a marked stick is not on this road"; return p; }
    if (i == j) { p.why = "from and to are the same stick"; return p; }
    p.lo = i < j ? i : j; p.hi = i < j ? j : i;
    p.y0 = pts[p.lo].y; p.y1 = pts[p.hi].y;
    if (p.hi - p.lo < 2) { p.why = "no sticks between from and to"; return p; }
    std::vector<double> run(p.hi - p.lo + 1, 0.0);        // chainage from lo
    for (size_t k = p.lo + 1; k <= p.hi; k++)
        run[k - p.lo] = run[k - p.lo - 1] + std::hypot(pts[k].x - pts[k - 1].x, pts[k].z - pts[k - 1].z);
    p.len = run.back();
    if (!(p.len >= 0.01)) { p.why = "the sticks are on top of each other"; return p; }
    for (size_t k = p.lo + 1; k < p.hi; k++) p.to.push_back({k, p.y0 + (p.y1 - p.y0) * run[k - p.lo] / p.len});
    p.ok = true;
    return p;
}

} // namespace ramp
