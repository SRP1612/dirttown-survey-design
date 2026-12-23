// Portable evidence for one whole Game stakes road or pad in a host F8 capture.
#pragma once
#include "design_sync.h"
#include "evidence.h"
#include "owners.h"

namespace crew_measurement {

inline std::string Json(uint64_t site, uint64_t fingerprint, const std::string& code, uint64_t revision,
                        int64_t startedMs, double tolerance, const vol::FeatureReport& row) {
    constexpr uint64_t maxSafe = (1ull << 53) - 1;
    if (!site || !fingerprint || !design_sync::ValidCode(code) || !revision ||
        startedMs <= 0 || uint64_t(startedMs) > maxSafe ||
        row.colour < 0 || row.colour >= 8 ||
        row.cells <= row.missing || row.cells > maxSafe || row.onGrade > row.cells - row.missing ||
        row.missingBand > maxSafe || row.clipped > maxSafe ||
        !std::isfinite(tolerance) || tolerance < 0.01 || tolerance > 0.50)
        return {};
    for (const double value : {row.maxFootprintError, row.cut, row.fill})
        if (!std::isfinite(value) || value < 0) return {};
    if ((row.onGrade == row.cells - row.missing) != (row.maxFootprintError <= tolerance))
        return {};

    const char* colour = owners::kGroup[row.colour];
    return evidence::Object{}.Add("schema", "dirt-town.crew-measurement.v2")
        .Add("site", design_sync::Hex(site)).Add("design", code)
        .Add("element", std::string(row.pad ? "pad:" : "road:") + colour)
        .Add("limits", "whole")
        .Add("fingerprint", design_sync::Hex(fingerprint)).Add("revision", "r" + std::to_string(revision))
        .Add("colour", colour).Add("source", "remaining").Add("started_ms", startedMs)
        .Add("cells", row.cells).Add("missing", row.missing).Add("on_grade", row.onGrade)
        .Add("missing_band", row.missingBand).Add("clipped", row.clipped)
        .Add("tolerance_m", tolerance).Add("max_error_m", row.maxFootprintError)
        .Add("cut_m3", row.cut).Add("fill_m3", row.fill).Json();
}

} // namespace crew_measurement
