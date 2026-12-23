// A vehicle can have a grading edge without any measurable joints. Remember
// the checked setup, never a driver, control name or permission to move.
#pragma once
#include "calibration.h"
#include <span>

namespace vehicle_registration {
using calibration::Model;
using std::string;
using std::string_view;

inline bool Identified(const Model& m) {
    return !m.build.empty() && !m.id.empty() && !m.revision.empty() &&
        m.revision!="missing" && m.revision!="ambiguous" && !m.attachment.empty() &&
        (!m.pinned || m.attachment!="none");
}
inline bool Matches(const Model& m,float width) {
    return Identified(m) && width>.1f && width<=12 &&
        (!m.fixedWidth || std::abs(m.fixedWidth-width)<=.01f);
}
enum class BladeUpdate { Unavailable, Unchanged, Resolve };
inline BladeUpdate CheckBlade(const Model& m,float cached,float live) {
    if (!m.fixedBlade || m.pinned || m.attachment!="none" || !Matches(m,live))
        return BladeUpdate::Unavailable;
    return std::abs(live-cached)<=.01f?BladeUpdate::Unchanged:BladeUpdate::Resolve;
}
inline bool Measured(const Model& m) {
    return std::any_of(m.axes.begin(),m.axes.end(),[](const auto& a){return a.Valid();});
}

// Keep old measurements readable. New registrations bind the profile to the
// observed edge width as well as the game, vehicle revision and mounted tool.
inline string Record(const Model& m,float width) {
    if (!Identified(m)) return {};
    string ranges=Measured(m)?calibration::Encode(m):string{};
    if (m.revision=="stock" || !width) return ranges;
    if (!Matches(m,width)) return {};
    return "SDVEH1 "+m.Key()+"\n"+std::to_string(width)+"\n"+ranges;
}
inline bool Restore(Model& m,float width,string_view data) {
    if (!Identified(m) || data.empty() || data.size()>=65536) return false;
    Model clean=m;
    for (auto& a:clean.axes) {a.Clear();}
    if (data.starts_with("SDVEH1 ")) {
        if (!Matches(m,width) || calibration::Line(data)!="SDVEH1 "+m.Key()) return false;
        auto saved=calibration::Number(calibration::Line(data));
        if (!saved || *saved<=.1 || *saved>12 || std::abs(*saved-width)>.01) return false;
    } else if (width && !Matches(m,width)) return false;
    if (!data.empty() && !calibration::Decode(clean,data)) return false;
    m.axes=std::move(clean.axes);
    return true;
}
inline string Load(Model& m,float width,string_view local,std::span<const string_view> presets) {
    if (Restore(m,width,local)) return "Local";
    for (auto preset:presets) if (Restore(m,width,preset)) return "Reviewed";
    for (auto& a:m.axes) {a.Clear();}
    return {};
}

// A draft must not become the seat's active measurements on Esc or Close.
struct Saved {
    std::vector<calibration::Axis> axes;
    string source;
    void Cancel(Model& m,string& shown) const {
        if (shown!="Draft") return;
        m.axes=axes;
        shown=source;
    }
};

inline const char* Support(bool readable,grade_profile::Mode mode,bool guidance,bool limiter) {
    using grade_profile::Mode;
    if (!readable) return "Unavailable. S&D cannot read a grading edge.";
    if (guidance) return "Guidance only for this seat. Move the tool manually.";
    if (mode==Mode::Limit || limiter) return "Bucket braking only. Dig manually.";
    if (mode==Mode::Full) return "Automatic lift and tilt. Calibration is optional.";
    if (mode==Mode::Elevation) return "Automatic height only. Calibration is optional.";
    return "Guidance only. Move the tool manually.";
}
} // namespace vehicle_registration
