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
#include "sentence.h"
#include <array>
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

    // The report is cached across language switches. Keep owned lines, never
    // references to the design or a frame's font. Diagnostics use message.
    std::array<std::string, l10n::count - 1> translations;
    l10n::Message hint{};
    template<class Build> void Describe(Build build) {
        l10n::Sentence english{0};
        message = build(english);
        for (int i = 1; i < l10n::count; ++i) {
            l10n::Sentence t{i};
            auto line = build(t);
            if (t.complete) translations[i - 1] = std::move(line);
        }
    }
    l10n::Message Display() const {
        l10n::Message result{{message.c_str()}};
        for (int i = 1; i < l10n::count; ++i)
            if (!translations[i - 1].empty()) result.text[i] = translations[i - 1].c_str();
        return result;
    }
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
    // the least radius (m) that suits a bend keeping its road's crown, or <= 0 when it has a bank or the road no crown
    std::function<double(size_t feature, size_t point)> bendCrown;
    // true when the fitted bends left no room for the crossfall chosen on this leg
    std::function<bool(size_t feature, uint32_t from, uint32_t to)> fallSkipped;
};

struct Report {
    std::vector<Finding> findings;
    size_t Count(Severity s) const { size_t n = 0; for (auto& f : findings) n += f.severity == s; return n; }
    bool Has(const std::string& code) const { for (auto& f : findings) if (f.code == code) return true; return false; }
};

