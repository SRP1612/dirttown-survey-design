// road_strip.h - an open road as a pad with an explicit, possibly concave perimeter.
// A crowned road also has a row of points along the crown, after the perimeter: ring counts the perimeter.
// Only adjacent cross-sections share triangles. Do not pass this pad through ShapePad.
#pragma once
#include "bake.h"
#include <limits>

namespace road_strip {

inline double Turn(const stake::P& a, const stake::P& b, const stake::P& c) {
    return (b.x-a.x)*(c.z-a.z) - (b.z-a.z)*(c.x-a.x);
}

// Crossing, touching or overlapping non-neighbouring edges would give a point
// multiple possible elevations. Sweep boxes along the longer map dimension.
inline bool SelfIntersects(const std::vector<stake::P>& p) {
    if (p.empty()) return false;
    auto [west,east] = std::minmax_element(p.begin(), p.end(), [](const auto& a, const auto& b) { return a.x < b.x; });
    auto [north,south] = std::minmax_element(p.begin(), p.end(), [](const auto& a, const auto& b) { return a.z < b.z; });
    const bool alongX = east->x - west->x >= south->z - north->z;
    auto axis = [alongX](const auto& v) { return alongX ? v.x : v.z; };
    auto other = [alongX](const auto& v) { return alongX ? v.z : v.x; };
    struct Edge { size_t i, j; double lo, hi; };
    std::vector<Edge> edges;
    edges.reserve(p.size());
    for (size_t i = 0; i < p.size(); ++i) {
        const size_t j = (i+1) % p.size();
        edges.push_back({i, j, std::min(axis(p[i]), axis(p[j])), std::max(axis(p[i]), axis(p[j]))});
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.lo < b.lo; });
    auto side = [](double t) { return (t > 1e-9) - (t < -1e-9); };
    for (size_t i = 0; i < edges.size(); ++i) {
        const auto& u = edges[i];
        const auto &a = p[u.i], &b = p[u.j];
        for (size_t j = i+1; j < edges.size() && edges[j].lo <= u.hi + 1e-9; ++j) {
            const auto& v = edges[j];
            if (u.i == v.j || u.j == v.i) continue;
            const auto &c = p[v.i], &d = p[v.j];
            if (std::min(other(a),other(b)) > std::max(other(c),other(d)) + 1e-9 ||
                std::min(other(c),other(d)) > std::max(other(a),other(b)) + 1e-9) continue;
            if (side(Turn(a,b,c))*side(Turn(a,b,d)) <= 0 &&
                side(Turn(c,d,a))*side(Turn(c,d,b)) <= 0) return true;
        }
    }
    return false;
}

// A crown point for every pair, in increasing station order after the perimeter.
inline bool Crowned(const stake::Feature& pad) {
    return pad.ring && pad.ring < pad.pts.size() && pad.ring%2 == 0 && pad.pts.size() == pad.ring/2*3;
}

// Right edge in increasing station order, then left edge in reverse, then any
// crown row. This ordering and ring reconstruct the triangles after project reload.
inline bool Mesh(stake::Feature* pad, std::string* error, std::vector<stake::P>* fault = nullptr) {
    auto fail = [&](const char* why) { if (error) *error = why; return false; };
    const bool crowned = pad && Crowned(*pad);
    if (!pad || pad->pts.size() < 4 || (!crowned && pad->pts.size()%2) || (crowned && pad->ring < 4) ||
        pad->pts.size() > size_t((std::numeric_limits<int>::max)()))
        return fail("A road strip needs at least two complete pairs of points");
    const auto& p = pad->pts;
    for (const auto& q : p)
        if (!std::isfinite(q.x) || !std::isfinite(q.z) || !std::isfinite(q.y))
            return fail("Invalid road edge coordinate");
    const int n = int(crowned ? pad->ring : p.size());
    std::vector<std::array<int,3>> triangles;
    triangles.reserve(crowned ? 2*(n-2) : n-2);
    auto quad = [&](int a, int b, int c, int d) {
        // Each quad must face forward on both sides, including at mitres.
        if (!(Turn(p[a],p[b],p[c]) > 1e-9 && Turn(p[b],p[c],p[d]) > 1e-9 &&
              Turn(p[c],p[d],p[a]) > 1e-9 && Turn(p[d],p[a],p[b]) > 1e-9)) {
            if (fault) *fault = {p[a],p[b],p[c],p[d]};
            return false;
        }
        triangles.push_back({a,b,c});
        triangles.push_back({a,c,d});
        return true;
    };
    for (int i = 0; i+1 < n/2; ++i) {
        const int a = i, b = i+1, c = n-2-i, d = n-1-i;
        // One quad across the road, or one per lane with the crown between them.
        if (!(crowned ? quad(a,b,n+i+1,n+i) && quad(n+i,n+i+1,c,d) : quad(a,b,c,d)))
            return fail("Road edges fold or collapse. Narrow the road, ease the bend or bake a shorter section.");
    }
    if (crowned ? SelfIntersects(std::vector<stake::P>(p.begin(),p.begin()+n)) : SelfIntersects(p)) return fail("Road strip intersects itself");
    pad->pad = pad->shapedPad = true;
    pad->ring = size_t(n);
    pad->tri = std::move(triangles);
    pad->cut.clear();
    pad->trimmedTop = {};
    pad->padEdgeLimit = 0;
    if (error) error->clear();
    return true;
}

