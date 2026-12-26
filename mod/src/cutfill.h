// cutfill.h - the cut / fill colours of the game's own grade grid (G), in one place: green on grade, shades of red
// for cut (ground above the design), shades of blue for fill (ground below). The shade deepens from light just past
// the on-grade band to full colour at kFull and stays there. Tolerance and full depth are the game's look.toml
// [grade] grid_tol (0.03 m) and grid_full (0.3 m) (dev/research/design_surface.md section 4).
//
// dy = ground - design, the same sign as the slip's and the stakes' CUT / FILL: + = CUT, - = FILL, |dy| < kOnGrade
// = ON GRADE. Used by the banked road ribbon in the world (survey_design.cpp DrawBank) and the banked road edges on
// the map (mapview.h), so both show the same colours.
//
// Header only, no game and no ImGui: callers pack Rgb into their own colour type (mapview.h CutFillCol).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace cutfill {

inline constexpr double kOnGrade = 0.03;   // |dy| below this is on grade (green); look.toml grid_tol
inline constexpr double kFull = 0.3;       // |dy| at and past this is full colour; look.toml grid_full

struct Rgb { uint8_t r = 0, g = 0, b = 0; };
inline constexpr Rgb kGrade{60, 200, 80};          // on grade
inline constexpr Rgb kCutLight{255, 160, 140};     // just past on grade, ground a little high
inline constexpr Rgb kCutFull{200, 25, 20};        // kFull or more to cut
inline constexpr Rgb kFillLight{150, 195, 255};    // just past on grade, ground a little low
inline constexpr Rgb kFillFull{25, 70, 215};       // kFull or more to fill
inline constexpr Rgb kUnknown{190, 190, 190};      // no ground there (off the map, a failed read)

// +1 cut, -1 fill, 0 on grade; also 0 when dy is not a number (Colour tells the two apart)
inline int Side(double dy) {
    if (!std::isfinite(dy) || std::fabs(dy) < kOnGrade) return 0;
    return dy > 0 ? 1 : -1;
}

// how deep the shade is: 0 at the edge of the on-grade band, 1 at kFull and past it
inline double Depth(double dy) {
    if (!std::isfinite(dy)) return 0;
    return std::clamp((std::fabs(dy) - kOnGrade) / (kFull - kOnGrade), 0.0, 1.0);
}

