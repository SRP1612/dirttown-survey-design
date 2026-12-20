// validate.h - the design check (PLAN #7 "Design validation report"): stick spacing, capacity, road grades, bend radii
// against the design vehicle, and road connections. Pure: it reads a stake::Design and the numbers it is given, and
// returns findings; it never touches the game, the settings or files (INTERFACES.md). tests/validate_test.cpp.
//
// Limits (where from):
//   gap          kDefault 0.5 m, the game's `min_gap` (gap.h): fewer metres between two sticks (any colours) = ERROR.
//   capacity     8 colours (area 0-7) and 256 sticks a colour (dtools::kMaxSticks, design_tools.h; bake.h cap): over
//                256 or a colour outside 0-7 = ERROR; exactly 256 = ADVISORY (full).
//   grades       Settings: `grade ok percent` / `grade max percent` (turn::Grades): over max = WARNING, over ok = ADVISORY.
//   bank         Settings: `bankAdvisoryPct` kBankAdvisory 10 % (~5.7 deg): a bend banked over it = ADVISORY (bank cap is 100 = 45 deg; the
//                grade "OK limit" style: our own rule, not a game limit).
//   bend radius  R_min = L / tan(steer) + T / 2 (turn::MinRadius); a bend tighter than it = ADVISORY, labelled
//                "vehicle limits not verified in game" (the presets come from spec files, not a driven circle).
//   connections  kJoinTol / kNearMiss / kHeightTol / kShortRoad below: our own design rules, not game limits.
#pragma once
#include "readout.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include "gap.h"
#include "selection.h"
#include "stakeout.h"

