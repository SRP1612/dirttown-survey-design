// settings_spec.h - pure validation, clamping, metadata, and onboarding / binding hints
// for survey_design's in-game settings. Header-only; never touches game memory, files, or ImGui.
#pragma once
#include "messages.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace settings_spec {

inline constexpr double kRecommendedRoadWidthMinM = 1.0;
inline constexpr double kMinRoadWidthM = 0.01;
inline constexpr double kMaxRoadWidthM = 25.0;
// a leg's left and right widths from the survey line: the whole road still fits its usual limits
inline bool ValidSideWidths(double left, double right) {
    return std::isfinite(left) && std::isfinite(right) && left >= kMinRoadWidthM - 1e-9 &&
           right >= kMinRoadWidthM - 1e-9 && left + right <= kMaxRoadWidthM + 1e-9;
}

inline const char* RoadWidthWarning(double width) {
    if (width < kRecommendedRoadWidthMinM) return "Below the recommended minimum of 1 m.";
    return nullptr;
}

// Current values of all settings editable from the map UI (read-only snapshot passed via MapInput).
struct Values {
    // Units & HUD
    std::string bankUnits = "degrees";
    std::string readoutUnits = "metric";
    std::string volumeUnits = "auto";
    std::string language = "en";
    std::string hudCorner = "top left";
    bool worldSideSlopes = true;
    bool minimapLines = true;
    double editStep = 0.1;
    int undoSteps = 50;

    // Roads & banking
    double roadHalfWidth = 4.0;          // grading / cut-fill half-width
    double roadWidthM = 6.0;             // banked road width
    bool roadCurves = true;
    double curveRadius = 15.0;
    double curveStickSpacing = 5.0;
    std::string trackTarget = "under blade"; // or the selection alone
    bool bladesFollowCurves = true;      // experimental; on by default since loop roads (Wave 5)
    std::string excavatorLimiter = "hard";
    double coverageWaitS = 5;            // seconds tracking waits for lost blade coverage (5..60)
    double offPlaneToleranceM = 0.15;    // OFF PLANE indicator tolerance in metres (0.02..2.0, default 0.15)
    double holdHandoverCm = 15;          // stock dozer: Hold Grade takes over within this distance (0 = off, 5..50)
    double loaderCaptureCm = 60.96;
    double bankAngleDeg = 0.0;
    double bankMaxDeg = 4.5739;          // display angle for the original 8% cap
    double designSpeedKmh = 0.0;
    double gradeRadius = 30.0;
    double gradeLength = 6.0;
    double bankRunoffM = 20.0;
    double bankRunoffOnTangent = 1.0;
    bool bankAutoTransition = true;      // smoothly ramp flat road into banked curves (off = abrupt at PC)

    // Slopes & pad trimming
    double cutSlope = 2.0;
    double fillSlope = 2.0;
    double slopeReachM = 15.0;
    double padMaxEdgeM = 0.0;            // 0 = off, else 2..1000

    // Grades & vehicle
    double gradeOkPercent = 15.0;
    double gradeMaxPercent = 25.0;
    std::string designVehicle = "haul truck";
};

struct ValidationResult {
    bool ok = false;
    bool clamped = false;
    std::string normalizedValue;
    std::string message;
};

struct NumericRange {
    double low = 0, high = 0, step = 0;
    int decimals = 0;
};

struct SettingMeta {
    const char* name;
    const char* label;
    const char* group;
    const char* unit;
    const char* help;
    bool experimental;
    const char* shortcut = nullptr;
    NumericRange range{};
};

inline constexpr const char* kHudCorners[4] = {"top left", "top right", "bottom left", "bottom right"};
inline constexpr const char* kBankUnits[] = {"degrees", "percent"};
inline constexpr const char* kReadoutUnits[] = {"metric", "standard"};
inline constexpr const char* kVolumeUnits[] = {"auto", "m3", "yd3"};
inline constexpr const char* kDesignVehicles[6] = {"haul truck", "dump truck", "loader", "excavator", "pickup", "dozer"};