inline Rgb Colour(double dy) {
    if (!std::isfinite(dy)) return kUnknown;
    const int s = Side(dy);
    if (s == 0) return kGrade;
    const Rgb a = s > 0 ? kCutLight : kFillLight, b = s > 0 ? kCutFull : kFillFull;
    const double t = Depth(dy);
    auto mix = [t](uint8_t u, uint8_t v) { return uint8_t(std::lround(u + (double(v) - double(u)) * t)); };
    return Rgb{mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}

// Sample the middle of each strip independently. A ridge at the road edge
// must not keep the graded lane red. Bound the work on wide roads.
template<class Point, class Emit>
void Strips(const Point& pl, const Point& pr, const Point& l, const Point& r, Emit emit, int split = 1) {
    const int count = std::clamp(int(std::ceil(std::hypot(l.x-r.x,l.z-r.z)-1e-6)),2,12) * split;
    auto at = [](const Point& a, const Point& b, double t) {
        Point p;
        p.x = a.x + (b.x-a.x)*t;
        p.z = a.z + (b.z-a.z)*t;
        p.y = a.y + (b.y-a.y)*t;
        return p;
    };
    Point a=pl, d=l;
    for (int j=1; j<=count; ++j) {
        const double t=double(j)/count;
        const Point b=at(pl,pr,t), c=at(l,r,t);
        emit(a,b,c,d,at(at(a,b,.5),at(d,c,.5),.5));
        a=b; d=c;
    }
}

// With the depth test on, a tint at design height disappears under any ground left to cut. Lay it on the ground
// there. Fill keeps the design height. The lift clears small bumps between samples.
inline constexpr double kDrapeLift = 0.05;
inline double Drape(double design, double ground) {
    return std::isfinite(ground) ? std::max(design, ground + kDrapeLift) : design;
}

// Cut a triangle or quad at the near plane. depth[i] is point i's distance ahead of the eye. Returns the number of
// points written to out. The plane may cross the outline twice at most: ClipQuad below handles a bent quad.
template<class Point, size_t N>
int ClipNear(const Point (&in)[N], const double (&depth)[N], double nearest, Point (&out)[N + 1]) {
    size_t count = 0;
    auto put = [&](const Point& p) { if (count <= N) out[count] = p; ++count; };
    for (size_t i = 0; i < N; ++i) {
        const size_t j = (i + 1) % N;
        const bool a = depth[i] > nearest, b = depth[j] > nearest;
        if (a) put(in[i]);
        if (a == b) continue;
        const double t = (nearest - depth[i]) / (depth[j] - depth[i]);
        Point p = in[i];
        p.x += (in[j].x - p.x) * t; p.y += (in[j].y - p.y) * t; p.z += (in[j].z - p.z) * t;
        put(p);
    }
    return count <= N + 1 ? int(count) : 0;                    // more than two crossings: draw nothing, never overrun
}

// Cut a quad at the near plane and pass each visible piece to emit(points, count), at most kClipMax points each.
// On uneven ground opposite corners can lie on the same side of the plane with the other two across it. The plane
// then crosses all four edges, so cut the two triangles the quad is drawn as (corners 0 1 2 and 0 2 3) instead.
inline constexpr int kClipMax = 5;
template<class Point, class Emit>
void ClipQuad(const Point (&in)[4], const double (&depth)[4], double nearest, Emit emit) {
    const bool a = depth[0] > nearest, b = depth[1] > nearest, c = depth[2] > nearest, d = depth[3] > nearest;
    auto pass = [&](const Point* p, int n) { if (n >= 3) emit(p, n); };
    if (a != c || b != d || a == b) {
        Point out[kClipMax];
        pass(out, ClipNear(in, depth, nearest, out));
        return;
    }
    for (int k = 1; k <= 2; ++k) {
        const Point half[3] = {in[0], in[k], in[k + 1]};
        const double at[3] = {depth[0], depth[k], depth[k + 1]};
        Point out[4];
        pass(out, ClipNear(half, at, nearest, out));
    }
}

// Cache live ground per 0.1 m spot for at most one refresh interval.
class GroundCache {
public:
    uint64_t every = 250;
    size_t cap = 20000;
    template <class Read>
    double At(double x, double z, uint64_t now, Read&& read) {
        if (!std::isfinite(x) || !std::isfinite(z)) return NAN;
        const uint32_t ix = uint32_t(int32_t(std::lround(x * 10))), iz = uint32_t(int32_t(std::lround(z * 10)));
        const uint64_t key = (uint64_t(ix) << 32) | iz;
        // Neighbouring ribbon strips sample the same corners. Check a small
        // fixed table first, using exactly the same keys and expiry as the map.
        auto& recent = recent_[(ix * 37u + iz * 97u) % recent_.size()];
        if (recent.valid && recent.key == key && Fresh(recent.entry, now)) return recent.entry.y;
        auto it = m_.find(key);
        if (it != m_.end() && Fresh(it->second, now)) {
            recent = {key, it->second, true};
            return it->second.y;
        }
        if (it == m_.end() && m_.size() >= cap) Clear();
        float y = 0;
        const double v = read(float(x), float(z), &y) && std::isfinite(y) ? double(y) : NAN;
        const E entry{v, now};
        m_[key] = entry;
        recent = {key, entry, true};
        return v;
    }
    size_t Size() const { return m_.size(); }
    void Clear() { m_.clear(); recent_.fill({}); }
private:
    struct E { double y; uint64_t at; };
    bool Fresh(const E& e, uint64_t now) const { return now >= e.at && now - e.at < every; }
    struct Recent { uint64_t key; E entry; bool valid; };
    std::unordered_map<uint64_t, E> m_;
    std::array<Recent, 64> recent_{};
};

}  // namespace cutfill
