// Pure road profile calculations. Ground callbacks are supplied by the caller.
#pragma once
#include "stakeout.h"
#include <functional>
#include <limits>
namespace profile {
using Ground = std::function<bool(float, float, float*)>;
struct Sample { double chain = 0, x = 0, z = 0, proposed = 0, original = 0, current = 0; bool hasOriginal = false, hasCurrent = false; double CutFill() const { return current - proposed; } };
struct Stick { uint32_t id = 0; double chain = 0, height = 0; };
struct Road { std::vector<Sample> samples; std::vector<Stick> sticks; std::vector<double> grades; };
inline Road Build(const stake::Feature& feature, const Ground& original, const Ground& current, double spacing = 2) {
    Road out;
    if (feature.pad || feature.pts.empty()) return out;
    if (!(spacing > 0) || !std::isfinite(spacing)) spacing = 2;
    double chain = 0;
    auto add = [&](double x, double z, double y, double s) {
        Sample p; p.x = x; p.z = z; p.proposed = y; p.chain = s; float h = 0;
        if (original && original(float(x), float(z), &h) && std::isfinite(h)) { p.original = h; p.hasOriginal = true; }
        if (current && current(float(x), float(z), &h) && std::isfinite(h)) { p.current = h; p.hasCurrent = true; }
        out.samples.push_back(p);
    };
    const auto& first = feature.pts.front(); add(first.x, first.z, first.y, 0); out.sticks.push_back({first.id, 0, first.y});
    for (size_t i = 1; i < feature.pts.size(); ++i) {
        const auto& a = feature.pts[i-1]; const auto& b = feature.pts[i];
        const double length = std::hypot(b.x-a.x, b.z-a.z);
        out.grades.push_back(length > 0 ? 100 * (b.y-a.y)/length : 0);
        const size_t count = size_t(std::max(1.0, std::ceil(length / spacing)));
        for (size_t j = 1; j <= count; ++j) { const double t = double(j)/count; add(a.x+(b.x-a.x)*t, a.z+(b.z-a.z)*t, a.y+(b.y-a.y)*t, chain+length*t); }
        chain += length; out.sticks.push_back({b.id, chain, b.y});
    }
    if (feature.closed && feature.pts.size() > 2) {           // a loop road (loop.h): on round its closing leg to the first stick again
        const auto& a = feature.pts.back(); const auto& b = feature.pts.front();
        const double length = std::hypot(b.x-a.x, b.z-a.z);
        out.grades.push_back(length > 0 ? 100 * (b.y-a.y)/length : 0);
        const size_t count = size_t(std::max(1.0, std::ceil(length / spacing)));
        for (size_t j = 1; j <= count; ++j) { const double t = double(j)/count; add(a.x+(b.x-a.x)*t, a.z+(b.z-a.z)*t, a.y+(b.y-a.y)*t, chain+length*t); }
        chain += length; out.sticks.push_back({b.id, chain, b.y});
    }
    return out;
}
// a ramp stretch's span on the chart (chainage of its FROM and TO sticks); the first match of each: a loop's profile
// lists stick 1 again at its end (the closing leg), and a stretch runs in stick order from R1, at chainage 0 (#8)
inline bool StretchSpan(const Road& road, uint32_t fromId, uint32_t toId, double* x0, double* x1) {
    *x0 = *x1 = -1;
    for (const auto& q : road.sticks) { if (q.id == fromId && *x0 < 0) *x0 = q.chain; if (q.id == toId && *x1 < 0) *x1 = q.chain; }
    return *x0 >= 0 && *x1 >= 0;
}
inline double ChainAt(double x, double left, double right, double length) { return right > left ? std::clamp((x-left)/(right-left), 0.0, 1.0)*length : 0; }
inline size_t NearestStick(const Road& road, double chain) { size_t best = size_t(-1); double d = std::numeric_limits<double>::infinity(); for (size_t i=0;i<road.sticks.size();++i) { double n=std::fabs(road.sticks[i].chain-chain); if (n<d) {d=n; best=i;} } return best; }
}
