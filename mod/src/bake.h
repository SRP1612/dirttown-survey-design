// bake.h - a banked road (bank.h) baked into a pad colour's grade sticks, so the game itself (its ghost grid, cut /
// fill contours and grade hold, the save, players without the mod) has the bank. dev/research/superelevation_2026-12-13.md
// section 3 (b).
//
// Pairs of sticks at both edges, +-W/2 from the centreline, at the design height there (bank::Edges: the centreline's
// height plus the cross-slope times W/2), snapped to the game's 0.02 m steps. Stations:
//   - the road's ends and every grade break (each stick on a straight, each PC / PT): between them a plain tangent is
//     planar, so nothing else is needed there;
//   - on each curve (and its run-in / run-out when banked) every N m, N = min(W, sqrt(0.4 R), 5): the ghost outline's
//     chords sag at most 5 cm, and with N <= W no road triangle is ever thin enough for the game's 5 degree peel;
//     where the bank twists (the run-offs) N also shrinks so that a twisted quad's diagonal stays within 4 mm of the
//     design at a triangle's centroid (W x dq/ds x N / 9 <= 0.004; the 0.02 m height snap adds up to 1 cm; this rule
//     is the mod's own, not the research's);
//   - the critical stations (level, full bank in / out) too.
// Stations closer than the game's 0.5 m gap at either edge are dropped (a critical station wins over an evenly spaced
// one); a pair with a point within 0.5 m of another colour's stick is dropped and counted; more than 256 sticks is
// refused with the count it needed.
// Then the check the research asks for before writing: the game's own pad triangulation done offline (Delaunay over
// all the sticks as the game does it; the hull's concave gaps filled; 5 degree slivers peeled; the boundary must be one
// loop) and every triangle whose centroid is on the road must use two neighbouring pairs only (no triangle across
// another leg of the road), lie within the road's width, and agree with bank::Height at its centroid.
// Pure maths: no game calls. Tested by tests/bake_test.cpp.
#pragma once
#include "readout.h"
#include "padtrim.h"
#include "bank.h"
#include "delaunay.h"
#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <string>