// The station of control point i. On a circular bend it is the middle of that arc.
inline double ControlStation(const align::Alignment& a, const bank::Surface& s, size_t i) {
    if (i>=a.pts.size()) return -1;
    if (!i) return s.roadStart;
    if (i+1==a.pts.size()) return s.roadEnd>0 ? s.roadEnd : s.total;
    for (const auto& c : s.cv) if (c.bend==i-1) return (c.sPC+c.sPT)*.5;
    for (const auto& e : s.el) if (e.endBend==i-1) return e.s0+e.len;
    return -1;
}

inline bool SectionRange(const align::Alignment& a, const bank::Surface& s, uint32_t from, uint32_t to,
                         double& lo, double& hi) {
    if (!from || !to || from == to || a.closed || s.closed || a.pts.size()<2) return false;
    auto station = [&](uint32_t id) -> double {
        size_t i = 0;
        while (i<a.pts.size() && a.pts[i].id!=id) ++i;
        return ControlStation(a,s,i);
    };
    lo=station(from); hi=station(to);
    if (lo>hi) std::swap(lo,hi);
    return lo>=s.roadStart && hi>lo && hi<=(s.roadEnd>0 ? s.roadEnd : s.total);
}

// Clip the original fit, including its bank runoff, width and vertical curves.
inline bool Section(const align::Alignment& a, bank::Surface& s, uint32_t from, uint32_t to) {
    double lo, hi;
    if (!SectionRange(a,s,from,to,lo,hi)) return false;
    s.roadStart=lo; s.roadEnd=hi;
    return true;
}

// Geometry only. The caller assigns the project area, name and stable IDs.
// Failed builds leave the destination unchanged.
inline bool Build(const bank::Surface& s, double width, stake::Feature* out, std::string* error,
                  std::vector<stake::P>* fault = nullptr) {
    if (fault) fault->clear();
    auto fail = [&](const char* why) { if (error) *error = why; return false; };
    if (s.closed) return fail("Open the loop before baking this road.");
    if (!out || s.el.empty()) return fail("Select an open road for the strip");
    const double lo = s.roadStart, hi = s.roadEnd == 0 ? s.total : s.roadEnd;
    if (!std::isfinite(s.total) || !(lo >= 0 && lo < hi && hi <= s.total))
        return fail("Invalid road extent");
    if (!std::isfinite(width) || width <= 0) return fail("Invalid road width");
    double prev = -1;
    for (auto [at,w,shift] : s.widths) {
        if (!(at >= 0 && at <= s.total && at > prev && w > 0 && std::isfinite(w) && bank::ValidSides({w,shift})))
            return fail("Invalid road width transition");
        prev = at;
    }
    // Reuse the bank/runoff sampler. Restore exact control stations even
    // when the native baker's spacing margin would discard a close pair.
    auto stations = bake::Stations(s, width, lo, hi, 0);
    auto add = [&](double at) { if (at >= lo && at <= hi) stations.push_back(at); };
    add(lo); add(hi);
    for (const auto& e : s.el) add(e.s0);
    for (const auto& w : s.widths) add(w.first);
    for (const auto& c : s.cv) {
        add(c.sPC); add(c.sPT);
        if (c.e > 0) { add(c.sLevelIn); add(c.sFullIn); add(c.sFullOut); add(c.sLevelOut); }
    }
    bake::CrownStations(s, add);
    bake::FallStations(s,width,add);
    if (!bake::GradeStations(s, [&](double st, bool) { add(st); })) return fail("Invalid vertical curve");
    std::sort(stations.begin(), stations.end());
    size_t kept = 0;
    for (double at : stations)
        if (!kept || at - stations[kept-1] > 1e-8) stations[kept++] = at;
    stations.resize(kept);
    stations.back() = hi;

    stake::Feature pad;
    const size_t ring = pad.ring = 2 * stations.size();
    pad.pts.resize(s.Ridge() ? ring + stations.size() : ring);
    for (size_t i = 0; i < stations.size(); ++i) {
        bank::Edge l, r;
        if (!bake::EdgePair(s, stations[i], width/2, &l, &r)) return fail("Cannot sample road edges");
        pad.pts[i] = {r.x, r.z, r.y};
        pad.pts[ring-1-i] = {l.x, l.z, l.y};
        if (s.Ridge()) {
            double x, z, y, tx, tz;
            if (!bank::At(s, stations[i], &x, &z, &y, &tx, &tz)) return fail("Cannot sample road edges");
            pad.pts[ring+i] = {x, z, y};                      // the lanes meet on the survey line, at its height
        }
    }
    if (!Mesh(&pad, error, fault)) return false;
    *out = std::move(pad);
    return true;
}