namespace validate {

enum class Severity { Error, Warning, Advisory };
inline const char* SeverityName(Severity s) { return s == Severity::Error ? "Error" : s == Severity::Warning ? "Warning" : "Advisory"; }

constexpr int kColours = 8;
constexpr size_t kMaxSticks = 256;      // sticks a colour holds (== dtools::kMaxSticks)
constexpr double kJoinTol = 1.0;        // m: a road end this close to another colour's road is a join
constexpr double kNearMiss = 3.0;       // m: a road end this near (but past kJoinTol) is a near-miss join
constexpr double kHeightTol = 0.15;     // m: a join whose heights differ more than this does not meet
constexpr double kShortRoad = 2.0;      // m: a road shorter than this (end to end) is dangling
constexpr double kBankAdvisory = 10;    // % (~5.7 deg): a bend banked over this is an advisory (bank.h caps the bank at 100 = 45 deg)
constexpr size_t kPerCodeCap = 40;      // findings of one code kept; the rest are counted in one summary finding

struct Finding {
    Severity severity = Severity::Advisory;
    std::string code, message;
    std::vector<selection::StickRef> refs;                // the sticks affected (area, id); empty when none has an id
};

struct Settings {
    double gradeOkPct = 15, gradeMaxPct = 25;
    double minGap = gap::kDefault;
    double bankAdvisoryPct = kBankAdvisory;               // a bend banked over this % = advisory; 0 or less = not checked
    double vehicleMinRadius = 0;                          // turn::MinRadius of the design vehicle; 0 = turns on the spot
    std::string vehicleName;
    bool independent = false;
};

struct Input {
    const stake::Design* design = nullptr;
    Settings settings;
    // the bend radius at road point (feature, point), or <= 0 when it is not a bend (the main thread reads the built alignments)
    std::function<double(size_t feature, size_t point)> bendRadius;
    // the bank in % at road point (feature, point), or <= 0 when it is not a bend or level (the main thread reads the settings)
    std::function<double(size_t feature, size_t point)> bendBank;
};

struct Report {
    std::vector<Finding> findings;
    size_t Count(Severity s) const { size_t n = 0; for (auto& f : findings) n += f.severity == s; return n; }
    bool Has(const std::string& code) const { for (auto& f : findings) if (f.code == code) return true; return false; }
};

namespace detail {
struct Out {
    Report* r; std::vector<std::pair<std::string, size_t>> seen;
    void Add(Severity s, const char* code, const std::string& msg, std::vector<selection::StickRef> refs) {
        size_t* n = nullptr;
        for (auto& e : seen) if (e.first == code) n = &e.second;
        if (!n) { seen.push_back({code, 0}); n = &seen.back().second; }
        if (++*n > kPerCodeCap) return;
        Finding f; f.severity = s; f.code = code; f.message = msg;
        for (auto& q : refs) if (q.Ok()) f.refs.push_back(q);
        r->findings.push_back(std::move(f));
    }
    void Finish() {
        for (auto& e : seen) if (e.second > kPerCodeCap) {
            Severity s = Severity::Advisory;
            for (auto& f : r->findings) if (f.code == e.first) { s = f.severity; break; }
            char b[96]; snprintf(b, sizeof b, "%zu more %s finding%s not listed.", e.second - kPerCodeCap, e.first.c_str(), e.second - kPerCodeCap == 1 ? "" : "s");
            Finding f; f.severity = s; f.code = e.first + "-more"; f.message = b; r->findings.push_back(std::move(f));
        }
        std::stable_sort(r->findings.begin(), r->findings.end(), [](const Finding& a, const Finding& b) { return int(a.severity) < int(b.severity); });
    }
};
inline selection::StickRef Ref(const stake::Feature& f, const stake::P& p) {
    if (!selection::Selectable(f)) return {};
    return {f.area, p.id};
}
inline const char* Colour(int a) {
    static const char* const k[kColours] = {"Red", "Blue", "Yellow", "Green", "Black", "Purple", "Pink", "Cyan"};
    return a >= 0 && a < kColours ? k[a] : "?";
}
inline std::string Name(const stake::Feature& f, const stake::P& p) {
    if (f.elementId) return f.Code() + (p.n > 0 ? "." + std::to_string(p.n) : "");
    char b[96]; if (p.n > 0) snprintf(b, sizeof b, "%s stick %d", Colour(f.area), p.n); else snprintf(b, sizeof b, "%s stick", Colour(f.area)); return b;
}
// nearest point of polyline `o` (a road) to (x, z): distance, its height by interpolation
inline double NearRoad(const stake::Feature& o, double x, double z, double* y) {
    double best = 1e18;
    const size_t legs = o.closed && o.pts.size() > 2 ? o.pts.size() : (o.pts.empty() ? 0 : o.pts.size() - 1);   // a loop: its closing leg too
    for (size_t i = 0; i < legs; i++) {
        const stake::P& a = o.pts[i]; const stake::P& b = o.pts[(i + 1) % o.pts.size()];
        const double dx = b.x - a.x, dz = b.z - a.z, L2 = dx * dx + dz * dz;
        double t = L2 > 1e-12 ? ((x - a.x) * dx + (z - a.z) * dz) / L2 : 0; t = std::clamp(t, 0.0, 1.0);
        const double d = std::hypot(x - (a.x + t * dx), z - (a.z + t * dz));
        if (d < best) { best = d; *y = a.y + t * (b.y - a.y); }
    }
    if (o.pts.size() == 1) { best = std::hypot(x - o.pts[0].x, z - o.pts[0].z); *y = o.pts[0].y; }
    return best;
}
}  // namespace detail

inline Report Check(const Input& in) {
    Report rep; detail::Out out{&rep, {}};
    if (!in.design) return rep;
    const stake::Design& d = *in.design; const Settings& s = in.settings;
    using detail::Ref; using detail::Name; using detail::Colour;
    char b[256];

    if (!s.independent) {
        // capacity: sticks a colour, colours in range
        size_t count[kColours] = {};
        for (auto& f : d.f) {
            if (f.area < 0 || f.area >= kColours) {
                snprintf(b, sizeof b, "%s has a colour outside the game's 8 (area %d).", f.name.c_str(), f.area);
                std::vector<selection::StickRef> refs; for (auto& p : f.pts) refs.push_back(Ref(f, p));
                out.Add(Severity::Error, "colour-range", b, refs); continue;
            }
            count[f.area] += f.pts.size();
        }
        int used = 0;
        for (int a = 0; a < kColours; a++) {
            if (count[a]) used++;
            if (count[a] > kMaxSticks) { snprintf(b, sizeof b, "%s has %zu sticks; the game holds %zu a colour.", Colour(a), count[a], kMaxSticks); out.Add(Severity::Error, "capacity", b, {}); }
            else if (count[a] == kMaxSticks) { snprintf(b, sizeof b, "%s is full (%zu sticks): no more can be planted.", Colour(a), kMaxSticks); out.Add(Severity::Advisory, "capacity-full", b, {}); }
        }
        if (used == kColours) out.Add(Severity::Advisory, "colours-full", "All 8 colours are in use: a new road or pad has nowhere to go.", {});
    }

    // spacing: every pair of sticks, all colours (the game checks all 8 when it plants)
    struct S { const stake::Feature* f; const stake::P* p; };
    if (!s.independent && s.minGap > 0) {
        std::vector<S> all;
        for (auto& f : d.f) for (auto& p : f.pts) all.push_back({&f, &p});
        std::vector<size_t> ord(all.size());
        for (size_t i = 0; i < ord.size(); i++) ord[i] = i;
        std::sort(ord.begin(), ord.end(), [&](size_t a, size_t c) { return all[a].p->x < all[c].p->x; });
        for (size_t i = 0; i < ord.size(); i++)
            for (size_t j = i + 1; j < ord.size() && all[ord[j]].p->x - all[ord[i]].p->x < s.minGap; j++) {
                const S& A = all[ord[i]]; const S& B = all[ord[j]];
                const double dist = std::hypot(A.p->x - B.p->x, A.p->z - B.p->z);
                if (dist >= s.minGap) continue;
                snprintf(b, sizeof b, "%s and %s are %.2f %s apart; the game needs at least %.2f %s.", Name(*A.f, *A.p).c_str(), Name(*B.f, *B.p).c_str(), readout::Length(dist), readout::Unit(), readout::Length(s.minGap), readout::Unit());
                out.Add(Severity::Error, "gap", b, {Ref(*A.f, *A.p), Ref(*B.f, *B.p)});
            }
    }

    for (size_t fi = 0; fi < d.f.size(); fi++) {
        const stake::Feature& f = d.f[fi]; const auto& pts = f.pts;
        if (f.pad) {
            if (pts.size() < 3) {
                snprintf(b, sizeof b, "%s (%s pad) has %zu stick%s; a pad needs at least 3.", f.name.c_str(), (f.elementId ? f.Code().c_str() : Colour(f.area)), pts.size(), pts.size() == 1 ? "" : "s");
                std::vector<selection::StickRef> refs; for (auto& p : pts) refs.push_back(Ref(f, p));
                out.Add(Severity::Warning, "pad-small", b, refs);
            }
            continue;
        }
        // grades between consecutive sticks (a loop road, loop.h: the closing leg from its last stick to its first too)
        const bool loop = f.closed && pts.size() > 2;
        const size_t legs = loop ? pts.size() : (pts.empty() ? 0 : pts.size() - 1);
        for (size_t i = 0; i < legs; i++) {
            const stake::P& p0 = pts[i]; const stake::P& p1 = pts[(i + 1) % pts.size()];
            const double run = std::hypot(p1.x - p0.x, p1.z - p0.z);
            if (run < 0.5) continue;
            const double pct = std::fabs(p1.y - p0.y) / run * 100;
            if (pct > s.gradeMaxPct) {
                snprintf(b, sizeof b, "%s to %s: grade %.1f%% is over the max %.1f%%.", Name(f, p0).c_str(), Name(f, p1).c_str(), pct, s.gradeMaxPct);
                out.Add(Severity::Warning, "grade-max", b, {Ref(f, p0), Ref(f, p1)});
            } else if (pct > s.gradeOkPct) {
                snprintf(b, sizeof b, "%s to %s: grade %.1f%% is over the OK limit %.1f%%.", Name(f, p0).c_str(), Name(f, p1).c_str(), pct, s.gradeOkPct);
                out.Add(Severity::Advisory, "grade-ok", b, {Ref(f, p0), Ref(f, p1)});
            }
        }
        // bends against the vehicle's tightest turn (a loop: every stick is a bend)
        if (in.bendRadius && s.vehicleMinRadius > 0)
            for (size_t i = loop ? 0 : 1; loop ? i < pts.size() : i + 1 < pts.size(); i++) {
                const double R = in.bendRadius(fi, i);
                if (!(R > 0) || R >= s.vehicleMinRadius) continue;
                snprintf(b, sizeof b, "%s: bend radius %.1f %s is under the %s's minimum %.1f %s (vehicle limits not verified in game).",
                         Name(f, pts[i]).c_str(), readout::Length(R), readout::Unit(), s.vehicleName.empty() ? "design vehicle" : s.vehicleName.c_str(), readout::Length(s.vehicleMinRadius), readout::Unit());
                out.Add(Severity::Advisory, "bend-radius", b, {Ref(f, pts[i])});
            }
        // banks over the advisory limit (a loop: every stick is a bend)
        if (in.bendBank && s.bankAdvisoryPct > 0)
            for (size_t i = loop ? 0 : 1; loop ? i < pts.size() : i + 1 < pts.size(); i++) {
                const double bk = in.bendBank(fi, i);
                if (!(bk > s.bankAdvisoryPct)) continue;
                const double bkDeg = std::atan(bk / 100.0) * 180.0 / 3.14159265358979323846;
                const double limDeg = std::atan(s.bankAdvisoryPct / 100.0) * 180.0 / 3.14159265358979323846;
                snprintf(b, sizeof b, "%s (%s road): bank %.1f\xC2\xB0 is over the advisory limit %.1f\xC2\xB0.", Name(f, pts[i]).c_str(), (f.elementId ? f.Code().c_str() : Colour(f.area)), bkDeg, limDeg);
                out.Add(Severity::Advisory, "bank-high", b, {Ref(f, pts[i])});
            }
        // short or dangling roads
        if (pts.size() == 1) {
            snprintf(b, sizeof b, "%s (%s road) is a single stick.", f.name.c_str(), (f.elementId ? f.Code().c_str() : Colour(f.area)));
            out.Add(Severity::Warning, "road-short", b, {Ref(f, pts[0])});
        } else if (pts.size() >= 2) {
            double len = 0; for (size_t i = 0; i < legs; i++) len += std::hypot(pts[(i + 1) % pts.size()].x - pts[i].x, pts[(i + 1) % pts.size()].z - pts[i].z);
            if (len < kShortRoad) {
                snprintf(b, sizeof b, "%s (%s road) is only %.1f %s long.", f.name.c_str(), (f.elementId ? f.Code().c_str() : Colour(f.area)), readout::Length(len), readout::Unit());
                std::vector<selection::StickRef> refs; for (auto& p : pts) refs.push_back(Ref(f, p));
                out.Add(Severity::Warning, "road-short", b, refs);
            }
            // connections: each end against every other colour's road (a loop has no ends)
            for (int end = 0; end < (loop ? 0 : 2); end++) {
                const stake::P& e = end ? pts.back() : pts.front();
                for (size_t oi = 0; oi < d.f.size(); oi++) {
                    const stake::Feature& o = d.f[oi];
                    if (oi == fi || o.pad || o.area == f.area || o.pts.empty()) continue;
                    double oy = 0; const double dist = detail::NearRoad(o, e.x, e.z, &oy);
                    if (dist > kNearMiss) continue;
                    if (dist > kJoinTol) {
                        snprintf(b, sizeof b, "%s ends %.1f %s from the %s road without joining it.", Name(f, e).c_str(), readout::Length(dist), readout::Unit(), (o.elementId ? o.Code().c_str() : Colour(o.area)));
                        out.Add(Severity::Warning, "join-near-miss", b, {Ref(f, e)});
                    } else if (std::fabs(e.y - oy) > kHeightTol) {
                        snprintf(b, sizeof b, "%s meets the %s road %.2f %s %s it (heights do not match).", Name(f, e).c_str(), (o.elementId ? o.Code().c_str() : Colour(o.area)), readout::Length(std::fabs(e.y - oy)), readout::Unit(), e.y > oy ? "above" : "below");
                        out.Add(Severity::Warning, "join-height", b, {Ref(f, e)});
                    }
                }
            }
        }
    }
    out.Finish();
    return rep;
}

}  // namespace validate