inline constexpr const char* kGroups[] = {
    "Tracking & Bucket Limiter", "Units & HUD", "Roads & Curves", "Banking",
    "Slopes & Pad trimming", "Grades & Vehicle"
};

inline constexpr SettingMeta kSettings[] = {
    {"bank units", "Crown & bank units", "Units & HUD", "", "Choose degrees or percent rise for crown and banking. Switching units leaves the road unchanged.", false},
    {"readout units", "Readout units", "Units & HUD", "", "Metric (m, cm, m2, km/h) or standard (ft, in, ft2, mph) across all saves. Files stay metric.", false},
    {"volume units", "Volume units", "Units & HUD", "", "Auto follows readout units (metric m3, standard yd3). Choose m3 or yd3 to override.", false},
    {"language", "Language (pilot)", "Units & HUD", "", "en = English. zh-CN = Simplified Chinese. de = Deutsch (German). Both translations are previews. Missing text or glyphs use English.", false},
    {"world side slopes", "Side slopes", "Units & HUD", "", "Show road side slopes in World. Hiding them keeps machine guidance, contours and quantities active.", false},
    {"minimap lines", "Minimap lines", "Units & HUD", "", "Show road lines and pad outlines on the survey slip. Hidden map elements stay hidden.", false},
    {"hud corner", "HUD corner", "Units & HUD", "", "Corner of the screen for the survey slip.", false},
    {"edit step", "Edit step", "Units & HUD", "m", "Raise / lower step in metres (0.02..5.0, snapped to 0.02 m).", false, nullptr, {0.02, 5, 0.02, 2}},
    {"undo steps", "Max undo steps (1-500)", "Units & HUD", "", "Press Enter to apply. Lowering this limit drops the oldest undo and redo steps for both sources.", false},

    {"road half width", "Grading half-width", "Roads & Curves", "m", "Distance either side of road centreline counted as on-road for cut / fill grading (0.5..50 m).", false, nullptr, {0.5, 50, 0, 2}},
    {"road width m", "Roadway width (m)", "Roads & Curves", "m", "Full width for the drawn road edges, automatic bank runoff and Bake bank. Maximum 25 m.", false, nullptr, {kMinRoadWidthM, kMaxRoadWidthM, 0.01, 2}},
    {"road curves", "Road curves", "Roads & Curves", "", "Show circular curve alignments and rings on 3+ stick roads (on / off).", false},
    {"curve radius", "Default curve radius", "Roads & Curves", "m", "Starting radius for new road bends (2..1000 m).", false, nullptr, {2, 1000, 0, 2}},
    {"curve stick spacing", "Curve stick spacing", "Roads & Curves", "m", "Spacing between numbered curve rings (1..100 m).", false, nullptr, {1, 100, 0, 2}},
    {"blades follow curves", "S&D tracking", "Tracking & Bucket Limiter", "", "Allow independent S&D blade control. Use Tracking to start on the road or pad that Track target chooses. On the stock dozer, game Hold Grade can stay on.", true, "follow curves"},
    {"track target", "Track target", "Tracking & Bucket Limiter", "", "Under blade prefers your selection while on it and follows the only matching S&D road at a shared end. Selected only stays on your selection.", false},
    {"excavator limiter", "Bucket limiter", "Tracking & Bucket Limiter", "", "Hard brakes earlier for bulk digging. Soft allows more travel for feathering. Off shows clearance without braking. Arm S&D tracking with the stock digging bucket or a supported fixed bucket.", true, "cycle limiter"},
    {"coverage wait s", "Coverage wait", "Tracking & Bucket Limiter", "s", "Seconds S&D tracking waits for the blade to return to the design (5 to 60, default 5). Tracking then resumes by itself, so keep it short unless you need time to turn.", false},
    {"off plane tolerance m", "Off-plane tolerance", "Tracking & Bucket Limiter", "m", "Warning threshold for OFF PLANE (0.02..2.0 m, default 0.15). This does not change bucket braking.", false, nullptr, {0.02, 2, 0.01, 2}},
    {"hold grade handover cm", "Hold Grade handover", "Tracking & Bucket Limiter", "", "Stock dozer with S&D tracking and game Hold Grade both on. When the blade leaves the S&D surface or you turn tracking off, Hold Grade takes over only if its surface is this close. S&D takes the blade back the same way. Otherwise, or with Off, Hold Grade is released. Separate from off-plane tolerance.", true},
    {"loader capture cm", "Loader capture height", "Tracking & Bucket Limiter", "", "Hold the bucket steady above grade to engage Hold Grade. Choose 5 to 30 cm, 2 ft (61 cm, default) or 3 ft (91 cm). Rearm after changing the height.", true},
    {"bank angle deg", "Default bank (deg)", "Banking", "deg", "Bank angle with design speed off. Enter 0 to 45 degrees.", false},
    {"bank max deg", "Max auto bank (deg)", "Banking", "deg", "Maximum bank from design speed. Enter 0 to 45 degrees.", false},
    {"design speed kmh", "Design speed", "Banking", "km/h", "Target speed for automatic bend banking (0 = off, up to 200 km/h).", false, nullptr, {0, 200, 0, 1}},
    {"grade radius m", "Grade radius", "Roads & Curves", "m", "Approximate vertical radius for S&D surfaces. Larger values soften crests and dips. 0 to 200 m, 0 disables smoothing.", false, nullptr, {0, 200, 0, 1}},
    {"grade length m", "Max grade length", "Roads & Curves", "m", "Maximum total transition length. Short segments reduce it automatically. 0 to 30 m, 0 disables smoothing.", false, nullptr, {0, 30, 0, 1}},
    {"bank auto transition", "Smooth bank entry", "Banking", "", "Automatically ramp flat road smoothly into banked curves (on) or start bank abruptly at the curve (off).", false},
    {"bank runoff m", "Bank runoff", "Banking", "m", "Minimum transition length from level to full bank (0 = auto from bank & width, up to 500 m).", false, nullptr, {0, 500, 0, 1}},
    {"bank runoff on tangent", "Runoff on tangent", "Banking", "", "Share of bank runoff placed on the straight before PC / after PT (0..1).", false},

    {"cut slope", "Cut slope", "Slopes & Pad trimming", "run:rise", "Side slope up to ground in cut (0 = off, 0..20).", false},
    {"fill slope", "Fill slope", "Slopes & Pad trimming", "run:rise", "Side slope down to ground in fill (0 = off, 0..20).", false},
    {"slope reach m", "Slope reach", "Slopes & Pad trimming", "m", "Maximum horizontal distance side slopes extend past edges (0..100 m).", false, nullptr, {0, 100, 0, 1}},
    {"pad max edge m", "Pad max edge", "Slopes & Pad trimming", "m", "Drop pad triangles with any plan edge longer than this (0 = off, or 2..1000 m). A pad that follows its drawn outline is not trimmed.", false, nullptr, {2, 1000, 0, 1}},

    {"grade ok percent", "Grade OK limit", "Grades & Vehicle", "%", "Grades up to this % show green (0.5..100 %).", false},
    {"grade max percent", "Grade max limit", "Grades & Vehicle", "%", "Grades up to this % show amber; steeper show red (0.5..100 %, >= Grade OK).", false},
    {"design vehicle", "Design vehicle", "Grades & Vehicle", "", "Machine for the footprint, turning circle and bend checks. Lists stock machines and your loaded vehicle mods.", false},
};

