// design_tools.h - drawing a new road or pad on the map: which colour is free, the road and pad builders, the automatic
// snaps (and why one is refused), the live readout of the next point and its locks. Pure logic, no game, no ImGui:
// the map (mapview.h) feeds it the design as it is and reports what to plant (MapEvent::PlantMany); survey_design.cpp
// plants it in one undo group. Tests: design_tools_test.cpp.
//
// Coordinates are the game's: x east, z south (north = -z), y up. A bearing is a compass angle: 0 = north (-z),
// 90 = east (+x). Grade is percent along the segment (rise / run * 100). cutFill = ground - design, so a positive
// number is CUT (the ground is above the design), a negative one is FILL, as the map's readout says it.
//
// The rules that come from the game (gap.h: sticks at least 0.5 m apart, 8 colours, 256 sticks a colour) are checked
// here before anything is planted, so the preview can say why a point is refused. The rest (the join angles) are this
// tool's own conservative rules and are named by constants below.
#pragma once
#include "readout.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>
#include "stakeout.h"
#include "gap.h"
#include "align.h"
#include "independent.h"
#include "slot_mask.h"

namespace dtools {

constexpr int kMaxSticks = 256;                         // sticks a colour holds
constexpr double kMinJoinDeg = 15;                      // a join across another road must meet it at least this steeply
constexpr double kTangentDeg = 5;                       // ... or run on (within this) from the end of a road
constexpr double kPi = 3.14159265358979323846;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

struct PlantPoint { double x = 0, z = 0, y = 0; };       // one stick to plant (game metres)
inline bool NativePointInRange(double x, double z, double y) {
    return std::abs(x) < 1e5 && std::abs(z) < 1e5 && std::abs(y) < 1e4;
}
// Dirt Town accepts new Grade Sticks on its 2 cm grid, as a float. Existing
// sticks can have a different base. S&D points retain their full precision.
inline float NativeMark(double y) { return float(std::round(y / 0.02) * 0.02); }
using GroundFn = std::function<bool(double x, double z, double* y)>;

inline double Deg(double rad) { return rad * 180.0 / kPi; }
inline double Rad(double deg) { return deg * kPi / 180.0; }
inline double Bearing(double dx, double dz) {            // compass degrees 0..360, 0 = north = -z
    double b = Deg(std::atan2(dx, -dz));
    return b < 0 ? b + 360 : b;
}
inline void Dir(double bearingDeg, double* dx, double* dz) { *dx = std::sin(Rad(bearingDeg)); *dz = -std::cos(Rad(bearingDeg)); }
// the sharper of the two angles between two lines (0 = parallel, 90 = across)
inline double LineAngle(double ax, double az, double bx, double bz) {
    const double la = std::hypot(ax, az), lb = std::hypot(bx, bz);
    if (la < 1e-12 || lb < 1e-12) return kNaN;
    const double c = std::clamp(std::fabs(ax * bx + az * bz) / (la * lb), 0.0, 1.0);
    return Deg(std::acos(c));
}

// ------------------------------------------------------------------ the colour

inline std::string ColourList(const stake::Design& d) {
    std::string out; bool first = true;
    for (int a = 0; a < 8; a++) {
        bool used = false;
        for (auto& f : d.f) if (f.area == a && !f.pts.empty()) used = true;
        if (used) { if (!first) out += ", "; out += stake::kStickCol[a]; first = false; }
    }
    return out;
}
inline int SticksIn(const stake::Design& d, int area) {
    int n = 0;
    for (auto& f : d.f) if (f.area == area) n += int(f.pts.size());
    return n;
}
// 1 = a road, 0 = a pad, -1 = the colour is empty
inline int ModeOf(const stake::Design& d, int area) {
    for (auto& f : d.f) if (f.area == area && !f.pts.empty()) return f.pad ? 0 : 1;
    return -1;
}
// Independent projects allocate their own display slots. Only game colours
// consult native locks, capacity and names.
inline int FirstFreeColour(const stake::Design& d, int wanted = -1, unsigned locked = 0, std::string* why = nullptr, bool independent = false) {
    auto say = [&](const std::string& s) { if (why) *why = s; };
    if (independent) {
        if (wanted < 0) return independent::FirstFreeSlot(d);
        for (const auto& f : d.f) if (f.area == wanted) {
            say(f.Code() + " is in use. Choose a free slot or continue an open road.");
            return -1;
        }
        return wanted;
    }
    if (wanted >= 0) {
        if (wanted > 7) { say("There is no such colour."); return -1; }
        if (SticksIn(d, wanted) > 0) { say(std::string(stake::kStickCol[wanted]) + " already has sticks: pick an empty colour, or draw into it by continuing its road."); return -1; }
        if ((locked >> wanted) & 1) { say(std::string(stake::kStickCol[wanted]) + " is locked."); return -1; }
        return wanted;
    }
    bool anyEmpty = false;
    for (int a = 0; a < 8; a++) {
        if (SticksIn(d, a) > 0) continue;
        anyEmpty = true;
        if ((locked >> a) & 1) continue;
        return a;
    }
    if (anyEmpty) say("Every empty colour is locked: unlock one to draw into it.");
    else say("All 8 colours are in use (" + ColourList(d) + "). Clear one, or continue an existing road or pad instead.");
    return -1;
}
// which colour a new road or pad goes in: wanted -1 = the next free one; wanted 0..7 an empty one (a new feature),
// or - for a ROAD only - the colour of an existing road, which the new points then continue from its last stick.
struct Target { int area = -1; bool extend = false; };
inline Target ResolveColour(const stake::Design& d, int wanted, bool road, unsigned locked, std::string* why, bool independent = false) {
    Target t;
    if (independent) {
        if (road && wanted >= 0) {
            for (const auto& f : d.f) if (f.area == wanted && !f.pad && !f.closed)
                return {wanted, true};
        }
        return {FirstFreeColour(d, wanted, locked, why, true), false};
    }
    if (wanted >= 0 && wanted <= 7 && SticksIn(d, wanted) > 0) {
        const int m = ModeOf(d, wanted);
        if (!road) { if (why) *why = std::string(stake::kStickCol[wanted]) + " already has sticks: pick an empty colour for a pad."; return t; }
        if (m != 1) { if (why) *why = std::string(stake::kStickCol[wanted]) + " is a pad: roads continue only a road."; return t; }
        for (auto& f : d.f) if (f.area == wanted && !f.pad && f.closed) {   // a loop (loop.h) has no end to continue from
            if (why) *why = std::string(stake::kStickCol[wanted]) + " is a loop road: it has no end to continue. Pick an empty colour, or press the loop key twice to make it an ordinary road.";
            return t;
        }
        if ((locked >> wanted) & 1) { if (why) *why = std::string(stake::kStickCol[wanted]) + " is locked."; return t; }
        if (SticksIn(d, wanted) >= kMaxSticks) { if (why) *why = std::string(stake::kStickCol[wanted]) + " is full (256 sticks)."; return t; }
        t.area = wanted; t.extend = true;
        return t;
    }
    t.area = FirstFreeColour(d, wanted, locked, why);
    return t;
}
// Keep the click sequence for editing and planting. The native game links the
// float positions spatially, including the existing road when extending it.
struct RoadPreview {
    std::vector<stake::P> points;
    std::vector<size_t> order, position;
    bool relinked = false;

