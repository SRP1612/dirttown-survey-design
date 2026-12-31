// Horizontal geometry stays in game metres. North is decreasing game Z.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "project.h"
#include "../src/outline.h"

namespace macsurvey {
namespace geometry_detail {
inline double span(Point a, Point b) {
    return std::hypot(a.x - b.x, a.z - b.z);
}

// Give the shared pad triangulator local coordinates so distant sites do
// not lose small areas to cancellation in the shoelace sum.
inline bool ring(const Project& p, std::vector<double>& x, std::vector<double>& z) {
    if (p.count < 3 || p.count > maxPoints) return false;
    x.reserve(p.count);
    z.reserve(p.count);
    for (int i = 0; i < p.count; ++i) {
        const Point& a = p.points[i];
        if (!std::isfinite(a.x) || !std::isfinite(a.z) ||
            span(a, p.points[(i + 1) % p.count]) < 1e-6) return false;
        x.push_back(a.x - p.points[0].x);
        z.push_back(a.z - p.points[0].z);
    }
    return true;
}
} // namespace geometry_detail

inline bool validBoundary(const Project& p) {
    std::vector<double> x, z;
    return geometry_detail::ring(p, x, z) && outline::Simple(x, z);
}

inline double length(const Project& p) {
    if (p.count < 2 || p.count > maxPoints) return 0;
    double total = 0;
    for (int i = 1; i < p.count; ++i)
        total += geometry_detail::span(p.points[i - 1], p.points[i]);
    if (p.closed) total += geometry_detail::span(p.points[p.count - 1], p.points[0]);
    return total;
}

inline double area(const Project& p) {
    if (!p.closed || p.count < 3 || p.count > maxPoints) return 0;
    double twice = 0;
    const Point a = p.points[0];
    for (int i = 2; i < p.count; ++i) {
        const Point b = p.points[i - 1], c = p.points[i];
        twice += outline::Cross(a.x, a.z, b.x, b.z, c.x, c.z);
    }
    return std::abs(twice) * .5;
}

struct Guidance {
    double east = 0, north = 0, distance = 0;
    int segment = -1;
};

inline Guidance nearest(const Project& p, Point here) {
    Guidance best;
    if (p.count < 2 || p.count > maxPoints) return best;
    const int legs = p.closed ? p.count : p.count - 1;
    for (int i = 0; i < legs; ++i) {
        const Point a = p.points[i], b = p.points[(i + 1) % p.count];
        const double dx = b.x - a.x, dz = b.z - a.z;
        const double squared = dx * dx + dz * dz;
        if (!(squared > 0)) continue;
        const double t = std::clamp(((here.x - a.x) * dx + (here.z - a.z) * dz) / squared, 0., 1.);
        const double east = a.x + t * dx - here.x, north = here.z - (a.z + t * dz);
        const double distance = std::hypot(east, north);
        if (std::isfinite(distance) && (best.segment < 0 || distance < best.distance))
            best = {east, north, distance, i};
    }
    return best;
}

inline bool inside(const Project& p, double x, double z) {
    if (!p.closed || p.count < 3 || p.count > maxPoints) return false;
    const Guidance edge = nearest(p, {x, z, 0});
    if (edge.segment < 0) return false;
    if (edge.distance <= 1e-6) return true; // include the perimeter
    bool in = false;
    for (int i = 0, j = p.count - 1; i < p.count; j = i++) {
        const Point a = p.points[i], b = p.points[j];
        if ((a.z > z) != (b.z > z) && x < a.x + (z - a.z) * (b.x - a.x) / (b.z - a.z))
            in = !in;
    }
    return in;
}

// Integrate a planar pad in bounded batches on the site thread. The footprint
// is exact even for a narrow or concave outline. Heights are sampled estimates.
struct Estimate {
    bool done = false;
    int missing = 0, samples = 0;
    double cut = 0, fill = 0;

