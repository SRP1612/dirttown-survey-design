#pragma once
#include "geometry.h"
#include "../src/readout.h"
#include "imgui.h"

namespace macsurvey {

struct RoadReading {
    int segment = -1;
    double station = 0, offset = 0, grade = 0, elevation = 0;
    bool within = false;
};

inline double stationAt(const Project& p, int index) {
    if (index < 1 || index >= p.count || p.count > maxPoints) return 0;
    double station = 0;
    for (int i = 0; i < index; ++i)
        station += geometry_detail::span(p.points[i], p.points[i+1]);
    return station;
}

namespace road_detail {
inline bool enabled(const Project& p) {
    return p.road && !p.closed && p.count >= 2 && p.count <= maxPoints &&
           std::isfinite(p.roadWidth) && p.roadWidth > 0;
}

// At a corner the two offset edges meet at a common cross section. For
// hairpins or legs too short to fit the joins, show square ends instead of
// letting an inside edge run backwards or an outside edge form a spike.
inline double join(const Project& p, int i) {
    if (i <= 0 || i+1 >= p.count) return 0;
    const auto &a = p.points[i-1], &b = p.points[i], &c = p.points[i+1];
    const double u = geometry_detail::span(a,b), v = geometry_detail::span(b,c);
    if (!(u > 0 && v > 0)) return 0;
    const double ax = (b.x-a.x)/u, az = (b.z-a.z)/u;
    const double bx = (c.x-b.x)/v, bz = (c.z-b.z)/v;
    const double dot = ax*bx + az*bz;
    if (dot < -.8660254037844386) return 0; // over 150 degrees
    const double tangent = (ax*bz - az*bx) / (1 + dot);
    return std::abs(tangent)*p.roadWidth < std::min(u,v) ? tangent : 0;
}

struct Leg {
    const Point &a, &b;
    double len, tx, tz, start, end;
    Leg(const Project& p, int i) : a(p.points[i]), b(p.points[i+1]),
        len(geometry_detail::span(a,b)), tx(len > 0 ? (b.x-a.x)/len : 0),
        tz(len > 0 ? (b.z-a.z)/len : 0), start(join(p,i)), end(-join(p,i+1)) {}

    // Facing along the chain, right is +X when travelling north (-Z).
    Point at(double along, double right) const {
        return {a.x + tx*along - tz*right, a.z + tz*along + tx*right, 0};
    }
};

// A 1/2/5 progression in the display units. At most 256 ticks across
// the entire route even at full zoom or with extreme project coordinates.
inline double tickStep(double total, double scale) {
    const double want = readout::Length(std::max(36./scale, total/256.));
    const double base = std::pow(10., std::floor(std::log10(want)));
    const double factor = want <= base ? 1 : want <= 2*base ? 2 : want <= 5*base ? 5 : 10;
    return readout::Metres(base * factor);
}
} // namespace road_detail

inline RoadReading roadReading(const Project& p, Point here) {
    if (!road_detail::enabled(p)) return {};
    RoadReading best;
    double station = 0, distance = 0;
    for (int i = 0; i+1 < p.count; ++i) {
        const road_detail::Leg leg(p,i);
        if (!(leg.len > 0)) continue;
        const double x = here.x - leg.a.x, z = here.z - leg.a.z;
        const double along = x*leg.tx + z*leg.tz, offset = z*leg.tx - x*leg.tz;
        const double s = std::clamp(along, 0., leg.len);
        const double d = std::hypot(along-s, offset);
        const bool within = std::abs(offset) <= .5*p.roadWidth + 1e-9 &&
                            along >= leg.start*offset - 1e-9 && along <= leg.len + leg.end*offset + 1e-9;
        // At the outside of a turn both centreline projections can fall on
        // the same corner. Prefer the leg whose drawn section covers us.
        if (std::isfinite(d) && (best.segment < 0 || (within && !best.within) ||
                                (within == best.within && d < distance))) {
            const double rise = leg.b.ground - leg.a.ground;
            best = {i, station + s, offset, 100*rise/leg.len,
                    leg.a.ground + rise*(s/leg.len), within};
            distance = d;
        }
        station += leg.len;
    }
    return best;
}

template<class View>
inline void drawRoad(ImDrawList* draw, const View& view, ImVec2 centre, const Project& p) {
    if (!road_detail::enabled(p) || !(view.scale > 0)) return;
    constexpr ImU32 edge = IM_COL32(255, 214, 147, 216);
    constexpr ImU32 deck = IM_COL32(238, 196, 126, 48);
    const double half = .5*p.roadWidth;
    const double interval = road_detail::tickStep(stationAt(p,p.count-1), view.scale);
    double station = 0;
    int tick = 1;
    // The survey polyline is drawn above this layer as the centreline.
    for (int i = 0; i+1 < p.count; ++i) {
        const road_detail::Leg leg(p,i);
        if (!(leg.len > 0)) continue;
        const auto screen = [&](double s, double d) { return view.screen(leg.at(s,d),centre); };
        const ImVec2 a = screen(-leg.start*half,-half), b = screen(leg.len-leg.end*half,-half);
        const ImVec2 c = screen(leg.len+leg.end*half,half), d = screen(leg.start*half,half);
        draw->AddQuadFilled(a,b,c,d,deck);
        draw->AddLine(a,b,edge,1.5f);
        draw->AddLine(d,c,edge,1.5f);
        if (!i) draw->AddLine(a,d,edge);
        if (i+2 == p.count) draw->AddLine(b,c,edge);
        while (tick <= 256 && tick*interval < station + leg.len) {
            const double s = tick*interval - station;
            const double arm = (tick % 5 == 0 ? 7. : 4.) / view.scale;
            if (std::min(s,leg.len-s)*view.scale > 8)
                draw->AddLine(screen(s,-arm),screen(s,arm),edge,1.5f);
            ++tick;
        }
        station += leg.len;
    }
}
} // namespace macsurvey