// Fixed choices for a setting the UI shows as a toggle / dropdown instead of a text field.
// count == 0: free (numeric) entry. isBool: the choices are "on" / "off".
struct Choices {
    const char* const* items = nullptr;
    int count = 0;
    bool isBool = false;
};
inline constexpr const char* kTrackTargets[] = {"under blade","selected"};
inline constexpr const char* kExcavatorLimiters[] = {"off","soft","hard"};
inline constexpr const char* kHandovers[] = {"off","5","10","15","20","25","30","35","40","45","50"};
inline constexpr const char* kLoaderCapture[] = {"5","10","15","20","25","30","60.96","91.44"};
inline constexpr const char* kOnOff[2] = {"on", "off"};

inline Choices ChoicesFor(const char* name) {
    if (!strcmp(name, "track target")) return {kTrackTargets,2,false};
    if (!strcmp(name, "excavator limiter")) return {kExcavatorLimiters,3,false};
    if (!strcmp(name, "hold grade handover cm")) return {kHandovers,11,false};
    if (!strcmp(name, "loader capture cm")) return {kLoaderCapture,8,false};
    if (!strcmp(name, "bank units")) return {kBankUnits, 2, false};
    if (!strcmp(name, "readout units")) return {kReadoutUnits, 2, false};
    if (!strcmp(name, "language")) return {l10n::codes, l10n::count, false};
    if (!strcmp(name, "volume units")) return {kVolumeUnits, 3, false};
    if (!strcmp(name, "hud corner")) return {kHudCorners, 4, false};
    if (!strcmp(name, "design vehicle")) return {kDesignVehicles, 6, false};
    if (!strcmp(name, "world side slopes") || !strcmp(name, "minimap lines") || !strcmp(name, "road curves") || !strcmp(name, "blades follow curves") || !strcmp(name, "bank auto transition")) return {kOnOff, 2, true};
    return {};
}

