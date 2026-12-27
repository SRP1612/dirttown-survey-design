// turn.h - design vehicles and road guidance ("AutoTURN lite", dev/ROADMAP.md; issue #12 "sense of scale"): a few machine
// presets (wheelbase, width, length, steer angle), the tightest bend each can drive, how far its rear wheels cut
// inside a bend (offtracking), the circle it needs to turn round in, grade bands (works / at your own risk / too
// steep), and a round scale-bar length for a zoom. Plain maths, no game and no ImGui: tests/turn_test.cpp.
//
// The presets are the game's own machines, read from their spec files in data.pack (machines/<class>.toml, via the
// loader's tools/dt_files.py; dev/research/machine_specs_2026-12-14.md): axle positions, track, tyres, steer lock,
// hinge position, collision boxes. Lengths from the boxes are good to about 0.2 m. Not yet checked by driving a
// circle in game (TESTING.md VM2, deferred). The grade bands are still guesses. The player can override the sizes
// and the grade bands in the settings.
#pragma once
#include "readout.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace turn {

constexpr double kPi = 3.14159265358979323846;

struct Vehicle {
    const char* name = "";
    double wheelbase = 4;        // m, front axle to rear axle (articulated: axle to axle through the hinge)
    double width = 2.5;          // m, overall width (track + tyres)
    double length = 8;           // m, overall length (bumper to bumper, or the tracks for a tracked machine)
    double steer = 35;           // degrees, the most the front wheels turn (articulated: the hinge angle).
                                 // 0 = turns on the spot (tracks)
    bool articulated = false;    // steers by bending at a hinge between the axles (wheel loader, articulated hauler)
    double hinge = 0.5;          // articulated: the share of the wheelbase ahead of the hinge (0.5 = in the middle)
    double frontOver = -1;       // m, front-most point ahead of the front axle (tracks: of the track); < 0 = half of
                                 // (length - wheelbase)
    double tyre = -1;            // m, centreline to the outer tyre edge; < 0 = half the width (a grader's blade is wider)
    double swept = -1;           // m, radius a measured outline sweeps at full lock; < 0 = worked out from the box
};

// The game's machines (game class in brackets), from their spec files (see the top of this file).
inline constexpr int kPresets = 6;
inline const Vehicle kPreset[kPresets] = {
    // [hauler] articulated dump truck: front axle 1.325 m ahead of the hinge, the rear tandem's middle 3.025 m behind;
    // tyres 2.78 m over, body / tailgate 2.86 m; 45 degree hinge
    {"haul truck", 4.35, 2.86, 8.0, 45, true, 1.325 / 4.35, 1.915},
    // [hooklift] hook truck: front axle to the middle of the rear tandem 5.085 m; tandem tyres 2.49 m over; 35 degrees
    {"dump truck", 5.085, 2.49, 8.26, 35, false, 0.5, 1.49},
    // [large_loader] wheel loader: hinge in the middle of 3.52 m; bucket 3.02 m wide; length with the bucket carried
    {"loader",     3.52, 3.02, 8.5, 40, true, 0.5, 3.04},
    // [excavator] tracks 3.48 m over, 4.7 m long (the house's tail swings out to about 3.4 m from the centre)
    {"excavator",  4.7, 3.48, 4.7,  0, false},
    // [truck] the player's pickup: 1.98 m over the tyres, 2.0 m body
    {"pickup",     3.327, 2.0, 5.6, 35, false, 0.5, 0.88},
    // [dozer] tracks 3.0 m over and 3.9 m long; the blade is 4.08 m wide, 5.6 m from blade to rear
    {"dozer",      3.9, 4.08, 5.6,  0, false},
};

inline std::string Lower(std::string s) { for (auto& c : s) c = char(std::tolower((unsigned char)c)); return s; }
inline std::string Trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '"')) s.pop_back();
    size_t i = 0; while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '"')) i++;
    return s.substr(i);
}

// the preset a setting names: "haul truck", "Loader", "3" (1-based), "dump" (a word of the name). -1: none.
inline int Find(const std::string& setting) {
    const std::string s = Lower(Trim(setting));
    if (s.empty()) return -1;
    if (s.size() == 1 && s[0] >= '1' && s[0] <= '0' + kPresets) return s[0] - '1';
    for (int i = 0; i < kPresets; i++) if (s == kPreset[i].name) return i;
    for (int i = 0; i < kPresets; i++) if (std::string(kPreset[i].name).find(s) != std::string::npos) return i;
    if (s == "truck" || s == "hauler") return 0;
    if (s == "ute" || s == "car" || s == "bike") return 4;
    if (s == "hooklift" || s == "hook truck" || s == "tipper") return 1;
    if (s == "bulldozer") return 5;
    return -1;
}

