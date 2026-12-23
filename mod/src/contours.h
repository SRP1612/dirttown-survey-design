// contours.h - contour lines from a regular height grid (marching squares). Pure C++: no game, no ImGui.
//
//   y[j * w + i] is the height at (x0 + i * cell, z0 + j * cell), for i < w, j < h (w x h samples, not cells).
//   Contours are at every multiple of `interval`; `index` marks every indexEvery-th one (level a multiple of
//   interval * indexEvery; indexEvery < 1 marks none).
//   A NaN (or infinite) sample is a hole: the up to four cells touching it give no segments.
//   A sample on a level (within a tiny epsilon) counts as just above it, so a contour never splits or doubles at a
//   vertex and a flat grid gives nothing.
//   A saddle cell is decided by the bilinear surface's saddle value (the asymptotic decider), so contours of
//   different levels in one cell never cross.
// The segments come unordered (not chained into polylines).
#pragma once
#include <cmath>
#include <vector>

namespace contour {

struct Seg { float x0, z0, x1, z1; float level; bool index; };

inline std::vector<Seg> Trace(const float* y, int w, int h, double x0, double z0, double cell, double interval, double indexEvery = 5) {
    std::vector<Seg> out;
    if (!y || w < 2 || h < 2 || !(cell > 0) || !(interval > 0) || !std::isfinite(x0) || !std::isfinite(z0)) return out;
    const double eps = interval * 1e-5 > 1e-6 ? interval * 1e-5 : 1e-6;
    const long long every = indexEvery >= 1 ? std::llround(indexEvery) : 0;
    const double tiny = cell * cell * 1e-6;                        // drop segments shorter than a thousandth of a cell
    for (int j = 0; j + 1 < h; j++) {
        for (int i = 0; i + 1 < w; i++) {
            // corners: a (i, j), b (i+1, j), c (i+1, j+1), d (i, j+1)
            const size_t at = size_t(j) * size_t(w) + size_t(i);
            const double v[4] = {y[at], y[at + 1], y[at + w + 1], y[at + w]};
            if (!std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2]) || !std::isfinite(v[3])) continue;
            double lo = v[0], hi = v[0];
            for (int k = 1; k < 4; k++) { if (v[k] < lo) lo = v[k]; if (v[k] > hi) hi = v[k]; }
            const double first = std::ceil((lo - eps) / interval), last = std::floor((hi + eps) / interval);
            if (!(last >= first) || last - first > 4096 || std::fabs(first) > 1e12) continue;
            const double cx = x0 + i * cell, cz = z0 + j * cell;
            for (long long n = (long long)first; n <= (long long)last; n++) {
                const double level = double(n) * interval;
                double d[4];
                int mask = 0;
                for (int k = 0; k < 4; k++) {
                    d[k] = v[k] - level;
                    if (std::fabs(d[k]) < eps) d[k] = eps;         // on the level: just above it
                    if (d[k] > 0) mask |= 1 << k;
                }
                if (mask == 0 || mask == 15) continue;
                // edges: 0 = a-b, 1 = b-c, 2 = d-c, 3 = a-d; each interpolated from the same end in both its cells
                auto cross = [&](int edge, double* px, double* pz) {
                    switch (edge) {
                    case 0: *px = cx + cell * (d[0] / (d[0] - d[1])); *pz = cz; break;
                    case 1: *px = cx + cell; *pz = cz + cell * (d[1] / (d[1] - d[2])); break;
                    case 2: *px = cx + cell * (d[3] / (d[3] - d[2])); *pz = cz + cell; break;
                    default: *px = cx; *pz = cz + cell * (d[0] / (d[0] - d[3])); break;
                    }
                };
                auto add = [&](int e1, int e2) {
                    double ax, az, bx, bz;
                    cross(e1, &ax, &az); cross(e2, &bx, &bz);
                    if ((ax - bx) * (ax - bx) + (az - bz) * (az - bz) < tiny) return;
                    out.push_back({float(ax), float(az), float(bx), float(bz), float(level), every > 0 && n % every == 0});
                };
                switch (mask) {
                case 1: case 14: add(3, 0); break;
                case 2: case 13: add(0, 1); break;
                case 3: case 12: add(3, 1); break;
                case 4: case 11: add(1, 2); break;
                case 6: case 9: add(0, 2); break;
                case 7: case 8: add(2, 3); break;
                case 5: case 10: {
                    // saddle value (da dc - db dd) / (da + dc - db - dd): the denominator is > 0 for mask 5, < 0 for 10
                    const double s = d[0] * d[2] - d[1] * d[3];
                    const bool centreAbove = mask == 5 ? s > 0 : s < 0;
                    // the corners on the centre's other side are cut off on their own
                    const bool cutBD = (mask == 5) == centreAbove;
                    if (cutBD) { add(0, 1); add(2, 3); }
                    else { add(3, 0); add(1, 2); }
                    break;
                }
                }
            }
        }
    }
    return out;
}

// Existing-ground display only. A flat site exactly on an index elevation can
// show a heavy outline around even a millimetre of settlement. Ignore a whole
// connected dip only if every surrounding sample is on that same level.
// Never round a slope, bridge a hole or change the survey grid.
inline std::vector<Seg> GroundTrace(const float* y, int w, int h, double x0, double z0, double cell, double interval) {
    if (!y || w < 3 || h < 3 || !(interval >= 0.1) || !std::isfinite(interval))
        return Trace(y, w, h, x0, z0, cell, interval);
    constexpr double maxDip = 0.005;  // below half a centimetre
    const double eps = interval * 1e-5;
    const size_t count = size_t(w) * h;
    std::vector<unsigned char> seen;
    std::vector<size_t> dip;
    std::vector<float> display;
    for (size_t i = 0; i < count; ++i) {
        if (!std::isfinite(y[i]) || (!seen.empty() && seen[i])) continue;
        const double level = std::ceil(y[i] / interval) * interval;
        if (level - y[i] < eps || level - y[i] >= maxDip) continue;
        if (seen.empty()) seen.resize(count);
        dip.clear();
        dip.push_back(i);
        seen[i] = 1;
        bool enclosed = true;
        for (size_t k = 0; k < dip.size(); ++k) {
            const size_t p = dip[k];
            const int x = int(p % w), z = int(p / w);
            for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx) {
                if (x + dx < 0 || x + dx >= w || z + dz < 0 || z + dz >= h) {
                    enclosed = false;
                    continue;
                }
                const size_t n = size_t(z + dz) * w + (x + dx);
                const double depth = level - y[n];
                if (std::fabs(depth) < eps) continue;
                if (!std::isfinite(depth) || depth < 0 || depth >= maxDip) enclosed = false;
                else if (!seen[n]) { seen[n] = 1; dip.push_back(n); }
            }
        }
        if (!enclosed) continue;
        if (display.empty()) display.assign(y, y + count);
        for (size_t p : dip) display[p] = float(level);
    }
    return Trace(display.empty() ? y : display.data(), w, h, x0, z0, cell, interval);
}

}  // namespace contour