inline std::string TrimLower(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) a++;
    while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
    std::string out;
    out.reserve(b - a);
    for (size_t i = a; i < b; i++) out.push_back((char)std::tolower((unsigned char)s[i]));
    return out;
}

// Configuration may have come from an older or hand-edited INI.
inline int LanguageIndex(const std::string& code) {
    const auto value = TrimLower(code);
    for (int i = 0; i < l10n::count; ++i)
        if (value == TrimLower(l10n::codes[i])) return i;
    return -1;
}

inline std::string FormatNum(double v, int maxDecimals = 4) {
    if (std::fabs(v) < 1e-9) v = 0.0;
    char buf[64];
    snprintf(buf, sizeof buf, "%.*f", maxDecimals, v);
    std::string s(buf);
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0" || s.empty()) s = "0";
    return s;
}
// Widths travel as metric text. A foot is 0.3048 m, so rounding each edit to centimetres accumulates drift.
inline std::string WidthValue(double metres) { return FormatNum(metres, 9); }

// Anything but an explicit "selected" keeps the default.
inline bool TrackUnderBlade(const std::string& value) { return TrimLower(value) != "selected"; }

inline bool ParseNumber(const std::string& raw, double* out) {
    const std::string s = TrimLower(raw);
    if (s.empty()) return false;
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (!end || end == s.c_str() || *end != '\0') return false;
    if (!std::isfinite(v)) return false;
    *out = v;
    return true;
}

inline bool HostDesignGroup(const std::string& group) {
    return group=="Banking" || group=="Roads & Curves" || group=="Slopes & Pad trimming";
}
inline const SettingMeta* FindSpec(const std::string& name) {
    const std::string key = TrimLower(name);
    for (const auto& m : kSettings)
        if (key == m.name) return &m;
    return nullptr;
}

inline bool IsExperimentalFeature(const std::string& featureName) {
    const std::string key = TrimLower(featureName);
    if (key == "blades follow curves" || key == "bake bank to pad") return true;
    const SettingMeta* m = FindSpec(key);
    return m && m->experimental;
}

