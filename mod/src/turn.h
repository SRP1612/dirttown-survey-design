// turn.h - design vehicles and road guidance ("AutoTURN lite", PLAN.md; issue #12 "sense of scale"): a few machine
// presets (wheelbase, width, length, steer angle), the tightest bend each can drive, how far its rear wheels cut
// inside a bend (offtracking), the circle it needs to turn round in, grade bands (works / at your own risk / too
// steep), and a round scale-bar length for a zoom. Plain maths, no game and no ImGui: tests/turn_test.cpp.
//
// THE PRESET NUMBERS ARE PLACEHOLDERS. Nobody has measured the game's machines yet (TESTING.md "Design vehicle"):
// they are typical real-world sizes. The player can override each one in the settings, and the grade bands are
// settings too.
#pragma once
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
    bool articulated = false;    // steers by bending in the middle (wheel loader): both axles follow one circle
};

// PLACEHOLDERS (to measure in game; see TESTING.md). Typical real machines of the kind.
inline constexpr int kPresets = 5;
inline const Vehicle kPreset[kPresets] = {
    {"haul truck", 4.5, 3.5, 9.0, 32, false},   // rigid off-road hauler
    {"dump truck", 4.0, 2.5, 7.5, 38, false},   // road tipper
    {"loader",     3.2, 2.7, 7.5, 40, true},    // wheel loader, articulated
    {"excavator",  3.6, 3.0, 4.5,  0, false},   // tracks: turns on the spot (length = track length)
    {"pickup",     3.3, 2.0, 5.5, 35, false},   // the player's ute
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
    return v;
}

inline bool Pivots(const Vehicle& v) { return !(v.steer > 0.5); }   // tracks: turns on the spot

// the radius the middle of the rear axle (rigid) or of both axles (articulated) runs on at full lock
inline double AxleRadius(const Vehicle& v) {
    if (Pivots(v)) return 0;
    const double a = std::clamp(v.steer, 1.0, 89.0) * kPi / 180;
    return v.articulated ? (v.wheelbase / 2) / std::tan(a / 2) : v.wheelbase / std::tan(a);
}

// the tightest centreline radius the vehicle can drive: R_min = L / tan(steer) + T / 2 (PLAN.md step 1; articulated:
// (L / 2) / tan(steer / 2) + T / 2), the outer
// rear wheel's path at full lock. 0 for a machine that turns on the spot: any bend works.
inline double MinRadius(const Vehicle& v) { return Pivots(v) ? 0 : AxleRadius(v) + v.width / 2; }

// the circle the whole machine sweeps turning at full lock (outer front corner), as a radius about the turn centre.
// Front overhang taken as half of (length - wheelbase). Turning on the spot: half the diagonal.
inline double SweptRadius(const Vehicle& v) {
    if (Pivots(v)) return 0.5 * std::hypot(v.length, v.width);
    const double r = AxleRadius(v), over = std::max(0.0, (v.length - v.wheelbase) / 2);
    // outer front corner ahead of the radial line it is measured from: rigid, the rear axle's line (the front corner is
    // wheelbase + overhang ahead of it); articulated, the front axle itself lies on a radial line, so only the overhang
    const double ahead = v.articulated ? over : v.wheelbase + over;
    return std::hypot(r + v.width / 2, ahead);
}

// offtracking on a bend of centreline radius R: the rear axle runs R - sqrt(R^2 - L^2) inside the front (PLAN.md
// step 2): the extra road width the bend needs. Articulated (both axles on one circle) and pivoting machines: 0.
// R not above L (a bend the machine cannot drive): NaN.
inline double Offtrack(double R, double L) {
    if (!(R > 0) || !(L >= 0)) return std::nan("");
    if (R <= L) return std::nan("");
    return R - std::sqrt(R * R - L * L);
}
inline double Offtrack(const Vehicle& v, double R) {
    if (Pivots(v) || v.articulated) return R > 0 ? 0.0 : std::nan("");
    return Offtrack(R, v.wheelbase);
}

// a bend of radius R: can the vehicle drive it? (a little slack so 8.0 vs 8.04 is not flagged)
inline bool TooTight(const Vehicle& v, double R) { return R > 0 && R < MinRadius(v) - 0.05; }

// ------------------------------------------------------------------ grade bands

enum Band { Works = 0, Risky = 1, TooSteep = 2 };

// PLACEHOLDERS (to confirm in game): up to okPct a loaded machine climbs and brakes fine; up to maxPct it may, at
// your own risk; over that it will not.
struct Grades {
    double okPct = 10, maxPct = 15;
};
inline Grades MakeGrades(double okPct, double maxPct) {
    Grades g;
    g.okPct = std::isfinite(okPct) && okPct > 0 ? std::clamp(okPct, 0.5, 100.0) : 10;
    g.maxPct = std::isfinite(maxPct) && maxPct > 0 ? std::clamp(maxPct, 0.5, 100.0) : 15;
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
    if (Pivots(v)) snprintf(t, sizeof t, "%s %.1f x %.1f m: turns on the spot (%.1f m circle)", v.name, v.length, v.width, 2 * SweptRadius(v));
    else snprintf(t, sizeof t, "%s %.1f x %.1f m: tightest bend R %.1f m, turns round in a %.1f m circle", v.name, v.length, v.width,
                  MinRadius(v), 2 * SweptRadius(v));
    return t;
}

// a bend's check against the vehicle, as one short note: "" (fine, nothing to say), or "R 6.0 under the haul
// truck's 8.9: too tight", or "widen 1.2 m for the haul truck"
inline std::string BendNote(const Vehicle& v, double R) {
    if (!(R > 0)) return "";
    char t[120];
    if (TooTight(v, R)) { snprintf(t, sizeof t, "R %.1f under the %s's %.1f: too tight", R, v.name, MinRadius(v)); return t; }
    const double w = Offtrack(v, R);
    if (std::isfinite(w) && w >= 0.1) { snprintf(t, sizeof t, "widen %.1f m for the %s", w, v.name); return t; }
    return "";
}

}  // namespace turn