    bool begin(const Project& p) {
        *this = {};
        std::vector<double> x, z;
        if (!p.closed || !p.hasDesign || !std::isfinite(p.design) ||
            !std::isfinite(p.eastGrade) || !std::isfinite(p.northGrade) ||
            !geometry_detail::ring(p, x, z)) return false;
        const auto triangles = outline::Triangulate(x, z);
        if (int(triangles.size()) != p.count - 2) return false;
        double wanted = 0;
        for (const auto& t : triangles) {
            const Point a = p.points[t[0]], b = p.points[t[1]], c = p.points[t[2]];
            const double size = .5 * outline::Cross(a.x, a.z, b.x, b.z, c.x, c.z);
            if (!(size > 0) || !std::isfinite(size)) return false;
            // Aim for four readings per square metre. Thin triangles should
            // still sample along their length. Give every triangle a reading.
            using geometry_detail::span;
            const double demand = std::max({4 * size, 2 * span(a, b), 2 * span(b, c), 2 * span(c, a)});
            cells[count++] = {t, size, demand, 0};
            wanted += demand;
        }
        if (!std::isfinite(wanted)) return false;
        const double scale = std::min(1., (4096. - count) / wanted);
        for (int i = 0; i < count; ++i) {
            Cell& cell = cells[i];
            cell.reads = 1 + int(cell.demand * scale);
            total += cell.reads;
        }
        original = p;
        return true;
    }

    double progress() const { return total ? double(samples) / total : 0; }

    template<class Sample>
    void step(const Project& p, Sample sample, int budget) {
        if (done || !total || budget <= 0) return;
        // Never combine samples from two edits, even if point count is unchanged.
        bool changed = !p.closed || !p.hasDesign || p.design != original.design || p.count != original.count ||
                       p.eastGrade != original.eastGrade || p.northGrade != original.northGrade;
        for (int i = 0; !changed && i < p.count; ++i)
            changed = p.points[i].x != original.points[i].x || p.points[i].z != original.points[i].z;
        if (changed) {
            *this = {};
            done = true;
            missing = 1;
            return;
        }
        while (budget-- > 0 && index < count) {
            const Cell& cell = cells[index];
            const auto& t = cell.tri;
            const Point q = centroid(p.points[t[0]], p.points[t[1]], p.points[t[2]], cell.reads, offset);
            double h = 0;
            ++samples;
            if (!sample(q.x, q.z, h) || !std::isfinite(h)) {
                ++missing;
            } else {
                const double volume = (h - designAt(p,q.x,q.z)) * (cell.size / cell.reads);
                double& sum = volume > 0 ? sumCut : sumFill;
                const double next = sum + std::abs(volume);
                if (std::isfinite(next)) sum = next;
                else ++missing;
            }
            if (++offset == cell.reads) {
                ++index;
                offset = 0;
            }
        }
        done = index == count;
        if (done && !missing) {
            cut = sumCut;
            fill = sumFill;
        }
    }

private:
    struct Cell { outline::Tri tri; double size, demand; int reads; };
    Project original{};
    Cell cells[maxPoints - 2]{};
    int count = 0, index = 0, offset = 0, total = 0;
    double sumCut = 0, sumFill = 0;

    // Split the longest edge in proportion to each child's sample count.
    // Each leaf represents exactly 1/n of its parent triangle's area.
    static Point centroid(Point a, Point b, Point c, int n, int which) {
        using geometry_detail::span;
        while (n > 1) {
            const double ab = span(a, b), bc = span(b, c), ac = span(a, c);
            if (bc > ab && bc >= ac) std::swap(a, c);
            else if (ac > ab) std::swap(b, c);
            const int left = n / 2;
            const double t = double(left) / n;
            const Point mid{a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, 0};
            if (which < left) { b = mid; n = left; }
            else { a = mid; n -= left; which -= left; }
        }
        return {(a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3, 0};
    }
};
} // namespace macsurvey