inline std::string ExperimentalBadge(const std::string& featureName) {
    return IsExperimentalFeature(featureName) ? "[Experimental]" : "";
}

inline std::string CurrentValueString(const std::string& name, const Values& cur) {
    const std::string key = TrimLower(name);
    if (key == "bank units") return cur.bankUnits;
    if (key == "readout units") return cur.readoutUnits;
    if (key == "volume units") return cur.volumeUnits;
    if (key == "language") return cur.language;
    if (key == "hud corner") return cur.hudCorner;
    if (key == "world side slopes") return cur.worldSideSlopes ? "on" : "off";
    if (key == "minimap lines") return cur.minimapLines ? "on" : "off";
    if (key == "edit step") return FormatNum(cur.editStep, 2);
    if (key == "undo steps") return std::to_string(cur.undoSteps);
    if (key == "road half width") return FormatNum(cur.roadHalfWidth, 2);
    if (key == "road width m") return WidthValue(cur.roadWidthM);
    if (key == "road curves") return cur.roadCurves ? "on" : "off";
    if (key == "curve radius") return FormatNum(cur.curveRadius, 2);
    if (key == "curve stick spacing") return FormatNum(cur.curveStickSpacing, 2);
    if (key == "blades follow curves") return cur.bladesFollowCurves ? "on" : "off";
    if (key == "track target") return cur.trackTarget;
    if (key == "excavator limiter") return cur.excavatorLimiter;
    if (key == "coverage wait s") return FormatNum(cur.coverageWaitS);
    if (key == "off plane tolerance m") return FormatNum(cur.offPlaneToleranceM, 2);
    if (key == "hold grade handover cm") return cur.holdHandoverCm > 0 ? FormatNum(cur.holdHandoverCm, 0) : "off";
    if (key == "loader capture cm") return FormatNum(cur.loaderCaptureCm, 2);
    if (key == "bank angle deg") return FormatNum(cur.bankAngleDeg);
    if (key == "bank max deg") return FormatNum(cur.bankMaxDeg);
    if (key == "design speed kmh") return FormatNum(cur.designSpeedKmh, 1);
    if (key == "grade radius m") return FormatNum(cur.gradeRadius, 1);
    if (key == "grade length m") return FormatNum(cur.gradeLength, 1);
    if (key == "bank auto transition") return cur.bankAutoTransition ? "on" : "off";
    if (key == "bank runoff m") return FormatNum(cur.bankRunoffM, 1);
    if (key == "bank runoff on tangent") return FormatNum(cur.bankRunoffOnTangent, 2);
    if (key == "cut slope") return FormatNum(cur.cutSlope, 2);
    if (key == "fill slope") return FormatNum(cur.fillSlope, 2);
    if (key == "slope reach m") return FormatNum(cur.slopeReachM, 1);
    if (key == "pad max edge m") return FormatNum(cur.padMaxEdgeM, 1);
    if (key == "grade ok percent") return FormatNum(cur.gradeOkPercent, 1);
    if (key == "grade max percent") return FormatNum(cur.gradeMaxPercent, 1);
    if (key == "design vehicle") return cur.designVehicle;
    return "";
}