namespace bake {

struct Pt { double x = 0, z = 0, y = 0; int pair = 0; bool left = true; bool mid = false; };   // mid: on the crown
// stakes per station: both edges, and the crown between them on a crowned road (road_strip.h)
inline size_t Rows(const std::vector<Pt>& p) { return p.size() > 2 && p[2].mid ? 3 : 2; }
// a triangle from one edge to the other of a crowned road: it would cut the crown off
inline bool OverCrown(const Pt& a, const Pt& b, const Pt& c) {
    bool left = false, right = false;
    for (const Pt* p : {&a, &b, &c}) if (!p->mid) (p->left ? left : right) = true;
    return left && right;
}
// A complete span has two triangles in EACH lane. Four on the same
// side of a crown cannot stand in for missing coverage on the other.
struct SpanCoverage {
    size_t lanes;
    std::vector<unsigned> halves;
    explicit SpanCoverage(const std::vector<Pt>& points) : lanes(Rows(points)-1) {
        const size_t rows=lanes+1;
        if (points.size()>=2*rows && points.size()%rows==0)
            halves.resize((points.size()/rows-1)*lanes);
    }
    bool Add(int span, const Pt& a, const Pt& b, const Pt& c) {
        if (span<0 || size_t(span)>=halves.size()/lanes) return false;
        if (lanes==2 && OverCrown(a,b,c)) return false;
        const size_t lane=lanes==2 && (!a.mid ? a.left : !b.mid ? b.left : c.left);
        return ++halves[span*lanes+lane]<=2;
    }
    bool Complete() const {
        return !halves.empty() && std::all_of(halves.begin(),halves.end(),[](unsigned n){return n==2;});
    }
};
struct Options {
    double width = 6;             // road width W, m
    double gap = 0.5;             // the game's least distance between any two sticks
    double step = 0.02;           // the game's height step
    size_t cap = 256;             // sticks a colour holds
    double lo = 0, hi = -1;       // the stretch of road (stations; hi < 0: to the end)
    std::vector<std::array<double, 2>> others;   // (x, z) of every stick already planted, any colour
};
struct Result {
    bool ok = false; std::string why;
    std::vector<Pt> pts;          // left, right, left, right ... (pair = station index)
    std::vector<double> st;       // the stations baked
    size_t needed = 0;            // sticks needed (2 per station), whether or not over the cap
    int nearOthers = 0;           // pairs dropped: a point within the gap of another stick
};

inline double Snap(double y, double step) { return step > 0 ? std::round(y / step) * step : y; }

// the edges at station st; a corner of two straights (a bend too tight or sharp for a curve) gets a mitre
inline bool EdgePair(const bank::Surface& s, double st, double half, bank::Edge* L, bank::Edge* R) {
    const bank::Width sides = bank::SidesAt(s, st, half * 2);
    half = sides.total * 0.5;
    if (!bank::Edges(s, st, half, L, R)) return false;
    for (size_t i = 0; i + 1 < s.el.size(); i++) {
        const bank::El &a = s.el[i], &b = s.el[i + 1];
        if (a.arc || b.arc || std::fabs(a.s0 + a.len - st) > 1e-6) continue;
        const double cr = a.tx * b.tz - a.tz * b.tx;
        if (std::fabs(cr) < 1e-3) break;                     // straight on
        double tx = a.tx + b.tx, tz = a.tz + b.tz, l = std::hypot(tx, tz);
        if (l < 1e-6) break;
        tx /= l; tz /= l;
        const double c = std::max(tx * a.tx + tz * a.tz, 1.0 / 3);          // mitre, at most 3 x
        const double left = sides.Left(), right = sides.Right(), ml = left / c, mr = right / c;
        const double q = bank::Cross(s, st), x = b.ax, z = b.az;
        const bank::Lanes lanes = s.Ridge() ? bank::LanesAt(s, st) : bank::Lanes{q, q};
        const double y = s.Ridge() ? L->y - lanes.left * left : (L->y + R->y) * 0.5 - q * sides.shift;
        L->x = x - tz * ml; L->z = z + tx * ml; L->y = y + lanes.left * left;
        R->x = x + tz * mr; R->z = z - tx * mr; R->y = y - lanes.right * right;
        break;
    }
    return true;
}

// where a crowned road's lanes start and stop rolling, apart from the bank's own stations
template<class Add>
void CrownStations(const bank::Surface& s, Add add) {
    if (!(s.crown > 0)) return;
    for (const auto& c : s.cv) {
        const double runout = bank::CrownRunout(c, s.crown);
        if (!(runout > 0)) continue;
        add(c.sLevelIn - runout); add(c.sLevelOut + runout);
        if (c.e > s.crown) {                                 // the outside lane reaches the crown's slope: one plane from here
            const double one = c.len * s.crown / c.e;
            add(c.sLevelIn + one); add(c.sLevelOut - one);
        }
    }
}

// Sample both easing ramps independently, including the exact ends.
// Limit the change in edge separation per quad, including tapered widths.
template<class Add>
void FallStations(const bank::Surface& s,double width,Add add) {
    for (const auto& f:s.falls) {
        add(f.start); add(f.end);
        auto ramp=[&](double a,double b) {
            if (b<=a) return;
            const auto u=bank::LanesAt(s,a),v=bank::LanesAt(s,b);
            const double w=std::max({width,bank::WidthAt(s,a,width),bank::WidthAt(s,b,width)});
            const double change=std::max(std::abs(v.left-u.left),std::abs(v.right-u.right));
            const int n=std::clamp(int(std::ceil(1.5*w*change/.035)),4,512);
            for (int i=0;i<=n;++i) add(std::lerp(a,b,double(i)/n));
        };
        ramp(f.start,f.start+f.easeIn); ramp(f.end-f.easeOut,f.end);
    }
}

// Chord error along each half of a parabolic grade transition <= 4 mm.
template<class Add>
bool GradeStations(const bank::Surface& s, Add add) {
    for (const auto& g : s.grades) {
        const double count = std::ceil(std::sqrt(std::abs(g.change) * g.half / .064));
        if (!(g.half > 0 && count >= 1 && count < 1e6)) return false;
        for (int i = -int(count); i <= int(count); ++i)
            add(g.station + g.half * i / count, i == 0 || std::abs(i) == int(count));
    }
    return true;
}

// the stations to bake (sorted, critical first on a clash, edges at least `gap` apart)
inline std::vector<double> Stations(const bank::Surface& s, double W, double lo, double hi, double gap = 0.5) {
    struct C { double st; bool crit; };
    std::vector<C> c;
    auto add = [&](double st, bool crit) { if (st >= lo - 1e-9 && st <= hi + 1e-9) c.push_back({std::clamp(st, lo, hi), crit}); };
    add(lo, true); add(hi, true);
    for (const auto& w : s.widths) add(w.first, true);
    for (auto& e : s.el) add(e.s0, true);
    for (auto& cv : s.cv) {
        add(cv.sPC, true); add(cv.sPT, true);
        if (cv.e > 0) { add(cv.sLevelIn, true); add(cv.sFullIn, true); add(cv.sFullOut, true); add(cv.sLevelOut, true); }
    }
    FallStations(s,W,[&](double st){add(st,true);});
    CrownStations(s, [&](double st) { add(st, true); });
    if (!GradeStations(s, add)) return {};
    std::vector<double> crit;
    for (auto& x : c) crit.push_back(x.st);
    std::sort(crit.begin(), crit.end());
    for (auto& cv : s.cv) {                                   // each curve and its run-offs: evenly between critical stations
        const bool banked = cv.e > 0;
        const double runout = s.crown > 0 ? bank::CrownRunout(cv, s.crown) : 0;
        const double a = std::max(lo, banked ? std::min(cv.sLevelIn - runout, cv.sPC) : cv.sPC), b = std::min(hi, banked ? std::max(cv.sLevelOut + runout, cv.sPT) : cv.sPT);
        if (!(b > a)) continue;
        const double width = bank::Widest(s, cv.sPC, cv.sPT, [&](double at) { return bank::WidthAt(s, at, W); });
        const double base = std::min({width, std::sqrt(0.4 * std::max(cv.R, 0.1)), 5.0});
        std::vector<double> cut = {a};
        for (double x : crit) if (x > a + 1e-9 && x < b - 1e-9) cut.push_back(x);
        cut.push_back(b);
        for (size_t i = 0; i + 1 < cut.size(); i++) {
            const double v = cut[i + 1];
            for (double st = cut[i]; st < v - 1e-9;) {
                double rate = 0;                              // how fast the bank twists over the next stretch
                for (int k = 0; k <= 4; k++) {
                    const double u = std::min(v, st + base * k / 4.0);
                    if (s.Ridge()) {
                        const auto p = bank::LanesAt(s, u - 0.05), q = bank::LanesAt(s, u + 0.05);
                        rate = std::max({rate, std::fabs(q.left - p.left) / 0.1, std::fabs(q.right - p.right) / 0.1});
                    } else rate = std::max(rate, std::fabs(bank::Cross(s, u + 0.05) - bank::Cross(s, u - 0.05)) / 0.1);
                }
                double n = base;
                if (rate > 1e-9) n = std::min(n, 0.036 / (width * rate));
                n = std::max(n, gap + 0.1);
                const int k = std::max(1, int(std::ceil((v - st) / n - 1e-9)));   // even steps up to v: no short last one
                st += (v - st) / k;
                if (st < v - 1e-9) add(st, false);
            }
        }
    }
    std::sort(c.begin(), c.end(), [](const C& x, const C& y) { return x.st != y.st ? x.st < y.st : x.crit > y.crit; });
    const double half = W * 0.5;
    auto apart = [&](double a, double b) {                     // both edges at least the gap apart
        bank::Edge la, ra, lb, rb;
        if (!EdgePair(s, a, half, &la, &ra) || !EdgePair(s, b, half, &lb, &rb)) return false;
        return std::hypot(la.x - lb.x, la.z - lb.z) >= gap + 0.02 && std::hypot(ra.x - rb.x, ra.z - rb.z) >= gap + 0.02;
    };
    std::vector<C> k;
    for (auto& x : c) {
        if (k.empty()) { k.push_back(x); continue; }
        if (apart(k.back().st, x.st)) { k.push_back(x); continue; }
        if (x.crit && !k.back().crit && (k.size() < 2 || apart(k[k.size() - 2].st, x.st))) k.back() = x;   // the critical one wins
    }
    if (k.size() >= 2 && k.back().st < hi - 1e-9) {          // the far end must stay: drop what crowds it
        while (k.size() >= 2 && !apart(k.back().st, hi)) k.pop_back();
        k.push_back({hi, true});
    }
    std::vector<double> out;
    for (auto& x : k) out.push_back(x.st);
    return out;
}

inline Result Bake(const bank::Surface& s, const Options& o) {
    Result r;
    const double W = o.width;
    if (s.el.empty()) { r.why = "no road"; return r; }
    if (!s.falls.empty()) { r.why="Leg crossfall needs a fitted strip"; return r; }
    if (s.Ridge()) { r.why = "a crowned road needs a strip"; return r; }   // edges alone would plant it flat
    const double lo = std::max(0.0, o.lo), hi = o.hi < 0 ? s.total : std::min(o.hi, s.total);
    if (!(hi > lo)) { r.why = "no road"; return r; }
    double minWidth = std::min(bank::WidthAt(s, lo, W), bank::WidthAt(s, hi, W));
    for (const auto& w : s.widths)
        if (w.first > lo && w.first < hi) minWidth = std::min(minWidth, w.second);
    if (!(minWidth >= 2 * o.gap + 0.1) || !std::isfinite(minWidth)) { r.why = "road width too small for the game's 0.5 m (1.64 ft) stick gap"; return r; }
    for (auto& cv : s.cv) {
        if (cv.sPT <= lo || cv.sPC >= hi) continue;
        const double from = std::max(lo, cv.sPC), to = std::min(hi, cv.sPT);
        const double width = bank::Widest(s, from, to, [&](double at) { return bank::WidthAt(s, at, W); });
        // only the side toward the centre can fold (the left of travel on a left turn)
        const double inside = bank::Widest(s, from, to, [&](double at) { return bank::HalfAt(s, at, W, cv.turn); });
        if (cv.R < inside + 1) {
            char w[128]; snprintf(w, sizeof w, "a curve of R %.1f is too tight for a %.4g %s road (R %.4g or more)", readout::Length(cv.R), readout::Length(width), readout::Unit(), readout::Length(inside + 1));
            r.why = w; return r;
        }
    }
    const auto st = Stations(s, W, lo, hi, o.gap);
    const double half = W * 0.5;
    for (double x : st) {
        bank::Edge L, R;
        if (!EdgePair(s, x, half, &L, &R)) continue;
        bool close = false;
        for (auto& q : o.others)
            if (std::hypot(q[0] - L.x, q[1] - L.z) < o.gap + 0.01 || std::hypot(q[0] - R.x, q[1] - R.z) < o.gap + 0.01) { close = true; break; }
        if (close) { r.nearOthers++; continue; }
        const int pi = int(r.st.size());
        r.st.push_back(x);
        r.pts.push_back({L.x, L.z, Snap(L.y, o.step), pi, true});
        r.pts.push_back({R.x, R.z, Snap(R.y, o.step), pi, false});
    }
    r.needed = r.pts.size();
    if (r.needed > o.cap) {
        char w[96]; snprintf(w, sizeof w, "needs %zu sticks, a colour holds %zu", r.needed, o.cap);
        r.why = w; return r;
    }
    if (r.st.size() < 2) { r.why = "too short to bake"; return r; }
    r.ok = true;
    return r;
}

// ------------------------------------------------------------------ the game's pad triangulation, offline
struct Tin { std::vector<std::array<int, 3>> tri; bool oneLoop = false; int filled = 0, peeled = 0; };

// The one triangulation path (src/delaunay.h): stake::ShapePad and PadTin both call it.
inline std::vector<std::array<int, 3>> Delaunay(const std::vector<double>& X0, const std::vector<double>& Z0) {
    return tin::Delaunay(X0, Z0);
}

inline Tin PadTin(const std::vector<Pt>& p) {
    Tin t;
    // as the game holds them: floats
    std::vector<double> X, Z;
    for (auto& q : p) { X.push_back(double(float(q.x))); Z.push_back(double(float(q.z))); }
    t.tri = Delaunay(X, Z);
    std::vector<double> px, pz; // preserve the original double-precision post-processing coordinates
    for (auto& q : p) { px.push_back(q.x); pz.push_back(q.z); }
    auto result = tin::Postprocess(std::move(t.tri), px, pz);
    t.tri = std::move(result.tri); t.oneLoop = result.oneLoop;
    t.filled = result.filled; t.peeled = result.peeled;
    return t;
}

// A native road pad joins neighbouring station pairs. Triangles spanning
// more than one interval fill space outside the strip. Ordinary pads do
// not have station numbers and must never receive this classification.
struct Coverage {
    std::vector<bool> extra;
    double extraArea = 0, totalArea = 0;
    size_t kept = 0;
};
inline Coverage InspectCoverage(const std::vector<Pt>& points, const Tin& tin, bool paired, double edgeLimit) {
    Coverage result;
    std::vector<padtrim::V> vertices;
    for (const auto& p : points) vertices.push_back({float(p.x),float(p.z),p.y});
    std::vector<padtrim::Tri> keep,cut;
    padtrim::Split(vertices,tin.tri,edgeLimit,&keep,&cut);
    result.kept=keep.size();
    for (const auto& t : tin.tri) {
        const auto &a=vertices[t[0]], &b=vertices[t[1]], &c=vertices[t[2]];
        const double area=.5*std::abs((b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x));
        const auto [lo,hi]=std::minmax({points[t[0]].pair,points[t[1]].pair,points[t[2]].pair});
        const bool extra=paired && hi>lo+1;
        result.extra.push_back(extra);
        result.totalArea+=area;
        if (extra) result.extraArea+=area;
    }
    return result;
}

struct Check {
    bool ok = false; std::string why;
    int onRoad = 0, offRoad = 0;  // triangles with their centroid on / off the road
    int across = 0;               // on the road but not from two neighbouring pairs (a triangle reaching another leg)
    int wide = 0;                 // on the road with a corner farther than W/2 from the centreline
    int high = 0;                 // on the road, off bank::Height at the centroid by more than tol
    double worst = 0;             // the largest height difference at a road triangle's centroid, m
};
// raised (rough_bake.h): stakes moved up one 2 cm mark to clear the finish. A triangle with one may stand 3 cm high,
// the usual rounding plus that mark. The limit below the design and every other triangle keep `tol`.
constexpr double kRaised = 0.03;
// wide: how far a stake may stand outside the road edge. A stake slid along a bend's inner edge chord stands a little outside the arc.
inline Check Verify(const bank::Surface& s, const std::vector<Pt>& p, const Tin& t, double W, double tol = 0.02, double lo = 0, double hi = -1,
                    const std::vector<bool>* raised = nullptr, double wide = 0.01) {
    Check c;
    if (hi < 0) hi = s.total;
    for (auto& a : t.tri) {
        const double cx = (p[a[0]].x + p[a[1]].x + p[a[2]].x) / 3, cz = (p[a[0]].z + p[a[1]].z + p[a[2]].z) / 3;
        const double cy = (p[a[0]].y + p[a[1]].y + p[a[2]].y) / 3;   // a plane's height at the centroid
        bank::Where w;
        if (!bank::Locate(s, cx, cz, &w) || w.d > bank::HalfAt(s, w.s, W, w.off) - 1e-3 || w.s < lo - 1e-6 || w.s > hi + 1e-6) { c.offRoad++; continue; }
        c.onRoad++;
        const int pmin = std::min({p[a[0]].pair, p[a[1]].pair, p[a[2]].pair}), pmax = std::max({p[a[0]].pair, p[a[1]].pair, p[a[2]].pair});
        if (pmax - pmin > 1) c.across++;
        for (int k = 0; k < 3; k++) {
            bank::Where v;
            if (!bank::Locate(s, p[a[k]].x, p[a[k]].z, &v) || v.d > bank::HalfAt(s, v.s, W, v.off) + wide) { c.wide++; break; }
        }
        double h = 0;
        if (!bank::Height(s, cx, cz, &h)) { c.high++; continue; }
        c.worst = std::max(c.worst, std::fabs(h - cy));
        const bool up = raised && ((*raised)[a[0]] || (*raised)[a[1]] || (*raised)[a[2]]);
        if (h - cy > tol || cy - h > (up ? std::max(tol, kRaised) : tol)) c.high++;
    }
    char w[160] = "";
    if (!t.oneLoop) snprintf(w, sizeof w, "the pad's outline would not be one loop (the game would clear it)");
    else if (c.across) snprintf(w, sizeof w, "%d triangle(s) would reach across to another part of the road (legs too close)", c.across);
    else if (c.wide) snprintf(w, sizeof w, "%d triangle(s) wider than the road", c.wide);
    else if (c.high) snprintf(w, sizeof w, "%d triangle(s) off the design by more than %.0f %s (worst %.1f %s)", c.high, readout::Small(tol * 100), readout::SmallUnit(), readout::Small(c.worst * 100), readout::SmallUnit());
    else if (!c.onRoad) snprintf(w, sizeof w, "no triangle on the road");
    c.why = w;
    c.ok = !w[0];
    return c;
}

}  // namespace bake