// the vehicle the settings make: a preset (unknown name: the first), then each override > 0 in its place
inline Vehicle Make(const std::string& preset, double wheelbase, double width, double length, double steer) {
    const int i = Find(preset);
    Vehicle v = kPreset[i < 0 ? 0 : i];
    auto pick = [](double o, double def, double lo, double hi) { return std::isfinite(o) && o > 0 ? std::clamp(o, lo, hi) : def; };
    v.wheelbase = pick(wheelbase, v.wheelbase, 0.5, 30);
    v.width = pick(width, v.width, 0.5, 20);
    v.length = pick(length, v.length, 0.5, 40);
    v.steer = pick(steer, v.steer, 5, 60);
    if (v.length < v.wheelbase) v.length = v.wheelbase;
    if (wheelbase > 0 || length > 0) v.frontOver = -1;      // the preset's overhang no longer fits: split it evenly
    return v;
}

inline bool Pivots(const Vehicle& v) { return !(v.steer > 0.5); }   // tracks: turns on the spot

// articulated: the front axle a metres ahead of the hinge, the rear axle (or tandem middle) b metres behind it
inline void HingeArms(const Vehicle& v, double* a, double* b) {
    const double h = std::isfinite(v.hinge) ? std::clamp(v.hinge, 0.0, 1.0) : 0.5;   // 0: over the front axle, as on a scraper
    *a = v.wheelbase * h; *b = v.wheelbase - *a;
}
inline double SteerRad(const Vehicle& v) { return std::clamp(v.steer, 1.0, 89.0) * kPi / 180; }

// the radius the middle of the rear axle runs on at full lock. Articulated, hinge angle g: (a + b cos g) / sin g
// ((L / 2) / tan(g / 2) with the hinge in the middle, when both axles share one circle).
inline double AxleRadius(const Vehicle& v) {
    if (Pivots(v)) return 0;
    const double g = SteerRad(v);
    if (!v.articulated) return v.wheelbase / std::tan(g);
    double a, b; HingeArms(v, &a, &b);
    return (a + b * std::cos(g)) / std::sin(g);
}
// the radius the middle of the front axle runs on at full lock: rigid L / sin(steer); articulated (b + a cos g) / sin g
inline double FrontAxleRadius(const Vehicle& v) {
    if (Pivots(v)) return 0;
    const double g = SteerRad(v);
    if (!v.articulated) return v.wheelbase / std::sin(g);
    double a, b; HingeArms(v, &a, &b);
    return (b + a * std::cos(g)) / std::sin(g);
}
// how far the front-most point is ahead of the front axle
inline double FrontOverhang(const Vehicle& v) {
    const double spare = std::max(0.0, v.length - v.wheelbase);
    return v.frontOver >= 0 ? std::min(v.frontOver, spare) : spare / 2;
}

// the tightest centreline radius the vehicle can drive: R_min = L / tan(steer) + T / 2 (dev/ROADMAP.md, step 1), the outer
// rear wheel's path at full lock. Articulated: the outer wheel of whichever axle runs the wider circle (both the same
// with the hinge in the middle). 0 for a machine that turns on the spot: any bend works.
inline double MinRadius(const Vehicle& v) {
    if (Pivots(v)) return 0;
    const double r = v.articulated ? std::max(AxleRadius(v), FrontAxleRadius(v)) : AxleRadius(v);
    return r + (v.tyre > 0 ? v.tyre : v.width / 2);
}

// the circle the whole machine sweeps turning at full lock (outer front corner), as a radius about the turn centre.
// Turning on the spot: half the diagonal.
inline double SweptRadius(const Vehicle& v) {
    if (v.swept > 0) return v.swept;
    if (Pivots(v)) return 0.5 * std::hypot(v.length, v.width);
    const double over = FrontOverhang(v);
    // outer front corner ahead of the radial line it is measured from: rigid, the rear axle's line (the front corner is
    // wheelbase + overhang ahead of it); articulated, the front axle itself lies on a radial line, so only the overhang
    if (v.articulated) return std::hypot(FrontAxleRadius(v) + v.width / 2, over);
    return std::hypot(AxleRadius(v) + v.width / 2, v.wheelbase + over);
}