inline ValidationResult ValidateSetting(const std::string& name, const std::string& value, const Values& current = Values{}) {
    ValidationResult res;
    const std::string key = TrimLower(name);
    const SettingMeta* meta = FindSpec(key);
    if (!meta) {
        res.ok = false;
        res.message = "Setting refused: unknown setting \"" + name + "\"";
        return res;
    }

    const std::string val = TrimLower(value);
    const std::string kept = CurrentValueString(key, current);

    auto reject = [&](const std::string& reason) {
        res.ok = false;
        res.clamped = false;
        res.normalizedValue = kept;
        res.message = std::string(meta->name) + ": " + reason + " (kept " + kept + ")";
        return res;
    };

    auto parseBool = [&](bool* out) -> bool {
        if (val == "on" || val == "true" || val == "yes" || val == "1") { *out = true; return true; }
        if (val == "off" || val == "false" || val == "no" || val == "0") { *out = false; return true; }
        return false;
    };

    auto numericRange = [&](double lo, double hi, double snapStep, int decimals) -> ValidationResult {
        double v = 0;
        if (!ParseNumber(val, &v)) return reject("expected a number");
        const double raw = v;
        bool wasClamped = false;
        if (v < lo) { v = lo; wasClamped = true; }
        if (v > hi) { v = hi; wasClamped = true; }
        if (snapStep > 0) {
            const double snapped = std::round(v / snapStep) * snapStep;
            const double clampedSnap = std::clamp(snapped, lo, hi);
            if (std::fabs(clampedSnap - raw) > 1e-6) wasClamped = true;
            v = clampedSnap;
        }
        res.ok = true;
        res.clamped = wasClamped;
        res.normalizedValue = FormatNum(v, decimals);
        if (wasClamped)
            res.message = std::string(meta->name) + " clamped to " + res.normalizedValue + " (allowed " + FormatNum(lo, decimals) + ".." + FormatNum(hi, decimals) + ")";
        return res;
    };

    // Units & HUD
    if (key == "bank units") {
        if (val != "degrees" && val != "percent") return reject("expected degrees or percent");
        res.ok = true; res.normalizedValue = val; return res;
    }
    if (key == "readout units") {
        if (val == "metric" || val == "standard") {
            res.ok = true; res.normalizedValue = val; return res;
        }
        return reject("expected metric or standard");
    }
    if (key == "language") {
        const int index = LanguageIndex(val);
        if (index < 0) return reject("unsupported language");
        res.ok = true; res.normalizedValue = l10n::codes[index]; return res;
    }
    if (key == "volume units") {
        if (val == "auto" || val == "m3" || val == "yd3") {
            res.ok = true; res.normalizedValue = val; return res;
        }
        return reject("expected auto, m3 or yd3");
    }
    if (key == "hud corner") {
        for (const char* c : kHudCorners)
            if (val == c) { res.ok = true; res.normalizedValue = c; return res; }
        return reject("expected top left, top right, bottom left or bottom right");
    }
    if (key == "undo steps") return numericRange(1.0, 500.0, 1.0, 0);

    // Roads & banking
    if (key == "road width m") {
        double width = 0;
        if (!ParseNumber(val, &width)) return reject("expected a number");
        if (width < kMinRoadWidthM) return reject("enter a width of at least 0.01 m");
        res.ok = true;
        if (width > kMaxRoadWidthM) {
            res.clamped = true;
            res.normalizedValue = FormatNum(kMaxRoadWidthM, 2);
            res.message = "Roadway width limited to " + res.normalizedValue + " m.";
            return res;
        }
        res.normalizedValue = WidthValue(width);
        if (const char* warning = RoadWidthWarning(width))
            res.message = "Roadway width set to " + res.normalizedValue + " m. " + warning;
        return res;
    }
    if (key == "world side slopes" || key == "minimap lines" || key == "road curves" || key == "blades follow curves" || key == "bank auto transition") {
        bool b = false;
        if (!parseBool(&b)) return reject("expected on or off");
        res.ok = true; res.normalizedValue = b ? "on" : "off"; return res;
    }
    if (key == "track target") {
        if (val!="under blade" && val!="selected") return reject("expected under blade or selected");
        res.ok=true; res.normalizedValue=val; return res;
    }
    if (key == "excavator limiter") {
        if (val!="hard" && val!="soft" && val!="off") return reject("expected off, soft or hard");
        res.ok=true; res.normalizedValue=val; return res;
    }
    if (key == "coverage wait s") return numericRange(5, 60, 1, 0);
    if (key == "loader capture cm") {
        double cm = 0;
        if (!ParseNumber(val, &cm)) return reject("expected a number");
        // Snap to the nearest menu choice, including the exact 2 ft and 3 ft heights.
        if (cm < (30 + 60.96)/2) return numericRange(5, 30, 5, 0);
        const double height = cm < (60.96 + 91.44)/2 ? 60.96 : 91.44;
        res.ok = true;
        res.clamped = std::fabs(cm-height) > 1e-6;
        res.normalizedValue = FormatNum(height, 2);
        if (res.clamped) res.message = "Loader capture height set to " + res.normalizedValue + " cm.";
        return res;
    }
    if (key == "hold grade handover cm") {
        double cm = 0;
        if (val == "off" || (ParseNumber(val, &cm) && cm == 0)) { res.ok = true; res.normalizedValue = "off"; return res; }
        return numericRange(5, 50, 1, 0);
    }
    if (key == "bank angle deg" || key == "bank max deg") return numericRange(0.0, 45.0, 0.0, 4);
    if (key == "bank runoff on tangent") return numericRange(0.0, 1.0, 0.0, 2);

    // Slopes & pad trimming
    if (key == "cut slope") return numericRange(0.0, 20.0, 0.0, 2);
    if (key == "fill slope") return numericRange(0.0, 20.0, 0.0, 2);
    if (key == "pad max edge m") {
        double v = 0;
        if (!ParseNumber(val, &v)) return reject("expected 0 or 2..1000");
        bool wasClamped = false;
        if (v < 0.0) { v = 0.0; wasClamped = true; }
        else if (v > 0.0 && v < meta->range.low) { v = meta->range.low; wasClamped = true; }
        else if (v > meta->range.high) { v = meta->range.high; wasClamped = true; }
        res.ok = true;
        res.clamped = wasClamped;
        res.normalizedValue = FormatNum(v, 1);
        if (wasClamped) res.message = "pad max edge m clamped to " + res.normalizedValue + " (allowed 0 or 2..1000)";
        return res;
    }
    if (meta->range.high > 0) {
        const auto& range = meta->range;
        return numericRange(range.low, range.high, range.step, range.decimals);
    }

    // Grades & vehicle
    if (key == "grade ok percent") return numericRange(0.5, 100.0, 0.0, 1);
    if (key == "grade max percent") {
        const double floorPct = std::clamp(current.gradeOkPercent, 0.5, 100.0);
        return numericRange(floorPct, 100.0, 0.0, 1);
    }
    if (key == "design vehicle") {
        if (val.size() == 1 && val[0] >= '1' && val[0] <= '6') { res.ok = true; res.normalizedValue = kDesignVehicles[val[0] - '1']; return res; }
        for (const char* v : kDesignVehicles)
            if (val == v) { res.ok = true; res.normalizedValue = v; return res; }
        // A scanned mod vehicle. Keep its ID as the mod spells it. The map says when that mod is not loaded.
        if (val.starts_with("mod:") && val.size() > 4 && val.size() < 164 &&
            val.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-.", 4) == val.npos) {
            res.ok = true; res.normalizedValue = "mod:" + value.substr(value.find(':') + 1, val.size() - 4);
            return res;
        }
        return reject("expected haul truck, dump truck, loader, excavator, pickup, dozer or mod: and a loaded vehicle's ID");
    }

    return reject("unsupported setting");
}

