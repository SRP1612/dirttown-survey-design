// Pure road profile calculations. Ground callbacks are supplied by the caller.
#pragma once
#include "stakeout.h"
#include "bank.h"
#include <functional>
#include <limits>
namespace profile {
using Ground = std::function<bool(float, float, float*)>;
struct Sample { double chain = 0, x = 0, z = 0, proposed = 0, original = 0, current = 0; bool hasOriginal = false, hasCurrent = false; double CutFill() const { return current - proposed; } };
struct Stick { uint32_t id = 0; double chain = 0, height = 0; };
struct Road { std::vector<Sample> samples; std::vector<Stick> sticks; std::vector<double> grades; double start = 0; };   // start: the surface's station at chainage 0 (a loop: stick 1's)
// the station of (x, z) on one piece of the centreline (clamped to the piece) and its distance from it
inline void OnEl(const bank::El& e, double x, double z, double* st, double* d) {
    double fx, fz;
    if (!e.arc) {
        const double u = std::clamp((x - e.ax) * e.tx + (z - e.az) * e.tz, 0.0, e.len);
        fx = e.ax + e.tx * u; fz = e.az + e.tz * u; *st = e.s0 + u;
    } else {
        double phi = std::remainder(e.turn * (std::atan2(z - e.cz, x - e.cx) - e.a0), 2 * align::kPi), tx, tz;
        if (phi < 0 || phi > e.delta) {                           // off the arc: the nearer end
            double x0, z0, x1, z1;
            bank::ArcAt(e, 0, &x0, &z0, &tx, &tz); bank::ArcAt(e, e.delta, &x1, &z1, &tx, &tz);
            phi = std::hypot(x - x0, z - z0) <= std::hypot(x - x1, z - z1) ? 0 : e.delta;
        }
        bank::ArcAt(e, phi, &fx, &fz, &tx, &tz); *st = e.s0 + e.R * phi;
    }
    *d = std::hypot(x - fx, z - fz);
}
// Along the road's curved centreline (bank::Surface, as volumes and the overlay use): chainage is arc length, each
// stick sits at the station nearest it (a bend's stick: the middle of its arc), heights along arcs are the
// surface's. An open road's chart is the whole surface (chainage = station: a tie to another road comes before
// stick 1 / after the last); a loop starts at stick 1 (chainage 0) and goes round to it again at its length.
// Sticks are found in road order, each among the few pieces after the previous one's (a stick is at most a line
// and an arc on), so a road that passes near itself keeps its order.
inline Road BuildOn(const stake::Feature& feature, const bank::Surface& surf, const Ground& original, const Ground& current, double spacing) {
    Road out;
    const auto& el = surf.el;
    const size_t n = el.size();
    const bool loop = feature.closed && surf.closed && feature.pts.size() > 2;
    std::vector<double> st;
    size_t from = 0;
    for (size_t k = 0; k < feature.pts.size(); ++k) {
        const auto& q = feature.pts[k];
        double best = std::numeric_limits<double>::infinity(), bs = 0; size_t bi = from;
        const size_t span = k == 0 && loop ? n : std::min(loop ? n : n - from, size_t(4));   // stick 1 of a loop: anywhere round it
        for (size_t j = 0; j < span; ++j) {
            const size_t i = (from + j) % n;
            double s1, d; OnEl(el[i], q.x, q.z, &s1, &d);
            if (d < best - 1e-9) { best = d; bs = s1; bi = i; }
        }
        st.push_back(bs); from = bi;
    }
    const double total = surf.total, s1 = st.front();
    std::vector<double> chain(st.size());
    for (size_t k = 0; k < st.size(); ++k) {
        double c = loop ? std::fmod(st[k] - s1 + 2 * total, total) : st[k];
        if (k > 0 && c < chain[k - 1]) c = chain[k - 1];          // never backwards
        chain[k] = c;
    }
    const double length = total;
    const double base = out.start = loop ? s1 : 0;
    auto add = [&](double c) {
        double x, z, y, tx, tz, sAt = base + c;
        if (loop) sAt = std::fmod(sAt, total);
        if (!bank::At(surf, sAt, &x, &z, &y, &tx, &tz)) return;
        Sample p; p.x = x; p.z = z; p.proposed = y; p.chain = c; float h = 0;
        if (original && original(float(x), float(z), &h) && std::isfinite(h)) { p.original = h; p.hasOriginal = true; }
        if (current && current(float(x), float(z), &h) && std::isfinite(h)) { p.current = h; p.hasCurrent = true; }
        out.samples.push_back(p);
    };
    const size_t count = size_t(std::max(1.0, std::ceil(length / spacing)));
    for (size_t j = 0; j <= count; ++j) add(length * double(j) / count);
    for (size_t k = 0; k < feature.pts.size(); ++k) {
        const auto& q = feature.pts[k];
        out.sticks.push_back({q.id, chain[k], q.y});
        if (k > 0) { const double L = chain[k] - chain[k - 1]; out.grades.push_back(L > 0 ? 100 * (q.y - feature.pts[k - 1].y) / L : 0); }
    }
    if (loop) {                                                   // round to stick 1 again
        const auto& a = feature.pts.back(); const auto& b = feature.pts.front();
        const double L = total - chain.back();
        out.grades.push_back(L > 0 ? 100 * (b.y - a.y) / L : 0);
        out.sticks.push_back({b.id, total, b.y});
    }
    return out;
}
// surf: the road's curved centreline when road curves are on (else null, or one with no pieces): chainage along it;
// without one, straight legs from stick to stick
inline Road Build(const stake::Feature& feature, const Ground& original, const Ground& current, double spacing = 2,
                  const bank::Surface* surf = nullptr) {
    Road out;
    if (feature.pad || feature.pts.empty()) return out;
    if (!(spacing > 0) || !std::isfinite(spacing)) spacing = 2;
    if (surf && !surf->el.empty() && surf->total > 0 && feature.pts.size() >= 2) return BuildOn(feature, *surf, original, current, spacing);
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
