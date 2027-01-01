// Surveyed road shoulders, shared by the world overlay and machine guidance.
#pragma once
#include "bank.h"
#include "eg.h"

namespace road_slope {
struct Settings {
    double cut=0, fill=0, reach=0;
    bool operator==(const Settings&) const = default;
    bool Enabled() const { return reach>0 && (cut>0 || fill>0); }
};
struct Section {
    bank::Edge start{};
    double dx=0, dz=0, rate=0, length=0;
    double projected=0; // see-through only, never used by guidance or volumes
    bool gap=false;     // stopped by a missing survey reading (pad_slope.h)
    bank::Edge At(double d) const {
        return {start.x+dx*d,start.z+dz*d,start.y+rate*d};
    }
};
// Walk outwards as in volumes.h. Stop at the first crossing or missing sample,
// even when the terrain rises again farther out.
template<class Blocked>
inline Section Trace(const eg::Grid& grid, Settings settings, bank::Edge start, double dx, double dz, Blocked blocked, bool project=false) {
    Section s{start,dx,dz};
    float y;
    if (!settings.Enabled() || !grid.Height(start.x,start.z,&y)) return s;
    double gap=y-start.y;
    const double ratio=gap>0 ? settings.cut : settings.fill;
    if (!(ratio>0) || !std::isfinite(gap) || std::abs(gap)<1e-6) return s;
    s.rate=std::copysign(1/ratio,gap);
    while (s.length<settings.reach) {
        const double d=std::min(s.length+.5,settings.reach);
        const auto p=s.At(d);
        if (blocked(p)) break;
        if (!grid.Height(p.x,p.z,&y)) { s.gap=true; break; }
        const double next=y-p.y;
        if (next*s.rate<=0) {
            s.length=std::lerp(s.length,d,gap/(gap-next));
            // Continue the same plane for the visual reference only. Never
            // bridge a gap in the survey, a joined surface or a curve limit.
            if (project) {
                // Three 55 cm dashes at one metre spacing beyond contact.
                const double end=std::min(settings.reach,s.length+2.55);
                s.projected=d;
                while (s.projected<end) {
                    const double at=std::min(s.projected+.5,end);
                    const auto q=s.At(at);
                    if (blocked(q) || !grid.Height(q.x,q.z,&y)) break;
                    s.projected=at;
                }
            }
            break;
        }
        s.length=d;
        gap=next;
    }
    return s;
}
inline Section Trace(const eg::Grid& grid, Settings settings, bank::Edge start, double dx, double dz) {
    return Trace(grid,settings,start,dx,dz,[](const bank::Edge&) { return false; });
}
} // namespace road_slope