    bool Linked(size_t a, size_t b) const {
        return a < position.size() && b < position.size() &&
               (position[a] + 1 == position[b] || position[b] + 1 == position[a]);
    }

    void Update(const stake::Design& design, Target target, const std::vector<PlantPoint>& draft,
                const PlantPoint* cursor = nullptr) {
        const stake::Feature* base = nullptr;
        if (target.extend) for (const auto& f : design.f)
            if (f.area == target.area && !f.pad) { base = &f; break; }
        const size_t count = (base ? base->pts.size() : 0) + draft.size() + (cursor ? 1 : 0);
        bool changed = points.size() != count;
        points.resize(count);
        size_t index = 0;
        auto add = [&](const auto& q) {
            auto& p = points[index++];
            if (p.x != float(q.x) || p.z != float(q.z)) changed = true;
            p.x = float(q.x); p.z = float(q.z); p.y = q.y;
        };
        if (base) for (const auto& p : base->pts) add(p);
        for (const auto& p : draft) add(p);
        if (cursor) add(*cursor);
        if (!changed) return;
        order = stake::GameRoadOrder(points);
        position.resize(count);
        for (size_t i = 0; i < count; ++i) position[order[i]] = i;
        relinked = false;
        for (size_t i = 1; i < count; ++i)
            if (!Linked(i-1, i)) { relinked = true; break; }
    }