namespace detail {
struct Out {
    Report* r; std::vector<std::pair<std::string, size_t>> seen;
    template<class Build>
    void Add(Severity s, const char* code, std::vector<selection::StickRef> refs, l10n::Message hint, Build build) {
        size_t* n = nullptr;
        for (auto& e : seen) if (e.first == code) n = &e.second;
        if (!n) { seen.push_back({code, 0}); n = &seen.back().second; }
        if (++*n > kPerCodeCap) return;
        Finding f; f.severity = s; f.code = code; f.hint = hint; f.Describe(build);
        for (auto& q : refs) if (q.Ok()) f.refs.push_back(q);
        r->findings.push_back(std::move(f));
    }
    void Finish() {
        for (auto& e : seen) if (e.second > kPerCodeCap) {
            Severity s = Severity::Advisory;
            for (auto& f : r->findings) if (f.code == e.first) { s = f.severity; break; }
            const size_t extra = e.second - kPerCodeCap;
            Finding f; f.severity = s; f.code = e.first + "-more"; f.hint = l10n::CheckMoreTip;
            f.Describe([&](l10n::Sentence& t) {
                return t(extra == 1 ? l10n::CheckMoreOne : l10n::CheckMoreMany, {std::to_string(extra), e.first});
            });
            r->findings.push_back(std::move(f));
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
inline std::string Label(const stake::Feature& f) { return f.elementId ? f.Code() : Colour(f.area); }
inline std::string Name(l10n::Sentence& t, const stake::Feature& f, const stake::P& p) {
    if (f.elementId) return f.Code() + (p.n > 0 ? "." + std::to_string(p.n) : "");
    return p.n > 0 ? t(l10n::CheckStickNumber, {Colour(f.area), std::to_string(p.n)}) : t(l10n::CheckStick, {Colour(f.area)});
}
inline std::string Vehicle(l10n::Sentence& t, const std::string& name) {
    if (name.empty()) return t(l10n::CheckVehicle);
    for (auto m : {l10n::LayerHaul, l10n::LayerDump, l10n::LayerLoader, l10n::LayerExcavator, l10n::LayerPickup, l10n::LayerDozer})
        if (name == m.text[0]) return t(m);
    return name;
}
inline std::string Number(double value, int decimals = 1) {
    char b[64]; snprintf(b, sizeof b, "%.*f", decimals, value); return b;
}
inline std::string Distance(double metres, int decimals = 1) {
    return Number(readout::Length(metres), decimals) + " " + readout::Unit();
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
    using detail::Number; using detail::Distance; using l10n::Sentence;

    if (!s.independent) {
        // capacity: sticks a colour, colours in range
        size_t count[kColours] = {};
        for (auto& f : d.f) {
            if (f.area < 0 || f.area >= kColours) {
                std::vector<selection::StickRef> refs; for (auto& p : f.pts) refs.push_back(Ref(f, p));
                out.Add(Severity::Error, "colour-range", refs, l10n::CheckColourTip, [&](Sentence& t) {
                    return t(l10n::CheckColourRange, {f.name, std::to_string(f.area)});
                }); continue;
            }
            count[f.area] += f.pts.size();
        }
        int used = 0;
        for (int a = 0; a < kColours; a++) {
            if (count[a]) used++;
            if (count[a] > kMaxSticks)
                out.Add(Severity::Error, "capacity", {}, l10n::CheckCapacityTip, [&](Sentence& t) {
                    return t(l10n::CheckCapacity, {Colour(a), std::to_string(count[a]), std::to_string(kMaxSticks)});
                });
            else if (count[a] == kMaxSticks)
                out.Add(Severity::Advisory, "capacity-full", {}, l10n::CheckCapacityTip, [&](Sentence& t) {
                    return t(l10n::CheckCapacityFull, {Colour(a), std::to_string(kMaxSticks)});
                });
        }
        if (used == kColours) out.Add(Severity::Advisory, "colours-full", {}, l10n::CheckColoursTip,
            [](Sentence& t) { return t(l10n::CheckColoursFull); });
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
                out.Add(Severity::Error, "gap", {Ref(*A.f, *A.p), Ref(*B.f, *B.p)}, l10n::CheckGapTip, [&](Sentence& t) {
                    return t(l10n::CheckGap, {Name(t, *A.f, *A.p), Name(t, *B.f, *B.p), Distance(dist, 2), Distance(s.minGap, 2)});
                });
            }
    }

    for (size_t fi = 0; fi < d.f.size(); fi++) {
        const stake::Feature& f = d.f[fi]; const auto& pts = f.pts;
        if (f.pad) {
            if (pts.size() < 3) {
                std::vector<selection::StickRef> refs; for (auto& p : pts) refs.push_back(Ref(f, p));
                out.Add(Severity::Warning, "pad-small", refs, l10n::CheckPadTip, [&](Sentence& t) {
                    return t(pts.size() == 1 ? l10n::CheckPadOne : l10n::CheckPadFew, {f.name, detail::Label(f), std::to_string(pts.size())});
                });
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
                out.Add(Severity::Warning, "grade-max", {Ref(f, p0), Ref(f, p1)}, l10n::CheckGradeTip, [&](Sentence& t) {
                    return t(l10n::CheckGradeMax, {Name(t, f, p0), Name(t, f, p1), Number(pct), Number(s.gradeMaxPct)});
                });
            } else if (pct > s.gradeOkPct) {
                out.Add(Severity::Advisory, "grade-ok", {Ref(f, p0), Ref(f, p1)}, l10n::CheckGradeTip, [&](Sentence& t) {
                    return t(l10n::CheckGradeOk, {Name(t, f, p0), Name(t, f, p1), Number(pct), Number(s.gradeOkPct)});
                });
            }
        }
        // bends against the vehicle's tightest turn (a loop: every stick is a bend)
        if (in.bendRadius && s.vehicleMinRadius > 0)
            for (size_t i = loop ? 0 : 1; loop ? i < pts.size() : i + 1 < pts.size(); i++) {
                const double R = in.bendRadius(fi, i);
                if (!(R > 0) || R >= s.vehicleMinRadius) continue;
                out.Add(Severity::Advisory, "bend-radius", {Ref(f, pts[i])}, l10n::CheckRadiusTip, [&](Sentence& t) {
                    return t(l10n::CheckRadius, {Name(t, f, pts[i]), Distance(R), detail::Vehicle(t, s.vehicleName), Distance(s.vehicleMinRadius)});
                });
            }
        // banks over the advisory limit (a loop: every stick is a bend)
        if (in.bendBank && s.bankAdvisoryPct > 0)
            for (size_t i = loop ? 0 : 1; loop ? i < pts.size() : i + 1 < pts.size(); i++) {
                const double bk = in.bendBank(fi, i);
                if (!(bk > s.bankAdvisoryPct)) continue;
                out.Add(Severity::Advisory, "bank-high", {Ref(f, pts[i])}, l10n::CheckBankTip, [&](Sentence& t) {
                    return t(readout::bankPercent ? l10n::CheckBankPct : l10n::CheckBank,
                        {Name(t, f, pts[i]), detail::Label(f), Number(readout::Slope(bk)), Number(readout::Slope(s.bankAdvisoryPct))});
                });
            }
        // tight bends that keep a crown: the outside lane leans away from the turn
        if (in.bendCrown && in.bendRadius)
            for (size_t i = loop ? 0 : 1; loop ? i < pts.size() : i + 1 < pts.size(); i++) {
                const double least = in.bendCrown(fi, i), R = in.bendRadius(fi, i);
                if (!(least > 0 && R > 0 && R < least)) continue;
                out.Add(Severity::Advisory, "crown-tight", {Ref(f, pts[i])}, l10n::CheckCrownTip, [&](Sentence& t) {
                    return t(l10n::CheckCrown, {Name(t, f, pts[i]), detail::Label(f), Distance(R), Distance(least)});
                });
            }
        // a chosen crossfall that the road does not have
        if (in.fallSkipped && !f.falls.empty())
            for (size_t i = 0; i < legs; i++) {
                const stake::P& p0 = pts[i]; const stake::P& p1 = pts[(i + 1) % pts.size()];
                if (stake::LegFall(f.falls, p0.id, p1.id).mode == stake::FallMode::Automatic || !in.fallSkipped(fi, p0.id, p1.id)) continue;
                out.Add(Severity::Advisory, "fall-no-room", {Ref(f, p0), Ref(f, p1)}, l10n::CheckFallTip, [&](Sentence& t) {
                    return t(l10n::CheckFall, {Name(t, f, p0), Name(t, f, p1)});
                });
            }
        // short or dangling roads
        if (pts.size() == 1) {
            out.Add(Severity::Warning, "road-short", {Ref(f, pts[0])}, l10n::CheckSingleTip, [&](Sentence& t) {
                return t(l10n::CheckSingleRoad, {f.name, detail::Label(f)});
            });
        } else if (pts.size() >= 2) {
            double len = 0; for (size_t i = 0; i < legs; i++) len += std::hypot(pts[(i + 1) % pts.size()].x - pts[i].x, pts[(i + 1) % pts.size()].z - pts[i].z);
            if (len < kShortRoad) {
                std::vector<selection::StickRef> refs; for (auto& p : pts) refs.push_back(Ref(f, p));
                out.Add(Severity::Warning, "road-short", refs, l10n::CheckShortTip, [&](Sentence& t) {
                    return t(l10n::CheckShortRoad, {f.name, detail::Label(f), Distance(len)});
                });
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
                        out.Add(Severity::Warning, "join-near-miss", {Ref(f, e)}, l10n::CheckNearTip, [&](Sentence& t) {
                            return t(l10n::CheckNearMiss, {Name(t, f, e), Distance(dist), detail::Label(o)});
                        });
                    } else if (std::fabs(e.y - oy) > kHeightTol) {
                        out.Add(Severity::Warning, "join-height", {Ref(f, e)}, l10n::CheckHeightTip, [&](Sentence& t) {
                            return t(e.y > oy ? l10n::CheckAbove : l10n::CheckBelow, {Name(t, f, e), detail::Label(o), Distance(std::fabs(e.y - oy), 2)});
                        });
                    }
                }
            }
        }
    }
    out.Finish();
    return rep;
}

}  // namespace validate
