// Display conversions only. Geometry, edit events, files and thresholds stay metric.
#pragma once
#include <cmath>

namespace readout {

// Set on the frame thread when the mod settings are refreshed.
inline bool standard = false;
// Display preference only. Projects and shares store percent rise and
// the two explicit default settings still store degrees.
inline bool bankPercent = false;
inline double Slope(double pct) {
    return bankPercent ? pct : std::atan(pct / 100.0) * 180.0 / 3.14159265358979323846;
}
inline const char* SlopeUnit() { return bankPercent ? "%" : "\xC2\xB0"; }
inline constexpr double metresPerFoot = 0.3048;
inline double Length(double m) { return standard ? m / metresPerFoot : m; }
inline double Metres(double value) { return standard ? value * metresPerFoot : value; }
inline double WidthStepM() { return standard ? metresPerFoot : 0.5; }
inline const char* Unit() { return standard ? "ft" : "m"; }
inline double Area(double m2) { return standard ? m2 / (metresPerFoot * metresPerFoot) : m2; }
inline const char* AreaUnit() { return standard ? "ft2" : "m2"; }
inline double Small(double cm) { return standard ? cm / 2.54 : cm; }
inline const char* SmallUnit() { return standard ? "in" : "cm"; }
inline constexpr double kmPerMile = 1.609344;
inline double Speed(double kmh) { return standard ? kmh / kmPerMile : kmh; }
inline double Kmh(double value) { return standard ? value * kmPerMile : value; }
inline const char* SpeedUnit() { return standard ? "mph" : "km/h"; }
inline constexpr double cubicYardsPerCubicMetre = 1.0 / (0.9144 * 0.9144 * 0.9144);

} // namespace readout