struct FitFailure {
    size_t required = 0; // only known when an entire chain fits
    size_t first = 0;
    bool left = false;
    bool bank = false;   // the bank changes too fast here for the stake spacing
    std::vector<stake::P> close;
};

// The game splits each quad along a diagonal. When the cross-slope rise differs
// by D between two pairs, a triangle's centroid is D/9 off the design.
constexpr double kTwist = .09;      // 1 cm: the normal limit
constexpr double kMaxTwist = .18;   // 2 cm: bake::Verify's tolerance

// First try the exact project stations. If spacing blocks the fit, try
// intermediate pairs along the existing edges too. A short bank transition can
// still turn past kTwist within the game's minimum gap. Only then allow more
// twist, in small steps and in as few quads as possible. Only the game copy
// changes. Every original control still has to pass both edge error tests.
// A crowned strip gets a third stake on the crown at every pair and the same
// tests along that row, so a colour holds 85 stations instead of 128.
inline bool NativePairs(const stake::Feature& strip, double gap, std::vector<bake::Pt>& out,
                        FitFailure* failure = nullptr, size_t maxPairs = 128, bool dense = false) {
    if (failure) *failure = {};
    out.clear();
    const auto& p = strip.pts;
    const bool crowned = Crowned(strip);
    const size_t ring = crowned ? strip.ring : p.size(), n = ring/2, rows = crowned ? 3 : 2;
    if (n < 2 || ring%2) return false;
    maxPairs = maxPairs*2/rows;
    // 0 the right edge, 1 the left, 2 the crown
    auto edge = [&](size_t i, size_t row) -> const stake::P& { return p[row == 2 ? ring+i : row ? ring-1-i : i]; };
    struct Pair {
        size_t index;  // original station at or immediately before the pair
        bool inserted;
        bake::Pt side[3];
    };
    std::vector<Pair> pairs;
    auto distance = [](const auto& a, const auto& b) {
        return std::hypot(double(float(a.x))-float(b.x), double(float(a.z))-float(b.z));
    };
    auto twist = [&](const Pair& a, const Pair& b) {
        if (crowned) {                                        // each lane is its own quad
            auto rise = [](const Pair& q, int from, int to) { return q.side[to].y-q.side[from].y; };
            return std::max(std::abs(rise(b,0,2)-rise(a,0,2)),std::abs(rise(b,2,1)-rise(a,2,1)));
        }
        return std::abs((b.side[1].y-b.side[0].y)-(a.side[1].y-a.side[0].y));
    };
    auto fits = [&](const Pair& a, const Pair& b, double limit) {
        const size_t end = b.index + b.inserted;
        // Preserve bank runoff for the game's diagonal triangles.
        if (end>a.index+1 && twist(a,b) > limit) return false;
        for (size_t row=0; row<rows; ++row) {
            const auto &u=a.side[row], &v=b.side[row];
            if (distance(u,v) < gap) return false;
            const double dx=v.x-u.x, dz=v.z-u.z, len2=dx*dx+dz*dz;
            if (!len2) return false;
            for (size_t i=a.index+1; i<end; ++i) {
                const auto& q=edge(i,row);
                const double t=std::clamp(((q.x-u.x)*dx+(q.z-u.z)*dz)/len2,0.,1.);
                if (std::hypot(q.x-u.x-t*dx,q.z-u.z-t*dz) > .05 ||
                    std::abs(q.y-u.y-t*(v.y-u.y)) > .01) return false;
            }
        }
        return true;
    };
    struct Pass { bool retry; double limit; };
    const Pass passes[] = {{false,kTwist},{true,kTwist},{true,.12},{true,.15},{true,kMaxTwist},{true,1e9}};
    for (const auto& [retry,limit] : passes) {
        const bool probe = limit>kMaxTwist;   // never planted: asks whether the bank alone blocked the fit
        pairs.clear();
        for (size_t i=0; i<n; ++i) {
            const auto &r=edge(i,false), &l=edge(i,true);
            pairs.push_back({i,false,{{r.x,r.z,r.y},{l.x,l.z,l.y}}});
            if (crowned) { const auto& m=edge(i,2); pairs.back().side[2]={m.x,m.z,m.y}; }
            if (!retry || i+1==n) continue;
            auto between = [&](size_t row, double t) {
                const auto &u=edge(i,row), &v=edge(i+1,row);
                return bake::Pt{u.x+t*(v.x-u.x),u.z+t*(v.z-u.z),u.y+t*(v.y-u.y)};
            };
            // Keep alternatives local even on a very long tangent.
            const double len=std::min(distance(edge(i,0),edge(i+1,0)),distance(edge(i,1),edge(i+1,1)));
            const double step=len>2*gap ? gap/len : .5;
            auto add = [&](double t) {
                pairs.push_back({i,true,{between(0,t),between(1,t)}});
                if (crowned) pairs.back().side[2]=between(2,t);
            };
            add(step*.5);
            add(step);
            if (step<.5) add(1-step);
            add(1-step*.5);
        }
        const size_t m=pairs.size();
        const size_t extra=m, none=m*m+m;   // one quad past kTwist outweighs any number of stakes
        std::vector<size_t> cost(m,none), prev(m);
        cost[0]=0;
        size_t last=0, reachable=0;
        for (size_t b=1; b<m; ++b) {
            if (pairs[b].index-reachable>16) break;
            // Bound work in original stations, regardless of retry density.
            for (size_t a=b; a-- > 0 && pairs[b].index-pairs[a].index <= 16;) {
                if (cost[a]+1 >= cost[b] || !fits(pairs[a],pairs[b],limit)) continue;
                const bool twisted=pairs[b].index+pairs[b].inserted>pairs[a].index+1 && twist(pairs[a],pairs[b])>kTwist;
                const size_t next=cost[a]+1+(twisted ? extra : 0);
                if (next>=cost[b]) continue;
                cost[b]=next;
                prev[b]=a;
                // Dense split retry: take the nearest reachable original
                // station that clears spacing and the same per-lane tests.
                if (dense && !retry) break;
            }
            if (cost[b]<none) {
                reachable=pairs[b].index;
                if (!pairs[b].inserted) last=reachable;
            }
        }
        if (probe) {
            if (failure) failure->bank=cost.back()<none || last>failure->first;
            return false;
        }
        if (cost.back() >= none) {
            // The next original pair cannot be reached even from its
            // immediate predecessor. Mark the limiting edge, not the centreline.
            if (failure && retry) {
                const bool left=distance(edge(last,1),edge(last+1,1)) < distance(edge(last,0),edge(last+1,0));
                failure->first=last;
                failure->left=left;
                failure->close={edge(last,left),edge(last+1,left)};
            }
            continue;
        }
        if (failure) *failure={};
        const size_t steps=cost.back()%extra;
        if (steps >= maxPairs) {
            if (failure) failure->required=rows*(steps+1);
            return false;
        }
        out.resize(rows*(steps+1));
        for (size_t b=m-1; ; b=prev[b]) {
            const size_t pair=cost[b]%extra;
            for (size_t row=0; row<rows; ++row) {
                const auto& q=pairs[b].side[row];
                out[rows*pair+row]={float(q.x),float(q.z),q.y,int(pair),row==1,row==2};
            }
            if (!b) break;
        }
        return true;
    }
    return false;
}

inline bool NativeStripFits(const stake::Feature& strip, const std::vector<bake::Pt>& points, const bake::Tin& tin, bool* extraCoverage = nullptr) {
    if (!tin.oneLoop || points.size() < 4) return false;
    if (extraCoverage) *extraCoverage = false;
    bake::SpanCoverage covered(points);
    for (auto t : tin.tri) {
        const auto &a = points[t[0]], &b = points[t[1]], &c = points[t[2]];
        const auto [lo,hi] = std::minmax({a.pair,b.pair,c.pair});
        if (hi == lo) continue;   // three stakes across a single station
        if (hi == lo+1) {
            if (!covered.Add(lo,a,b,c)) return false;
            continue;
        }
        // The game fills concave outside edges. Refuse a triangle that
        // cuts back across the designed roadway, as in bake::Verify.
        double y;
        if (stake::PadTop(strip,(a.x+b.x+c.x)/3,(a.z+b.z+c.z)/3,&y)) return false;
        if (extraCoverage) *extraCoverage = true;
    }
    return covered.Complete();
}

} // namespace road_strip