// offtracking on a bend of centreline radius R: the rear axle runs R - sqrt(R^2 - L^2) inside the front (ROADMAP.md
// step 2): the extra road width the bend needs. Articulated: the hinge's circle is shared, so the rear axle runs on
// sqrt(R^2 + a^2 - b^2): R minus that (0 with the hinge in the middle). Pivoting machines: 0.
// R not above L (a bend the machine cannot drive): NaN.
inline double Offtrack(double R, double L) {
    if (!(R > 0) || !(L >= 0)) return std::nan("");
    if (R <= L) return std::nan("");
    return R - std::sqrt(R * R - L * L);
}
inline double Offtrack(const Vehicle& v, double R) {
    if (Pivots(v)) return R > 0 ? 0.0 : std::nan("");
    if (v.articulated) {
        if (!(R > 0)) return std::nan("");
        double a, b; HingeArms(v, &a, &b);
        const double r2 = R * R + a * a - b * b;
        if (!(r2 > 0)) return std::nan("");
        return std::fabs(R - std::sqrt(r2));                  // rear inside (b > a) or outside (b < a): width either way
    }
    return Offtrack(R, v.wheelbase);
}

// a bend of radius R: can the vehicle drive it? (a little slack so 8.0 vs 8.04 is not flagged)
inline bool TooTight(const Vehicle& v, double R) { return R > 0 && R < MinRadius(v) - 0.05; }

// ------------------------------------------------------------------ grade bands

enum Band { Works = 0, Risky = 1, TooSteep = 2 };

// Default grade bands tuned for Dirt Town machines: up to okPct (15%) climbs and brakes comfortably;
// up to maxPct (25%) is steep / at your own risk; over that is too steep.
struct Grades {
    double okPct = 15, maxPct = 25;
};
inline Grades MakeGrades(double okPct, double maxPct) {
    Grades g;
    g.okPct = std::isfinite(okPct) && okPct > 0 ? std::clamp(okPct, 0.5, 100.0) : 15;
    g.maxPct = std::isfinite(maxPct) && maxPct > 0 ? std::clamp(maxPct, 0.5, 100.0) : 25;
    if (g.maxPct < g.okPct) g.maxPct = g.okPct;
    return g;
}
// pct: rise over run in %, either sign (down is as hard as up for a loaded truck's brakes)
inline Band Classify(double pct, const Grades& g) {
    const double a = std::fabs(pct);
    if (!std::isfinite(a)) return TooSteep;
    return a <= g.okPct + 1e-9 ? Works : a <= g.maxPct + 1e-9 ? Risky : TooSteep;
}
inline const char* BandName(Band b) { return b == Works ? "works" : b == Risky ? "at your own risk" : "too steep"; }
inline const char* BandShort(Band b) { return b == Works ? "" : b == Risky ? "RISKY" : "TOO STEEP"; }

// the grade of a leg from (x0, y0, z0) to (x1, y1, z1), in %; false when the leg has no length in plan
inline bool LegGrade(double x0, double y0, double z0, double x1, double y1, double z1, double* pct) {
    const double run = std::hypot(x1 - x0, z1 - z0);
    if (!(run > 0.01)) return false;
    *pct = (y1 - y0) / run * 100;
    return true;
}

// ------------------------------------------------------------------ scale bar

// a round length (1, 2, 5 x 10^n m) no longer than `most` metres, for a scale bar at most that long; 0.1 m at least
inline double ScaleLength(double most) {
    if (!(most > 0) || !std::isfinite(most)) return 1;
    double b = 0.1;
    while (b * 10 <= most && b < 1e7) b *= 10;
    return most >= 5 * b ? 5 * b : most >= 2 * b ? 2 * b : b;
}

// "haul truck: R min 8.9 m, turns in 22.6 m" - one line about the vehicle, for the map
inline std::string Describe(const Vehicle& v) {
    char t[160];
    if (Pivots(v)) snprintf(t, sizeof t, "%s %.1f x %.1f %s: turns on the spot (%.1f %s circle)", v.name, readout::Length(v.length), readout::Length(v.width), readout::Unit(), readout::Length(2 * SweptRadius(v)), readout::Unit());
    else snprintf(t, sizeof t, "%s %.1f x %.1f %s: tightest bend R %.1f %s, turns round in a %.1f %s circle", v.name, readout::Length(v.length), readout::Length(v.width), readout::Unit(),
                  readout::Length(MinRadius(v)), readout::Unit(), readout::Length(2 * SweptRadius(v)), readout::Unit());
    return t;
}

// a bend's check against the vehicle, as one short note: "" (fine, nothing to say), or "R 6.0 under the haul
// truck's 8.9: too tight", or "widen 1.2 m for the haul truck"
inline std::string BendNote(const Vehicle& v, double R) {
    if (!(R > 0)) return "";
    char t[120];
    if (TooTight(v, R)) { snprintf(t, sizeof t, "R %.1f under the %s's %.1f: too tight", readout::Length(R), v.name, readout::Length(MinRadius(v))); return t; }
    const double w = Offtrack(v, R);
    if (std::isfinite(w) && w >= 0.1) { snprintf(t, sizeof t, "widen %.1f %s for the %s", readout::Length(w), readout::Unit(), v.name); return t; }
    return "";
}

}  // namespace turn