    double Length() const {
        double length = 0;
        for (size_t i = 1; i < order.size(); ++i) {
            const auto &a = points[order[i-1]], &b = points[order[i]];
            length += std::hypot(a.x - b.x, a.z - b.z);
        }
        return length;
    }
};

// S&D extends an open chain by plan distance. Preserve its direction and append on ties.
inline bool NearerStart(const stake::Feature& f, double x, double z) {
    auto distance = [&](const auto& q) { return std::hypot(x-q.x,z-q.z); };
    return !f.pad && !f.closed && f.pts.size() >= 2 && distance(f.pts.front()) < distance(f.pts.back());
}
inline bool RoadEnd(const stake::Design& d, int area, PlantPoint* p, const PlantPoint* nearPoint = nullptr) {
    for (const auto& f : d.f) if (f.area == area && !f.pad && !f.pts.empty()) {
        const auto& q = nearPoint && NearerStart(f,nearPoint->x,nearPoint->z) ? f.pts.front() : f.pts.back();
        *p = {q.x,q.z,q.y};
        return true;
    }
    return false;
}

// "New Green pad (4)", "New Red road (5)", "Extend Red road (3)"
inline std::string PlantLabel(int area, bool road, size_t n, bool extend = false, bool independent = false) {
    char b[96];
    if (independent) {
        snprintf(b, sizeof b, "%s S&D %s (%zu)", extend ? "Extend" : "New", road ? "road" : "pad", n);
        return b;
    }
    snprintf(b, sizeof b, "%s %s %s (%zu)", extend ? "Extend" : "New", stake::kStickCol[area & 7], road ? "road" : "pad", n);
    return b;
}

// ------------------------------------------------------------------ the next point: readout and locks

struct Locks {
    bool length = false, grade = false, elev = false, bearing = false;
    double lengthM = 0, gradePct = 0, elevM = 0, bearingDeg = 0;
    bool Any() const { return length || grade || elev || bearing; }
};
struct Placement {
    double x = 0, z = 0, y = 0;                          // where the point goes (locks applied)
    bool haveFrom = false;
    double length = 0, grade = 0, bearing = 0;           // from the previous point: m, %, compass degrees
    bool haveGround = false; double ground = 0, cutFill = 0;   // ground - design: > 0 cut, < 0 fill
    bool moved = false;                                  // a lock moved the point off the target it was given
};
// The point the cursor / snap target (tx, tz, ty) becomes after the locks. Order: bearing, then length (a locked
// bearing alone keeps the cursor's distance along that line, a locked length alone keeps the cursor's direction),
// then height (a locked elevation wins over a locked grade). With no previous point only elevation can be locked.
inline Placement Place(const PlantPoint* from, double tx, double tz, double ty, const Locks& lk, const GroundFn& ground = nullptr) {
    Placement p; p.x = tx; p.z = tz; p.y = ty; p.haveFrom = from != nullptr;
    if (from) {
        double dx = tx - from->x, dz = tz - from->z;
        double len = std::hypot(dx, dz);
        double ux = len > 1e-9 ? dx / len : 0, uz = len > 1e-9 ? dz / len : -1;
        if (lk.bearing) { Dir(lk.bearingDeg, &ux, &uz); len = lk.length ? lk.lengthM : std::max(0.0, dx * ux + dz * uz); }
        else if (lk.length) len = lk.lengthM;
        if (lk.bearing || lk.length) {
            p.x = from->x + ux * len; p.z = from->z + uz * len;
            p.moved = std::hypot(p.x - tx, p.z - tz) > 1e-6;
        }
        p.length = len;
        if (lk.elev) p.y = lk.elevM;
        else if (lk.grade) p.y = from->y + lk.gradePct / 100.0 * len;
        p.grade = len > 1e-9 ? (p.y - from->y) / len * 100.0 : 0;
        p.bearing = Bearing(p.x - from->x, p.z - from->z);
        if (len < 1e-9) p.bearing = lk.bearing ? lk.bearingDeg : 0;
    } else if (lk.elev) p.y = lk.elevM;
    if (!std::isfinite(p.y) && ground) { double g; if (ground(p.x, p.z, &g)) p.y = g; }
    double g = 0;
    if (ground && ground(p.x, p.z, &g) && std::isfinite(g)) { p.haveGround = true; p.ground = g; p.cutFill = g - p.y; }
    return p;
}

// Keep the unrounded draft for snapping, lock geometry and pad construction.
// Both ends of a new leg will be rounded, unless it extends a live stick.
inline Placement NativeReadout(Placement p, const PlantPoint* from, bool fromDraft) {
    p.y = NativeMark(p.y);
    if (p.haveGround) p.cutFill = p.ground - p.y;
    if (from && p.length > 1e-9) {
        const double start = fromDraft ? NativeMark(from->y) : from->y;
        p.grade = (p.y - start) / p.length * 100.0;
    }
    return p;
}

// ------------------------------------------------------------------ spacing, capacity

// why (x, z) cannot take a stick: too near an existing stick or one of the points already drawn, or the colour is full.
// Empty string = fine.
// S&D keeps only the same-feature duplicate tolerance used by project validation.
constexpr double kPointTolerance = 1e-5;
inline std::vector<gap::Pt> SpacingPoints(const stake::Design& d, int area, bool independent) {
    std::vector<gap::Pt> others;
    for (auto& f : d.f) if (!independent || f.area == area)
        for (auto& q : f.pts) others.push_back({q.x, q.z});
    return others;
}

inline std::string SpacingWhy(const std::vector<gap::Pt>& others, const std::vector<PlantPoint>& draft, double minGap, double x, double z) {
    double d = 0; char b[160];
    const int i = gap::TooClose(others, minGap, x, z, &d);
    if (i >= 0 && minGap == kPointTolerance) return "This group already has a point here.";
    if (i >= 0) { snprintf(b, sizeof b, "%.2f %s from an existing stick: the game needs %.2f %s between sticks.", readout::Length(d), readout::Unit(), readout::Length(minGap), readout::Unit()); return b; }
    for (auto& q : draft) {
        const double dd = std::hypot(q.x - x, q.z - z);
        if (dd < minGap && minGap == kPointTolerance) return "You already placed a point here.";
        if (dd < minGap) { snprintf(b, sizeof b, "%.2f %s from a point you already placed: sticks need %.2f %s between them.", readout::Length(dd), readout::Unit(), readout::Length(minGap), readout::Unit()); return b; }
    }
    return "";
}
inline std::string CapacityWhy(size_t existing, size_t drafted, size_t adding = 1) {
    if (existing + drafted + adding > size_t(kMaxSticks)) {
        char b[96]; snprintf(b, sizeof b, "A colour holds 256 sticks at most (%zu already).", existing + drafted);
        return b;
    }
    return "";
}

// ------------------------------------------------------------------ the road builder

struct Built { bool ok = false; std::vector<PlantPoint> pts; std::string why; double area = 0; std::string note; };

// can the next road point (x, z) go in? why empty when so
inline std::string RoadPointWhy(const std::vector<gap::Pt>& others, const std::vector<PlantPoint>& draft, size_t existing,
                                double minGap, double x, double z) {
    std::string w = CapacityWhy(existing, draft.size());
    return w.empty() ? SpacingWhy(others, draft, minGap, x, z) : w;
}
// the finished road: at least two sticks, all apart by the gap, within capacity
inline Built BuildRoad(const std::vector<PlantPoint>& pts, size_t existing, double minGap, const std::vector<gap::Pt>& others = {}, bool independent = false) {
    if (independent) minGap = kPointTolerance;
    Built r; r.pts = pts;
    if (existing == 0 && pts.size() < 2) { r.why = "A road needs at least 2 points."; return r; }
    if (pts.empty()) { r.why = "Nothing to plant."; return r; }
    if (!independent && !CapacityWhy(existing, pts.size(), 0).empty()) { r.why = CapacityWhy(existing, pts.size(), 0); return r; }
    for (size_t i = 0; i < pts.size(); i++) {
        if (!std::isfinite(pts[i].x) || !std::isfinite(pts[i].z) || !std::isfinite(pts[i].y)) { r.why = "A point has no height."; return r; }
        std::vector<PlantPoint> before(pts.begin(), pts.begin() + std::ptrdiff_t(i));
        const std::string w = SpacingWhy(others, before, minGap, pts[i].x, pts[i].z);
        if (!w.empty()) { char b[200]; snprintf(b, sizeof b, "Point %zu: %s", i + 1, w.c_str()); r.why = b; return r; }
    }
    r.ok = true;
    return r;
}
// the nearest road segment of a polyline to (x, z): its index, the foot, the height there
struct OnLine { int seg = -1; double x = 0, z = 0, y = 0, dist = 1e300, t = 0; };
inline OnLine NearestOnLine(const std::vector<PlantPoint>& line, double x, double z) {
    OnLine r;
    for (size_t i = 0; i + 1 < line.size(); i++) {
        const PlantPoint &a = line[i], &b = line[i + 1];
        const double vx = b.x - a.x, vz = b.z - a.z, L = vx * vx + vz * vz;
        const double t = L > 0 ? std::clamp(((x - a.x) * vx + (z - a.z) * vz) / L, 0.0, 1.0) : 0;
        const double px = a.x + vx * t, pz = a.z + vz * t, d = std::hypot(x - px, z - pz);
        if (d < r.dist) { r = {int(i), px, pz, a.y + (b.y - a.y) * t, d, t}; }
    }
    return r;
}
// Road geometry for segment picking, including the closing leg of a loop.
inline std::vector<PlantPoint> RoadLine(const stake::Feature& f) {
    std::vector<PlantPoint> line;
    for (const auto& q : f.pts) line.push_back({q.x, q.z, q.y});
    if (!f.pad && f.closed && line.size() >= 3) line.push_back(line.front());
    return line;
}

// a point inserted on the segment of the line nearest (x, z): the line gets it after point `seg`; returns the new
// index, -1 (with *why) when it would sit too close to a neighbour or the line is too short
inline int InsertOnLine(std::vector<PlantPoint>* line, double x, double z, double minGap, std::string* why = nullptr, size_t existing = 0, bool independent = false) {
    if (independent) minGap = kPointTolerance;
    if (line->size() < 2) { if (why) *why = "Nothing to insert into yet."; return -1; }
    const OnLine o = NearestOnLine(*line, x, z);
    if (o.seg < 0) { if (why) *why = "Nothing to insert into."; return -1; }
    const std::string cap = independent ? std::string() : CapacityWhy(existing, line->size());
    if (!cap.empty()) { if (why) *why = cap; return -1; }
    for (auto& q : *line) if (std::hypot(q.x - o.x, q.z - o.z) < minGap) {
        if (why) *why = independent ? "There is already a point here." : "That is within the gap of a stick on the road: pick a spot further along the segment.";
        return -1;
    }
    line->insert(line->begin() + o.seg + 1, PlantPoint{o.x, o.z, o.y});
    return o.seg + 1;
}
inline void Reverse(std::vector<PlantPoint>* pts) { std::reverse(pts->begin(), pts->end()); }
// match a point's height to a target (a snap's, another design's)
inline void MatchElevation(std::vector<PlantPoint>* pts, size_t i, double y) { if (i < pts->size()) (*pts)[i].y = y; }
// one even grade from the first height to the last, by distance along the line
inline void EvenGrade(std::vector<PlantPoint>* pts) {
    if (pts->size() < 3) return;
    double total = 0; std::vector<double> at(pts->size(), 0);
    for (size_t i = 1; i < pts->size(); i++) { total += std::hypot((*pts)[i].x - (*pts)[i - 1].x, (*pts)[i].z - (*pts)[i - 1].z); at[i] = total; }
    if (total < 1e-9) return;
    const double y0 = pts->front().y, y1 = pts->back().y;
    for (size_t i = 1; i + 1 < pts->size(); i++) (*pts)[i].y = y0 + (y1 - y0) * at[i] / total;
}
// the line moved sideways by `off` m (left of the direction of travel when positive), corners mitred (bevelled when the
// miter would be long), heights kept; points that land within the gap of the one before are dropped
inline Built ParallelOffset(const std::vector<PlantPoint>& line, double off, double minGap, bool closed = false) {
    Built r;
    if (line.size() < 2) { r.why = "Pick a road with at least 2 sticks to offset."; return r; }
    if (!(std::fabs(off) >= minGap)) { r.why = "The offset must be at least the stick gap."; return r; }
    const size_t n = line.size();
    std::vector<double> nx(closed ? n : n - 1), nz(closed ? n : n - 1);                 // left normals of the segments
    for (size_t i = 0; i < nx.size(); i++) {
        const size_t j = (i + 1) % n;
        const double dx = line[j].x - line[i].x, dz = line[j].z - line[i].z, l = std::hypot(dx, dz);
        if (l < 1e-9) { nx[i] = nz[i] = 0; continue; }
        nx[i] = dz / l; nz[i] = -dx / l;
    }
    std::vector<PlantPoint> out;
    for (size_t i = 0; i < n; i++) {
        double ax, az;
        if (!closed && i == 0) { ax = nx[0]; az = nz[0]; }
        else if (!closed && i + 1 == n) { ax = nx[n - 2]; az = nz[n - 2]; }
        else {
            const size_t prev = (i + n - 1) % n;
            const double sx = nx[prev] + nx[i], sz = nz[prev] + nz[i], k = 1 + (nx[prev] * nx[i] + nz[prev] * nz[i]);
            if (k > 0.35) { ax = sx / k; az = sz / k; }            // miter, at most about 1.7 x the offset
            else { const double l = std::hypot(sx, sz); if (l < 1e-9) { ax = nx[i]; az = nz[i]; } else { ax = sx / l; az = sz / l; } }
        }
        PlantPoint q{line[i].x + ax * off, line[i].z + az * off, line[i].y};
        if (!out.empty() && std::hypot(q.x - out.back().x, q.z - out.back().z) < minGap) continue;
        out.push_back(q);
    }
    if (closed && out.size() > 1 && std::hypot(out.front().x - out.back().x, out.front().z - out.back().z) < minGap) out.pop_back();
    if (out.size() < (closed ? 3u : 2u)) {
        r.why = closed ? "The offset loop collapses to too few sticks (a loop needs 3; the road bends too tightly for that offset)."
                       : "The offset road collapses to under 2 sticks (the road bends too tightly for that offset).";
        return r;
    }
    r.ok = true; r.pts = out;
    return r;
}

// ------------------------------------------------------------------ the pad builder

enum class PadMode { Level, Slope, Offset };
struct PadElev {
    PadMode mode = PadMode::Level;
    double y0 = 0;                                       // Level: every corner; Slope: the height at (ox, oz)
    double ox = 0, oz = 0;                               // Slope: the reference point (the first corner)
    double gradePct = 0, dirDeg = 0;                     // Slope: rises along this compass bearing at this grade
    double offset = 0;                                   // Offset: metres above (+) the design under each corner
    GroundFn designAt;                                   // Offset: the existing design's height at (x, z)
};
inline const char* PadModeName(PadMode m) { return m == PadMode::Level ? "level" : m == PadMode::Slope ? "sloped" : "offset"; }

// the corners of a rectangle from two opposite corners; the sides run along compass bearing angleDeg (0: north-south and
// east-west). Order goes round the outline.
inline std::vector<PlantPoint> PadRect(const PlantPoint& a, const PlantPoint& b, double angleDeg = 0) {
    double ux, uz; Dir(angleDeg, &ux, &uz);               // along
    const double vx = -uz, vz = ux;                       // across (90 degrees clockwise on the map)
    const double dx = b.x - a.x, dz = b.z - a.z;
    const double du = dx * ux + dz * uz, dv = dx * vx + dz * vz;
    return {PlantPoint{a.x, a.z, 0}, PlantPoint{a.x + ux * du, a.z + uz * du, 0}, PlantPoint{b.x, b.z, 0}, PlantPoint{a.x + vx * dv, a.z + vz * dv, 0}};
}
inline double PolyArea(const std::vector<PlantPoint>& p) {
    double s = 0;
    for (size_t i = 0; i < p.size(); i++) { const PlantPoint &a = p[i], &b = p[(i + 1) % p.size()]; s += a.x * b.z - b.x * a.z; }
    return std::fabs(s) * 0.5;
}
inline bool SegCross(const PlantPoint& a, const PlantPoint& b, const PlantPoint& c, const PlantPoint& d) {
    auto o = [](const PlantPoint& p, const PlantPoint& q, const PlantPoint& r) { return (q.x - p.x) * (r.z - p.z) - (q.z - p.z) * (r.x - p.x); };
    const double d1 = o(a, b, c), d2 = o(a, b, d), d3 = o(c, d, a), d4 = o(c, d, b);
    return ((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0)) && d1 != 0 && d2 != 0 && d3 != 0 && d4 != 0;
}
inline bool SelfCrossing(const std::vector<PlantPoint>& p) {
    const size_t n = p.size();
    for (size_t i = 0; i < n; i++) for (size_t j = i + 2; j < n; j++) {
        if (i == 0 && j == n - 1) continue;
        if (SegCross(p[i], p[(i + 1) % n], p[j], p[(j + 1) % n])) return true;
    }
    return false;
}
inline bool IsConvex(const std::vector<PlantPoint>& p) {
    const size_t n = p.size(); int sign = 0;
    for (size_t i = 0; i < n; i++) {
        const PlantPoint &a = p[i], &b = p[(i + 1) % n], &c = p[(i + 2) % n];
        const double cr = (b.x - a.x) * (c.z - b.z) - (b.z - a.z) * (c.x - b.x);
        if (std::fabs(cr) < 1e-9) continue;
        const int s = cr > 0 ? 1 : -1;
        if (sign && s != sign) return false;
        sign = s;
    }
    return true;
}
inline double PadHeightAt(const PadElev& e, double x, double z, bool* ok) {
    *ok = true;
    if (e.mode == PadMode::Level) return e.y0;
    if (e.mode == PadMode::Slope) { double ux, uz; Dir(e.dirDeg, &ux, &uz); return e.y0 + e.gradePct / 100.0 * ((x - e.ox) * ux + (z - e.oz) * uz); }
    double y = 0;
    if (!e.designAt || !e.designAt(x, z, &y) || !std::isfinite(y)) { *ok = false; return 0; }
    return y + e.offset;
}
// the sticks of a pad from its boundary points (2-click rectangles come through PadRect first): heights set by the
// elevation mode; refused when under 3 points, a side crosses another, two points are within the gap, a point is within
// the gap of an existing stick, there is no design under a corner (offset mode), or the colour would be over 256.
inline Built BuildPad(std::vector<PlantPoint> pts, const PadElev& e, double minGap, const std::vector<gap::Pt>& others = {}, bool independent = false) {
    if (independent) minGap = kPointTolerance;
    Built r;
    if (pts.size() < 3) { r.why = "A pad needs at least 3 corners."; return r; }
    if (!independent && !CapacityWhy(0, pts.size(), 0).empty()) { r.why = CapacityWhy(0, pts.size(), 0); return r; }
    for (size_t i = 0; i < pts.size(); i++) {
        bool ok = true;
        pts[i].y = PadHeightAt(e, pts[i].x, pts[i].z, &ok);
        if (!ok) { char b[120]; snprintf(b, sizeof b, "No existing design under corner %zu to offset from.", i + 1); r.why = b; return r; }
        if (!std::isfinite(pts[i].x) || !std::isfinite(pts[i].z) || !std::isfinite(pts[i].y)) { r.why = "A corner has no height."; return r; }
        std::vector<PlantPoint> before(pts.begin(), pts.begin() + std::ptrdiff_t(i));
        const std::string w = SpacingWhy(others, before, minGap, pts[i].x, pts[i].z);
        if (!w.empty()) { char b[220]; snprintf(b, sizeof b, "Corner %zu: %s", i + 1, w.c_str()); r.why = b; return r; }
    }
    if (SelfCrossing(pts)) { r.why = "The pad's sides cross each other: redraw the boundary without a twist."; return r; }
    r.area = PolyArea(pts);
    if (r.area < 1e-6) { r.why = "The corners are in a line: the pad has no area."; return r; }
    if (!IsConvex(pts)) r.note = independent ? "This preview fills dents in the pad boundary." : "The game shapes a pad from the convex hull of its sticks: the dents in this outline will be filled.";
    r.ok = true; r.pts = std::move(pts);
    return r;
}

// ------------------------------------------------------------------ automatic snapping

enum class SnapKind { Free, Endpoint, Stick, Midpoint, Centreline, Edge, Ring, Perpendicular, Parallel, Grid };
inline const char* KindName(SnapKind k) {
    switch (k) {
    case SnapKind::Free: return "Free";
    case SnapKind::Endpoint: return "Endpoint";
    case SnapKind::Stick: return "Stick";
    case SnapKind::Midpoint: return "Midpoint";
    case SnapKind::Centreline: return "Centreline";
    case SnapKind::Edge: return "Road edge";
    case SnapKind::Ring: return "Curve ring";
    case SnapKind::Perpendicular: return "Perpendicular";
    case SnapKind::Parallel: return "Parallel";
    case SnapKind::Grid: return "Grid";
    }
    return "";
}
// a connection onto another feature (these obey the join rules); the rest are plain aids
inline bool IsTie(SnapKind k) { return k == SnapKind::Endpoint || k == SnapKind::Stick || k == SnapKind::Centreline || k == SnapKind::Edge || k == SnapKind::Ring; }

struct SnapCandidate {
    SnapKind kind = SnapKind::Free;
    double x = 0, z = 0, y = kNaN;                       // the target (y: the target's own height, else the ground)
    double dist = 0;                                     // from the cursor, m
    double score = 0;                                    // dist + the kind's weight: lower ranks first
    double angleDeg = kNaN;                              // the angle the new segment meets the target's line at (0..90); NaN: none
    double gradePct = kNaN;                              // grade of the new segment to the target (NaN: no previous point)
    bool valid = true; std::string why;                  // why not, when it is not
    bool nudged = false;                                 // the target was pushed off a stick to keep the gap
    int area = -1;                                       // the colour of the feature it sits on (-1: none)
    std::string label;                                   // "Red road, stick 3"
};
// Does the point still sit on the snap it was given once the locks (length / bearing / height) have been applied? A tie that
// the locks pulled off its target (or, for a tie onto a feature, to another height) claims no join: the caller drops the snap.
inline bool SnapHolds(const SnapCandidate& s, const Placement& p) {
    if (s.kind == SnapKind::Free) return true;
    if (std::hypot(p.x - s.x, p.z - s.z) > 1e-3) return false;
    if ((IsTie(s.kind) || s.kind == SnapKind::Midpoint) && std::isfinite(s.y) && std::isfinite(p.y) && std::fabs(p.y - s.y) > 0.01) return false;
    return true;
}
struct SnapCtx {
    const stake::Design* design = nullptr;
    const std::vector<align::Alignment>* aligns = nullptr;
    double roadHalf = 4;                                 // the road's half width: the "road edge" lines
    int colour = -1;                                     // the colour being drawn (a tie into it is refused)
    bool road = true;                                    // drawing a road (the join angle rules) rather than a pad
    bool haveFrom = false; PlantPoint from;              // the previous point of the draft
    const std::vector<PlantPoint>* draft = nullptr;      // the points drawn so far (their own spacing)
    size_t existing = 0;                                 // sticks the colour already has (capacity)
    double grid = 0;                                     // grid cell, m (0: no grid snap)
    double reach = 3;                                    // snap within this many metres of the cursor
    double parallelRange = 60;                           // parallel aids from roads within this of the previous point
    double minGap = gap::kDefault;
    double maxGradePct = 0;                              // 0: no limit
    bool enabled = true;                                 // false: the snaps are off (Alt held): only the free point
    slots::Mask hidden;                                  // hidden map elements are excluded from snapping
    GroundFn ground;
    bool independent = false;
};

inline double Weight(SnapKind k) {                       // metres added to the distance: a point beats a line at the same distance
    switch (k) {
    case SnapKind::Endpoint: return 0; case SnapKind::Stick: return 0.15; case SnapKind::Ring: return 0.2;
    case SnapKind::Midpoint: return 0.35; case SnapKind::Perpendicular: return 0.5; case SnapKind::Parallel: return 0.6;
    case SnapKind::Centreline: return 0.8; case SnapKind::Edge: return 1.0; case SnapKind::Grid: return 1.4;
    case SnapKind::Free: return 1e6;
    }
    return 0;
}

namespace detail {
inline bool NearOnSeg(double ax, double az, double bx, double bz, double x, double z, double* px, double* pz, double* t) {
    const double vx = bx - ax, vz = bz - az, L = vx * vx + vz * vz;
    *t = L > 0 ? std::clamp(((x - ax) * vx + (z - az) * vz) / L, 0.0, 1.0) : 0;
    *px = ax + vx * *t; *pz = az + vz * *t;
    return L > 0;
}
inline std::string StickLabel(const stake::Feature& f, size_t i) {
    // ShapePad sorts corners around the hull. Keep the number printed on the map.
    const size_t number = f.pts[i].n > 0 ? size_t(f.pts[i].n) : i + 1;
    return f.name + (f.elementId ? ", point " : ", stick ") + std::to_string(number);
}
}  // namespace detail

// The ranked snap candidates near the cursor (cx, cz); the last one is always the plain cursor point (Free), so Tab can
// reach it. Invalid ones stay in the list with the reason (the player sees why a join is refused before planting).
inline std::vector<SnapCandidate> FindSnaps(const SnapCtx& c, double cx, double cz) {
    std::vector<SnapCandidate> out;
    const auto others = c.design ? SpacingPoints(*c.design, c.colour, c.independent) : std::vector<gap::Pt>();
    const double minGap = c.independent ? kPointTolerance : c.minGap;
    const double snapOffset = c.independent ? 0 : minGap + gap::kMargin;
    const std::vector<PlantPoint> none;
    const std::vector<PlantPoint>& draft = c.draft ? *c.draft : none;
    auto groundAt = [&](double x, double z) { double g = kNaN; if (c.ground) { double v; if (c.ground(x, z, &v) && std::isfinite(v)) g = v; } return g; };
    auto add = [&](SnapKind k, double x, double z, double y, double ang, int area, const std::string& label, bool nudged = false) {
        SnapCandidate s; s.kind = k; s.x = x; s.z = z; s.y = y; s.angleDeg = ang; s.area = area; s.label = label; s.nudged = nudged;
        s.dist = std::hypot(x - cx, z - cz); s.score = s.dist + Weight(k);
        if (k != SnapKind::Free && s.dist > c.reach + (nudged ? minGap + 0.1 : 0)) return;
        if (!std::isfinite(s.y)) s.y = groundAt(x, z);
        out.push_back(std::move(s));
    };
    if (c.enabled && c.design) {
        const stake::Design& d = *c.design;
        for (auto& f : d.f) {
            if (c.hidden.Has(f.area)) continue;   // hidden on the map: nothing to aim at
            const size_t n = f.pts.size();
            // sticks and road ends
            for (size_t i = 0; i < n; i++) {
                const stake::P& q = f.pts[i];
                if (std::hypot(q.x - cx, q.z - cz) > c.reach + minGap + 0.1) continue;
                const bool end = !f.pad && !f.closed && (i == 0 || i + 1 == n);   // a loop road has no ends
                double ang = kNaN;
                if (!f.pad && n >= 2 && c.haveFrom) {
                    const size_t k = i + 1 < n || f.closed ? i : i - 1;
                    const size_t next = (k + 1) % n;
                    const double rx = f.pts[next].x - f.pts[k].x, rz = f.pts[next].z - f.pts[k].z;
                    ang = LineAngle(q.x - c.from.x, q.z - c.from.z, rx, rz);
                }
                // Only game stakes offset the target towards the cursor.
                double ux = cx - q.x, uz = cz - q.z, l = std::hypot(ux, uz);
                if (l < 1e-6) { ux = 1; uz = 0; l = 1; }
                const double r = snapOffset;
                add(end ? SnapKind::Endpoint : SnapKind::Stick, q.x + ux / l * r, q.z + uz / l * r, q.y, ang, f.area, detail::StickLabel(f, i), !c.independent);
            }
            // segments: midpoint, centreline, edges
            const bool ring = f.pad || (f.closed && n >= 3);             // a pad's outline, a loop road's closing leg
            const size_t segs = f.pad ? (n >= 3 ? stake::Ring(f) : 0) : (f.closed && n >= 3 ? n : (n >= 2 ? n - 1 : 0));
            for (size_t i = 0; i < segs; i++) {
                const stake::P &a = f.pts[i], &b = f.pts[ring ? (i + 1) % segs : i + 1];
                const double sx = b.x - a.x, sz = b.z - a.z;
                if (std::hypot(sx, sz) < 1e-9) continue;
                const std::string name = f.name + ", segment " + std::to_string(i + 1);
                double ang = c.haveFrom ? LineAngle(cx - c.from.x, cz - c.from.z, sx, sz) : kNaN;
                const double mx = (a.x + b.x) / 2, mz = (a.z + b.z) / 2;
                const double mang = c.haveFrom ? LineAngle(mx - c.from.x, mz - c.from.z, sx, sz) : kNaN;   // from the snapped point, not the cursor
                add(SnapKind::Midpoint, mx, mz, (a.y + b.y) / 2, mang, f.area, f.name + ", midpoint " + std::to_string(i + 1));
                if (f.pad) continue;
                double px, pz, t;
                detail::NearOnSeg(a.x, a.z, b.x, b.z, cx, cz, &px, &pz, &t);
                if (c.haveFrom) ang = LineAngle(px - c.from.x, pz - c.from.z, sx, sz);
                add(SnapKind::Centreline, px, pz, a.y + (b.y - a.y) * t, ang, f.area, name);
                const double l = std::hypot(sx, sz), nx = sz / l, nz = -sx / l;
                for (int side = -1; side <= 1; side += 2) {
                    detail::NearOnSeg(a.x + nx * c.roadHalf * side, a.z + nz * c.roadHalf * side, b.x + nx * c.roadHalf * side, b.z + nz * c.roadHalf * side, cx, cz, &px, &pz, &t);
                    if (c.haveFrom) ang = LineAngle(px - c.from.x, pz - c.from.z, sx, sz);
                    add(SnapKind::Edge, px, pz, a.y + (b.y - a.y) * t, ang, f.area, name + (side < 0 ? " (right edge)" : " (left edge)"));
                }
                if (c.haveFrom) {
                    // perpendicular: the foot of the perpendicular from the previous point
                    detail::NearOnSeg(a.x, a.z, b.x, b.z, c.from.x, c.from.z, &px, &pz, &t);
                    const double along = ((c.from.x - a.x) * sx + (c.from.z - a.z) * sz) / (l * l);
                    if (along >= 0 && along <= 1)
                        add(SnapKind::Perpendicular, px, pz, a.y + (b.y - a.y) * t, 90, f.area, name);
                    // parallel: the previous point's ray along the segment's direction, nearest the cursor
                    const double fmx = (a.x + b.x) / 2 - c.from.x, fmz = (a.z + b.z) / 2 - c.from.z;
                    const double offLine = std::fabs((c.from.x - a.x) * (-sz / l) + (c.from.z - a.z) * (sx / l));   // how far the previous point is off this road's line
                    if (std::hypot(fmx, fmz) <= c.parallelRange + l / 2 && offLine >= minGap) {   // (on its line, a parallel run would lie on the road itself)
                        for (int sg = -1; sg <= 1; sg += 2) {
                            const double ux = sx / l * sg, uz = sz / l * sg;
                            const double tt = (cx - c.from.x) * ux + (cz - c.from.z) * uz;
                            if (tt < minGap) continue;
                            const double tx = c.from.x + ux * tt, tz = c.from.z + uz * tt;
                            add(SnapKind::Parallel, tx, tz, groundAt(tx, tz), 0, f.area, name);
                        }
                    }
                }
            }
        }
        if (c.aligns) for (auto& al : *c.aligns) for (auto& r : al.rings) {
            if (c.hidden.Has(al.area)) continue;
            if (std::hypot(r.p.x - cx, r.p.z - cz) > c.reach + minGap + 0.1) continue;
            double ux = cx - r.p.x, uz = cz - r.p.z, l = std::hypot(ux, uz);
            if (l < 1e-6) { ux = 1; uz = 0; l = 1; }
            const double rr = snapOffset;
            add(SnapKind::Ring, r.p.x + ux / l * rr, r.p.z + uz / l * rr, r.p.y, kNaN, al.area, al.name + ", ring " + std::to_string(r.num), !c.independent);
        }
    }
    if (c.enabled && c.grid > 0) {
        const double gx = std::round(cx / c.grid) * c.grid, gz = std::round(cz / c.grid) * c.grid;
        char gl[40]; snprintf(gl, sizeof gl, "Grid %.4g %s", readout::Length(c.grid), readout::Unit());
        add(SnapKind::Grid, gx, gz, kNaN, kNaN, -1, gl);
    }
    // the plain cursor point, last
    add(SnapKind::Free, cx, cz, kNaN, kNaN, -1, "Cursor");

    // judge each one
    for (auto& s : out) {
        auto bad = [&](const std::string& w) { if (s.valid) { s.valid = false; s.why = w; } };
        if (!std::isfinite(s.y)) { bad("No ground height there: the point cannot be given an elevation."); }
        if (c.haveFrom) {
            const double len = std::hypot(s.x - c.from.x, s.z - c.from.z);
            if (std::isfinite(s.y) && len > 1e-9) s.gradePct = (s.y - c.from.y) / len * 100.0;
            if (c.independent && len < minGap) bad("The previous point is already here.");
            else if (len < minGap) { char b[120]; snprintf(b, sizeof b, "%.2f %s from the previous point: sticks need %.2f %s between them.", readout::Length(len), readout::Unit(), readout::Length(minGap), readout::Unit()); bad(b); }
        }
        const std::string sw = SpacingWhy(others, draft, minGap, s.x, s.z);
        if (!sw.empty()) bad(sw);
        if (c.road && c.colour >= 0 && IsTie(s.kind) && s.area == c.colour) bad(c.independent ? "Choose a different element to snap to." : std::string("Same colour (") + stake::kStickCol[c.colour & 7] + "): a road cannot tie into itself. Pick another colour or draw this one from its end.");
        if (c.road && c.haveFrom && std::isfinite(s.angleDeg) && (s.kind == SnapKind::Centreline || s.kind == SnapKind::Edge || s.kind == SnapKind::Midpoint) && s.angleDeg < kMinJoinDeg) {
            char b[200]; snprintf(b, sizeof b, "Joins at %.0f deg: shallower than %.0f deg, the roads would run on top of each other. Aim more across it.", s.angleDeg, kMinJoinDeg);
            bad(b);
        }
        if (c.road && c.haveFrom && std::isfinite(s.angleDeg) && (s.kind == SnapKind::Endpoint || s.kind == SnapKind::Stick) &&
            s.angleDeg > kTangentDeg && s.angleDeg < kMinJoinDeg) {
            char b[220]; snprintf(b, sizeof b, "Meets the road at %.0f deg: neither tangent (within %.0f deg) nor at least %.0f deg across.", s.angleDeg, kTangentDeg, kMinJoinDeg);
            bad(b);
        }
        if (c.maxGradePct > 0 && std::isfinite(s.gradePct) && std::fabs(s.gradePct) > c.maxGradePct) {
            char b[120]; snprintf(b, sizeof b, "Grade %.1f%% is steeper than the %.1f%% limit.", s.gradePct, c.maxGradePct); bad(b);
        }
        if (c.road && !c.independent) { const std::string cap = CapacityWhy(c.existing, draft.size()); if (!cap.empty()) bad(cap); }
    }
    // the same place offered twice (a stick that ends a road and the midpoint of a one-metre segment ...) once
    std::stable_sort(out.begin(), out.end(), [](const SnapCandidate& a, const SnapCandidate& b) { return a.score < b.score; });
    std::vector<SnapCandidate> uniq;
    for (auto& s : out) {
        bool dup = false;
        for (auto& u : uniq) if (u.kind == s.kind && (!c.independent || u.area == s.area) && std::hypot(u.x - s.x, u.z - s.z) < (c.independent ? kPointTolerance : 0.05)) { dup = true; break; }
        if (!dup) uniq.push_back(std::move(s));
    }
    return uniq;
}

// Tab cycles through the candidates under a cursor that stays put; moving it more than `reset` m starts again from the best
struct SnapPick {
    int idx = 0; double lx = kNaN, lz = kNaN;
    void Reset() { idx = 0; lx = lz = kNaN; }
};
inline const SnapCandidate* PickSnap(const std::vector<SnapCandidate>& c, SnapPick* p, double cx, double cz, bool tab, double reset = 0.3) {
    if (c.empty()) return nullptr;
    if (!std::isfinite(p->lx) || std::hypot(cx - p->lx, cz - p->lz) > reset) { p->idx = 0; p->lx = cx; p->lz = cz; }
    if (tab) p->idx++;
    p->idx = int(size_t(std::max(p->idx, 0)) % c.size());
    return &c[size_t(p->idx)];
}

}  // namespace dtools