inline double LoaderCaptureCm(const std::string& saved) {
    const auto result = ValidateSetting("loader capture cm", saved);
    double cm = 0;
    return result.ok && ParseNumber(result.normalizedValue, &cm) ? cm : Values{}.loaderCaptureCm;
}

// The saved distance in centimetres, 0 for Off. Unreadable text keeps the default.
inline double HandoverCm(const std::string& saved) {
    const auto result = ValidateSetting("hold grade handover cm", saved);
    double cm = 0;
    return !result.ok ? Values{}.holdHandoverCm : ParseNumber(result.normalizedValue, &cm) ? cm : 0;
}

// ------------------------------------------------------------------ onboarding & binding hints

struct KeyBindings {
    std::string keyMap, keyUndo, keyRamp;
};

// Returns true if a key binding name refers to a Numpad key (e.g. "Numpad9", "Ctrl+Numpad4", "Num0", "Num.").
inline bool NeedsNumLockWarning(const std::string& binding) {
    const std::string s = TrimLower(binding);
    if (s.find("numpad") != std::string::npos) return true;
    size_t pos = 0;
    while ((pos = s.find("num", pos)) != std::string::npos) {
        const bool startOk = (pos == 0) || !std::isalnum((unsigned char)s[pos - 1]);
        const size_t after = pos + 3;
        if (startOk && after < s.size()) {
            const char c = s[after];
            if ((c >= '0' && c <= '9') || c == '.' || c == '/' || c == '*' || c == '+' || c == '-')
                return true;
        }
        pos = after;
    }
    return false;
}

