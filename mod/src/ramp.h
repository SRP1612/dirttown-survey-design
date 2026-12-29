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
// Ctrl+Shift+click on the map: FROM first, then TO; with both marked, a new FROM (the range starts again)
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

// ---- the change preview, marked versus applied, and the confirm-before-a-big-change gate (playtest 2026-12-14: a ramp
// raised one stick almost 13 m; and a marked ramp looked the same before and after the key)
constexpr double kConfirmMove = 3.0;                      // a stick moving more than this: the first apply only shows the plan
constexpr double kAppliedTol = 0.0101;                    // every stick this near the line (one game step, 0.02 m, is +-0.01): applied
constexpr double kShowMin = 0.005;                        // changes smaller than this are not labelled

struct Change { size_t index; double to, by; };           // a road stick (index in the road's order), its height on the ramp, the change
struct Preview {
    bool ok = false; const char* why = "";
    Plan plan;
    double markedGrade = 0;   // FROM to TO. The plan itself always runs in road order.
    std::vector<Change> moves;                            // the sticks the ramp would move (|by| >= kShowMin)
    double maxMove = 0;                                   // the biggest |by| over every stick between the ends
    size_t maxAt = 0;                                     // ... and where
    double maxErr = 0;                                    // the same, as the sticks are now (applied: <= kAppliedTol)
    bool applied = false;                                 // every stick between the ends is on the line already
    size_t between = 0;                                   // sticks between the ends
};
// what a ramp between road points i and j does, against the heights the points have now (Pt: .x .z .y)
template <class Pt> Preview Make2(const std::vector<Pt>& pts, size_t i, size_t j) {
    Preview v;
    v.plan = Make(pts, i, j);
    if (!v.plan.ok) { v.why = v.plan.why; return v; }
    v.markedGrade = i > j ? -v.plan.Grade() : v.plan.Grade();
    v.ok = true; v.between = v.plan.to.size();
    for (const auto& t : v.plan.to) {
        const double by = t.second - pts[t.first].y;
        if (std::fabs(by) >= kShowMin) v.moves.push_back({t.first, t.second, by});
        if (std::fabs(by) > v.maxMove) { v.maxMove = std::fabs(by); v.maxAt = t.first; }
    }
    v.maxErr = v.maxMove;
    v.applied = v.maxErr <= kAppliedTol;
    return v;
}
// the same for the whole road: its first stick to its last
template <class Pt> Preview MakeWhole(const std::vector<Pt>& pts) { return pts.size() < 3 ? Preview{} : Make2(pts, 0, pts.size() - 1); }

// The gate: a ramp that would move a stick more than kConfirmMove is only SHOWN the first time (armed); the same ramp
// asked again within `window` seconds is applied. Asked for another range, or a different plan, it arms again.
struct Gate {
    struct Point { uint32_t id; double x, z, y; };
    bool armed = false; int area = -1; uint32_t from = 0, to = 0; double until = 0;
    std::vector<Point> span;                              // ordered inputs including both ends, even for a whole road
};
inline bool Armed(const Gate& g, double now) { return g.armed && now <= g.until; }
template <class Pt> bool Same(const Gate& g, int area, uint32_t from, uint32_t to, const std::vector<Pt>& pts, const Preview& v) {
    if (!v.ok || g.area != area || g.from != from || g.to != to || v.plan.hi >= pts.size() ||
        g.span.size() != v.plan.hi - v.plan.lo + 1) return false;
    for (size_t i = 0; i < g.span.size(); ++i) {
        const auto& was = g.span[i];
        const auto& q = pts[v.plan.lo + i];
        if (q.id != was.id || q.x != was.x || q.z != was.z || q.y != was.y) return false;
    }
    return true;
}
// true: apply now. false: show the current plan and wait for a matching confirmation.
template <class Pt> bool Allow(Gate& g, int area, uint32_t from, uint32_t to, const std::vector<Pt>& pts,
                               const Preview& v, double now, double window = 20) {
    if (!v.ok || v.plan.hi >= pts.size()) { g = {}; return false; }
    if (v.maxMove <= kConfirmMove || (Armed(g, now) && Same(g, area, from, to, pts, v))) { g = {}; return true; }
    g.armed = true; g.area = area; g.from = from; g.to = to; g.until = now + window;
    g.span.clear();
    g.span.reserve(v.plan.hi - v.plan.lo + 1);
    for (size_t i = v.plan.lo; i <= v.plan.hi; ++i) {
        const auto& q = pts[i];
        g.span.push_back({q.id, q.x, q.z, q.y});
    }
    return false;
}

} // namespace ramp