// The key bindings the slip's Num Lock warning checks (every binding that defaults to a numpad key in mod.toml).
inline constexpr const char* kNumLockBindings[] = {
    "next stake", "previous stake", "next colour", "nearest stake", "clear selection", "raise stake",
    "lower stake", "level colour", "grade road", "move stake here", "snap to curve", "snap to edge", "curve radius up",
    "curve radius down", "curve bank up", "curve bank down", "place curve sticks", "loop road", "loop stick later",
    "bake bank to pad", "delete stake", "type height"};

// Returns true when Num Lock is off AND at least one active binding uses a Numpad key.
inline bool NeedsNumLockWarning(bool numLockOn, const std::vector<std::string>& bindings) {
    if (numLockOn) return false;
    for (const auto& b : bindings)
        if (NeedsNumLockWarning(b)) return true;
    return false;
}

inline std::string SlipFooter(const std::string& keyMap, const std::string& keyKeys) {
    const std::string m = keyMap.empty() ? "unbound" : keyMap;
    const std::string k = keyKeys.empty() ? "unbound" : keyKeys;
    return "Map: " + m + "   Keys: " + k;
}

inline std::string SlipMapDetailsText() {
    return "More details on the S&D map";
}

inline std::string NumLockWarningText() {
    return "NUM LOCK OFF (numpad keys inactive)";
}

enum class MapMode { View, Edit, MoveAll, Vehicle };

inline std::string OnboardingTip(MapMode mode, const KeyBindings& keys) {
    const std::string undo = keys.keyUndo.empty() || TrimLower(keys.keyUndo) == "none" ? "Ctrl+Z" : keys.keyUndo;
    const std::string ramp = keys.keyRamp.empty() || TrimLower(keys.keyRamp) == "none" ? "Apply ramp" : keys.keyRamp;
    const std::string mapK = keys.keyMap.empty() || TrimLower(keys.keyMap) == "none" ? "" : ", " + keys.keyMap + " toggles map";
    switch (mode) {
    case MapMode::Edit:
        return "EDIT: drag to move (Shift snaps to curve ring), Alt+drag moves all, right-click adds, middle-click or Delete removes. " + (TrimLower(undo) == "ctrl+z" ? undo : undo + " / Ctrl+Z") + " undoes.";
    case MapMode::MoveAll:
        return "MOVE ALL: drag anywhere to move the whole design (heights kept). Right-click or Esc cancels. " + undo + " undoes.";
    case MapMode::Vehicle:
        return "VEHICLE: Shift+right-click pins or releases, right-click outside Edit releases or hides, Ctrl+wheel turns, Ctrl+right-click aligns to road.";
    case MapMode::View:
    default:
        return "Drag to pan, wheel to zoom, click to select, Ctrl+click to toggle, right-click for menu. Shift+drag a box left to add or right to replace. " + ramp + " grades the road" + mapK + ".";
    }
}

}  // namespace settings_spec
