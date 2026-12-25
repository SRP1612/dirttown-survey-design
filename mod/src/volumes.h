// volumes.h - cut / fill quantities of a design (stakeout.h) against the existing ground, by the grid method:
// cells of size c over the footprint, depth = ground - design at each cell centre, cut = sum of the positive depths
// x c^2, fill = sum of the negative ones (reported as a positive volume).
//
// Design surface:
//   top:    exactly stake::Elevation's rule - the first pad whose fan (from corner 0) holds the point, else the
//           nearest road chain within roadHalf (so road ends are rounded). A cell has one owner: nothing counts twice.
//   slopes: optional (off by default: how the game shapes the edges is not known yet). Beyond the pad edge / road
//           shoulder a batter of run:rise (2 = 2:1) goes up (cut) or down (fill) until it meets the ground. Cut or
//           fill is decided by the ground at the edge point; a cell further out than maxReach is left out.
//
// In a game frame: Job::Start copies the design (so the live one may change), then Step() reads a limited number of
// ground points a frame until Done().
#pragma once
#include "stakeout.h"
#include <chrono>
#include <functional>
#include <map>
#include <utility>

namespace vol {

// ground height at (x, z); false (or a non-finite height) = no reading there
using Ground = std::function<bool(float x, float z, float* y)>;
// optional: the exact design height of a feature at (x, z) (the game's own surface); false = keep the mod's
using Exact = std::function<bool(int feature, double x, double z, double* y)>;

enum class Grade { Missing, OnGrade, Cut, Fill };
inline Grade Classify(double ground, double design, double tolerance) {
    if (!std::isfinite(ground) || !std::isfinite(design)) return Grade::Missing;
    const double d = ground - design;
    return std::fabs(d) <= tolerance ? Grade::OnGrade : d > 0 ? Grade::Cut : Grade::Fill;
}

struct Params {
    double tolerance = 0.03;
    double cell = 0.5;          // grid size, m
    double roadHalf = 4;        // the road's flat top either side of the centreline, m (the mod's "road half width")
    double cutSlope = 0;        // side slope in cut, run:rise; 0 = none
    double fillSlope = 0;       // side slope in fill, run:rise; 0 = none
    double maxReach = 20;       // how far beyond the edge a side slope is followed, m
    double density = 1.6;       // t/m3, for the tonnes estimate
    bool remaining = false;     // measuring what is left to do: ground within `tolerance` of the design counts as done (no cut / fill)
};

struct Totals {
    double cut = 0, fill = 0;               // m3, both positive
    double area = 0, slopeArea = 0;         // m2: the footprint (top), and the side slopes that have earthwork
    double maxCut = 0, maxFill = 0;         // m
    double cutTonnes = 0, fillTonnes = 0;   // cut / fill x density (no bulking or compaction)
    size_t cells = 0;                       // footprint cells
    size_t onGrade = 0, unfinishedCut = 0, unfinishedFill = 0;
    double Completion() const { return cells > missing ? 100.0 * onGrade / (cells - missing) : 0; }
    double MissingPercent() const { return cells ? 100.0 * missing / cells : 0; }
    size_t missing = 0;                     // footprint cells with no ground reading (not in cut / fill)
    size_t missingBand = 0;                 // cells beside the footprint (slope reach) with no ground reading
    size_t clipped = 0;                     // slope cells still not daylighted at maxReach: volumes are short
    double maxFootprintError = 0;           // m, includes cells on grade and excludes side slopes
    double Net() const { return cut - fill; }                       // + = spoil to haul away, - = to bring in
    double NetTonnes() const { return cutTonnes - fillTonnes; }
    double Tonnes() const { return cutTonnes + fillTonnes; }        // all the earth that has to be moved
    void Include(const Totals& t) {
        cut += t.cut; fill += t.fill; area += t.area; slopeArea += t.slopeArea;
        cutTonnes += t.cutTonnes; fillTonnes += t.fillTonnes;
        maxCut = std::max(maxCut, t.maxCut); maxFill = std::max(maxFill, t.maxFill);
        onGrade += t.onGrade; unfinishedCut += t.unfinishedCut; unfinishedFill += t.unfinishedFill;
        cells += t.cells; missing += t.missing; missingBand += t.missingBand; clipped += t.clipped;
        maxFootprintError = std::max(maxFootprintError, t.maxFootprintError);
    }
};
struct FeatureReport : Totals {
    std::string name; bool pad = false; int colour = -1;
    std::vector<Totals> legs;     // between consecutive controls on a linked open road
};
struct Report {
    // Keep a deterministic sample of the same ground reads that produced Remaining.
    struct Probe { float x, z, ground; };
    std::vector<Probe> probes;
    size_t seen = 0;
    std::chrono::steady_clock::time_point completed{};
    int64_t startedMs = 0;                  // Unix milliseconds for Remaining evidence
    void Observe(Probe point) {
        ++seen;
        if (probes.size() < 512) { probes.push_back(point); return; }
        size_t h = seen * 2654435761u;
        h = (h ^ (h >> 16)) * 2246822519u;
        const size_t slot = (h ^ (h >> 13)) % seen;
        if (slot < probes.size()) probes[slot] = point;
    }
    struct GroundCheck { size_t checked = 0, changed = 0; };
    GroundCheck CheckGround(const Ground& read, double tolerance) const {
        GroundCheck result;
        if (!read) return result;
        for (const auto& point : probes) {
            float now = 0;
            if (!read(point.x, point.z, &now) || !std::isfinite(now)) continue;
            ++result.checked;
            if (std::fabs(double(now) - point.ground) > tolerance) ++result.changed;
        }
        return result;
    }
    std::vector<FeatureReport> f;           // one per feature of the design, same order
    Totals total;
    size_t samples = 0;                     // ground lookups made
    std::string error;

    // The same cells as the site estimate, with no new terrain reads. Adjacent
    // sections share a boundary, never a cell. Rounded end caps stay site-only.
    bool Section(size_t feature, size_t first, size_t last, Totals* out) const {
        if (!out || feature >= f.size() || first == last) return false;
        if (last < first) std::swap(first, last);
        const auto& legs = f[feature].legs;
        if (last > legs.size()) return false;
        *out = {};
        for (size_t i = first; i < last; ++i) out->Include(legs[i]);
        return true;
    }
};

struct Hit {
    int feature = -1;           // index into Design::f
    bool slope = false;         // on a side slope, not the top
    double y = 0;               // design height
    double out = 0;             // m beyond the edge (slopes)
};

class Surface {
public:
    void Set(const stake::Design& d, const Params& pr) {
        p_ = Sane(pr);
        f_ = d.f;
        outlines_.clear();
        outlines_.resize(f_.size());
        prim_.clear();
        all_.clear();
        for (size_t fi = 0; fi < f_.size(); fi++) {
            const auto& pts = f_[fi].pts;
            if (f_[fi].pad) {
                if (pts.size() < 3) continue;
                outlines_[fi] = stake::Legs(f_[fi]);  // immutable for the lifetime of this surface
                Prim pm{true, int(fi), 0, pts[0].x, pts[0].z, pts[0].x, pts[0].z};
                bool ok = true;
                for (auto& q : pts) { ok = ok && Finite(q); pm.Grow(q); }
                if (ok) prim_.push_back(pm);
            } else {
                const size_t legs = f_[fi].closed && pts.size() > 2 ? pts.size() : (pts.empty() ? 0 : pts.size() - 1);   // a loop road closes
                for (size_t i = 0; i < legs; i++) {
                    const stake::P& nx = pts[(i + 1) % pts.size()];
                    if (!Finite(pts[i]) || !Finite(nx)) continue;
                    Prim pm{false, int(fi), i, pts[i].x, pts[i].z, pts[i].x, pts[i].z};
                    pm.half = std::max(pts[i].projectedHalf+std::fabs(pts[i].projectedShift),
                                       nx.projectedHalf+std::fabs(nx.projectedShift));
                    pm.Grow(nx);
                    prim_.push_back(pm);
                }
            }
        }
        for (size_t i = 0; i < prim_.size(); i++) all_.push_back(int(i));
    }
    const Params& Used() const { return p_; }
    const std::vector<stake::Feature>& Features() const { return f_; }
    // the exact height of a feature where it has one (the game's surface, a banked curve): the top and the edge
    // heights the side slopes start from; kept across Set
    void SetExact(Exact e) { exact_ = std::move(e); }
    bool Slopes() const { return (p_.cutSlope > 0 || p_.fillSlope > 0) && p_.maxReach > 0; }

    // the design at any point, side slopes included (they need the ground); false = off the design
    bool At(double x, double z, const Ground& ground, Hit* h) const {
        return Sample(x, z, ground, h, all_);
    }

    // Grid fills scan left to right. Keep only primitives that can reach this row,
    // in design order so equal-distance ties resolve exactly as in At().
    struct Row {
        double z = 0;
        std::vector<int> ids, nearby;
    };
    void PrepareRow(double z, Row& row) const {
        row.z = z;
        row.ids.clear();
        for (int id : all_) {
            const auto& pm = prim_[id];
            const double margin = Margin(pm.pad,pm.half);
            if (z >= pm.z0 - margin && z <= pm.z1 + margin) row.ids.push_back(id);
        }
    }
    bool AtRow(double x, Row& row, const Ground& ground, Hit* h) const {
        row.nearby.clear();
        for (int id : row.ids) {
            const auto& pm = prim_[id];
            const double margin = Margin(pm.pad,pm.half);
            if (x >= pm.x0 - margin && x <= pm.x1 + margin) row.nearby.push_back(id);
        }
        return Sample(x, row.z, ground, h, row.nearby);
    }

private:
    // Include PadTop's bounding-box tolerance and round outward at shoulder ties.
    double Margin(bool pad, double half) const {
        return (Slopes() ? p_.maxReach : 0) + (pad ? 0.01 : half > 0 ? half : p_.roadHalf) + 1e-8;
    }
    bool Sample(double x, double z, const Ground& ground, Hit* h, const std::vector<int>& ids) const {
        *h = Hit();
        if (Top(x, z, ids.data(), ids.size(), &h->feature, &h->y)) return true;
        Edge e;
        size_t n = 0;
        if (!Slopes() || !NearestEdge(x, z, ids.data(), ids.size(), &e)) return false;
        Trace trace;
        Contact result;
        do { result = Batter(e, x, z, ground, &n, trace); } while (result == Contact::Pending);
        if (result != Contact::Active) return false;
        h->y = trace.y;
        h->feature = e.feature; h->slope = true; h->out = e.d;
        return true;
    }

    friend class Job;
    struct Prim {
        bool pad; int feature; size_t seg;              // seg: a road's segment pts[seg]..pts[seg + 1]
        double x0, z0, x1, z1;                          // bounding box
        double half = 0;
        void Grow(const stake::P& q) { x0 = std::min(x0, q.x); z0 = std::min(z0, q.z); x1 = std::max(x1, q.x); z1 = std::max(z1, q.z); }
    };
    struct Edge { int feature = -1; double d = 0, y = 0, x = 0, z = 0, station = 0; };   // the nearest edge point, d metres away

    static bool Finite(const stake::P& q) { return std::isfinite(q.x) && std::isfinite(q.z) && std::isfinite(q.y); }
    static Params Sane(Params p) {
        const Params def;
        auto fix = [](double v, double d, double lo, double hi) { return std::isfinite(v) ? std::clamp(v, lo, hi) : d; };
        p.tolerance = fix(p.tolerance, def.tolerance, 0.01, 0.50);
        p.cell = fix(p.cell, def.cell, 0.1, 10);
        p.roadHalf = fix(p.roadHalf, def.roadHalf, 0, 100);
        p.cutSlope = fix(p.cutSlope, 0, 0, 20);
        p.fillSlope = fix(p.fillSlope, 0, 0, 20);
        p.maxReach = fix(p.maxReach, def.maxReach, 0, 200);
        p.density = fix(p.density, def.density, 0, 20);
        return p;
    }
    static bool Read(const Ground& ground, double x, double z, float* y, size_t* n) {
        ++*n;
        return ground && ground(float(x), float(z), y) && std::isfinite(*y);
    }
    // nearest point of a segment: the parameter 0..1 and the distance
    static double Near(const stake::P& a, const stake::P& b, double x, double z, double* t) {
        double vx = b.x - a.x, vz = b.z - a.z, L = vx * vx + vz * vz;
        *t = L > 0 ? std::clamp(((x - a.x) * vx + (z - a.z) * vz) / L, 0.0, 1.0) : 0;
        return std::hypot(x - (a.x + vx * *t), z - (a.z + vz * *t));
    }
    // stake::Elevation, over the prims given (in feature order), returning the feature's index
    bool Top(double x, double z, const int* ids, size_t n, int* feature, double* y, double* station = nullptr) const {
        for (size_t k = 0; k < n; k++) {
            const Prim& pm = prim_[ids[k]];
            if (!pm.pad || x < pm.x0 - 0.01 || x > pm.x1 + 0.01 || z < pm.z0 - 0.01 || z > pm.z1 + 0.01) continue;
            if (stake::PadTop(f_[pm.feature], x, z, y)) { *feature = pm.feature; Refine(pm.feature, x, z, y); return true; }
        }
        double best = p_.roadHalf;
        bool got = false;
        for (size_t k = 0; k < n; k++) {
            const Prim& pm = prim_[ids[k]];
            if (pm.pad) continue;
            const stake::P &a = f_[pm.feature].pts[pm.seg], &b = f_[pm.feature].pts[(pm.seg + 1) % f_[pm.feature].pts.size()];
            double t, dist = Near(a, b, x, z, &t);
            if ((!got || dist <= best) && dist <= stake::RoadHalf(a,b,t,p_.roadHalf,x,z)) {
                best = dist; *feature = pm.feature; *y = a.y + (b.y - a.y) * t; got = true;
                if (station) *station = pm.seg + t;
            }
        }
        if (got) Refine(*feature, x, z, y);
        return got;
    }
    void Refine(int f, double x, double z, double* y) const {
        double ey;
        if (exact_ && exact_(f, x, z, &ey) && std::isfinite(ey)) *y = ey;   // which feature: ours; its height: exact
    }
    // for a point off the top: the closest pad edge / road shoulder within maxReach
    bool NearestEdge(double x, double z, const int* ids, size_t n, Edge* e) const {
        double best = p_.maxReach;
        bool got = false;
        for (size_t k = 0; k < n; k++) {
            const Prim& pm = prim_[ids[k]];
            const auto& pts = f_[pm.feature].pts;
            if (pm.pad) {
                for (auto& lg : outlines_[pm.feature]) {   // the outline only (a trimmed pad: its kept part)
                    const stake::P &a = pts[lg.first], &b = pts[lg.second];
                    double t, d = Near(a, b, x, z, &t);
                    if (got ? d < best : d <= best) {
                        best = d; got = true;
                        *e = {pm.feature, d, a.y + (b.y - a.y) * t, a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t};
                    }
                }
            } else {
                const stake::P &a = pts[pm.seg], &b = pts[(pm.seg + 1) % pts.size()];
                double t, dist = Near(a, b, x, z, &t), half = stake::RoadHalf(a,b,t,p_.roadHalf,x,z), d = dist - half;
                if (d >= 0 && (got ? d < best : d <= best)) {
                    best = d; got = true;
                    double cx = a.x + (b.x - a.x) * t, cz = a.z + (b.z - a.z) * t, s = dist > 0 ? half / dist : 0;
                    *e = {pm.feature, d, a.y + (b.y - a.y) * t, cx + (x - cx) * s, cz + (z - cz) * s, pm.seg + t};
                }
            }
        }
        if (got) Refine(e->feature, e->x, e->z, &e->y);      // a banked road's shoulder: its edge height, not the centre's
        return got;
    }
    enum class Contact { Pending, Active, Daylight, Missing };
    struct Trace {
        int next = -1;  // query, edge, then interior samples in order
        int intervals = 0;
        float ground = 0;
        bool checkingReach = false;
        double rate = 0, y = 0;
    };

    // One terrain read per call. Sample at grid resolution or finer, up to
    // half a metre apart, and stop as soon as the section reaches daylight.
    Contact Batter(const Edge& e, double x, double z, const Ground& ground, size_t* n, Trace& t) const {
        if (t.next == -1) {
            if (!Read(ground, x, z, &t.ground, n)) return Contact::Missing;
            const bool cut = t.ground > e.y;
            const double ratio = cut ? p_.cutSlope : p_.fillSlope;
            if (ratio <= 0) return Contact::Daylight;
            t.rate = (cut ? 1.0 : -1.0) / ratio;
            t.y = e.y + t.rate * e.d;
            if ((t.ground - t.y) * t.rate <= 0) return Contact::Daylight;
            t.intervals = std::max(1, int(std::ceil(e.d / std::min(0.5, p_.cell))));
            t.next = 0;
            return Contact::Pending;
        }
        const double fraction = double(t.next) / t.intervals;
        float g;
        if (!Read(ground, e.x + (x - e.x) * fraction, e.z + (z - e.z) * fraction, &g, n))
            return Contact::Missing;
        if ((g - (e.y + t.rate * e.d * fraction)) * t.rate <= 0) return Contact::Daylight;
        return ++t.next == t.intervals ? Contact::Active : Contact::Pending;
    }

    Params p_;
    Exact exact_;
    std::vector<stake::Feature> f_;
    std::vector<std::vector<padtrim::Edge>> outlines_;
    std::vector<Prim> prim_;
    std::vector<int> all_;
};

class Job {
public:
    // false: nothing to do (see Result().error)
    bool Start(const stake::Design& d, const Params& pr = Params(), const stake::Design* controls = nullptr,
               const std::vector<std::vector<double>>* sections = nullptr) {
        Cancel();
        if (pr.remaining) {
            r_.startedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
        }
        s_.Set(d, pr);
        const Params& p = s_.Used();
        r_.f.resize(d.f.size());
        for (size_t i = 0; i < d.f.size(); i++) { r_.f[i].name = d.f[i].name; r_.f[i].pad = d.f[i].pad; r_.f[i].colour = d.f[i].area; }
        if (controls && controls->f.size() == d.f.size()) {
            cuts_.resize(d.f.size());
            for (size_t i = 0; i < d.f.size(); ++i) {
                const auto& road = controls->f[i];
                const auto& path = d.f[i];
                if (road.pad || road.closed || road.unlinked || road.pts.size() < 2 ||
                    path.pad || path.closed || path.unlinked || path.pts.size() < 2) continue;
                auto& cuts = cuts_[i];
                if (sections && i < sections->size()) cuts = (*sections)[i];
                if (cuts.empty() && road.pts.size() == path.pts.size()) {
                    // No curve fit. Only use raw indices if the paths coincide.
                    for (size_t k = 0; k < path.pts.size(); ++k) {
                        if (road.pts[k].x != path.pts[k].x || road.pts[k].z != path.pts[k].z) break;
                        cuts.push_back(double(k));
                    }
                }
                if (cuts.size() != road.pts.size() || cuts.front() < 0 || cuts.back() > path.pts.size() - 1 ||
                    std::adjacent_find(cuts.begin(), cuts.end(), [](double a, double b){ return !(a < b); }) != cuts.end() ||
                    std::adjacent_find(path.pts.begin(), path.pts.end(), [](const auto& a, const auto& b){
                        return !Surface::Finite(a) || !Surface::Finite(b) || (a.x == b.x && a.z == b.z);
                    }) != path.pts.end()) continue;
                r_.f[i].legs.resize(cuts.size() - 1);
            }
        }

        // the tiles (kTile x kTile cells) each pad / road segment can touch: empty country costs nothing
        const double tm = kTile * p.cell, reach = s_.Slopes() ? p.maxReach : 0, halfDiag = tm * 0.7072;
        std::map<std::pair<int, int>, std::vector<int>> m;
        size_t refs = 0;
        for (size_t k = 0; k < s_.prim_.size(); k++) {
            const auto& pm = s_.prim_[k];
            const double grow = reach + (pm.pad ? 0 : pm.half > 0 ? pm.half : p.roadHalf);
            const double x0 = std::floor((pm.x0 - grow) / tm), x1 = std::floor((pm.x1 + grow) / tm);
            const double z0 = std::floor((pm.z0 - grow) / tm), z1 = std::floor((pm.z1 + grow) / tm);
            if (!(std::fabs(x0) < 1e6 && std::fabs(x1) < 1e6 && std::fabs(z0) < 1e6 && std::fabs(z1) < 1e6) ||
                (x1 - x0 + 1) * (z1 - z0 + 1) > kMaxTiles) return Fail("the design is too large for this grid size");
            for (int tz = int(z0); tz <= int(z1); tz++)
                for (int tx = int(x0); tx <= int(x1); tx++) {
                    if (!pm.pad) {                              // a long diagonal leg: only the tiles along it
                        double t;
                        const auto& pts = s_.f_[pm.feature].pts;
                        if (Surface::Near(pts[pm.seg], pts[(pm.seg + 1) % pts.size()], (tx + 0.5) * tm, (tz + 0.5) * tm, &t) > grow + halfDiag) continue;
                    }
                    m[{tz, tx}].push_back(int(k));
                    if (m.size() > kMaxTiles || ++refs > 4 * kMaxTiles) return Fail("the design is too large for this grid size");
                }
        }
        ids_.reserve(refs);
        tiles_.reserve(m.size());
        for (auto& kv : m) {
            tiles_.push_back({kv.first.second, kv.first.first, ids_.size(), kv.second.size()});
            ids_.insert(ids_.end(), kv.second.begin(), kv.second.end());
        }
        running_ = !tiles_.empty();
        done_ = !running_;
        return true;
    }

    // Reads at most maxSamples ground points and, if maxMs > 0, stops after about that
    // long. Returns progress 0..1.
    float Step(const Ground& ground, size_t maxSamples, double maxMs = 0) {
        if (!running_) return Progress();
        using Clock = std::chrono::steady_clock;
        const Clock::time_point t0 = Clock::now();
        const Params& p = s_.Used();
        const size_t maxCells = maxSamples < SIZE_MAX / 16 ? maxSamples * 8 + 64 : SIZE_MAX;   // geometry costs too
        size_t used = 0, seen = 0;
        while (tile_ < tiles_.size()) {
            if (used >= maxSamples || seen >= maxCells) break;
            if (maxMs > 0 && seen && std::chrono::duration<double, std::milli>(Clock::now() - t0).count() >= maxMs) break;
            const Tile& t = tiles_[tile_];
            const double x = (double(t.tx) * kTile + cell_ % kTile + 0.5) * p.cell;
            const double z = (double(t.tz) * kTile + cell_ / kTile + 0.5) * p.cell;
            seen++;
            if (!Cell(x, z, ids_.data() + t.first, t.count, ground, &used)) continue;
            if (++cell_ == kTile * kTile) { cell_ = 0; tile_++; }
        }
        r_.samples += used;
        Sum();
        if (tile_ >= tiles_.size()) { running_ = false; done_ = true; r_.completed = Clock::now(); }
        return Progress();
    }

    bool Running() const { return running_; }
    bool Done() const { return done_; }
    float Progress() const {
        if (done_) return 1;
        if (tiles_.empty()) return 0;
        return float(double(tile_ * kTile * kTile + cell_) / double(tiles_.size() * kTile * kTile));
    }
    // complete once Done(); a running total before that
    const Report& Result() const { return r_; }
    const Surface& Design() const { return s_; }
    void SetExact(Exact e) { s_.SetExact(std::move(e)); }   // before Start; kept until changed
    void Cancel() { trace_ = {}; r_ = Report(); cuts_.clear(); tiles_.clear(); ids_.clear(); tile_ = 0; cell_ = 0; running_ = false; done_ = false; }

private:
    static constexpr int kTile = 16;
    static constexpr size_t kMaxTiles = 200000;         // about 12 km2 at 0.5 m
    struct Tile { int tx, tz; size_t first, count; };

    bool Fail(const char* why) { Cancel(); r_.error = why; return false; }

    void Add(Totals& t, double depth, double a) const {
        if (depth > 0) { t.cut += depth * a; t.maxCut = std::max(t.maxCut, depth); }
        else { t.fill -= depth * a; t.maxFill = std::max(t.maxFill, -depth); }
        t.cutTonnes = t.cut * s_.Used().density;
        t.fillTonnes = t.fill * s_.Used().density;
    }
    template<class Fn>
    void Record(int f, double station, double x, double z, Fn update) {
        auto& row = r_.f[f];
        update(row);
        if (row.legs.empty()) return;
        // The winning segment and interpolation fraction come from the same
        // nearest-point test as the footprint or shoulder. A clamped parameter
        // at the start can be on the boundary or on the rounded cap behind it.
        const auto& cuts = cuts_[f];
        if (station < cuts.front() || station >= cuts.back()) return;
        if (station == 0) {
            const auto& p = s_.f_[f].pts;
            if ((x-p[0].x)*(p[1].x-p[0].x) + (z-p[0].z)*(p[1].z-p[0].z) < 0) return;
        }
        const auto end = std::upper_bound(cuts.begin(), cuts.end(), station);
        update(row.legs[size_t(end - cuts.begin() - 1)]);
    }
    bool Cell(double x, double z, const int* ids, size_t n, const Ground& ground, size_t* used) {
        const Params& p = s_.Used();
        const double a = p.cell * p.cell;
        int f = -1;
        double y = 0, station = 0;
        float g = 0;
        if (trace_.next == -1 && s_.Top(x, z, ids, n, &f, &y, &station)) {
            const bool valid = Surface::Read(ground, x, z, &g, used);
            if (valid && p.remaining) r_.Observe({float(x), float(z), g});
            Record(f, station, x, z, [&](Totals& t) {
                t.cells++; t.area += a;
                const auto grade = valid ? Classify(g, y, p.tolerance) : Grade::Missing;
                if (grade == Grade::Missing) { ++t.missing; return; }
                const double depth = g - y;
                t.maxFootprintError = std::max(t.maxFootprintError, std::fabs(depth));
                if (!p.remaining || grade != Grade::OnGrade) Add(t, depth, a);
                switch (grade) {
                    case Grade::OnGrade: ++t.onGrade; break;
                    case Grade::Cut: ++t.unfinishedCut; break;
                    case Grade::Fill: ++t.unfinishedFill; break;
                    case Grade::Missing: break;
                }
            });
            return true;
        }
        if (trace_.next == -1 && (!s_.Slopes() || !s_.NearestEdge(x, z, ids, n, &edge_))) return true;
        if (trace_.checkingReach) {
            const double distance = std::min(p.maxReach, edge_.d + (++trace_.next) * std::min(0.5, p.cell));
            const double scale = distance / edge_.d;
            if (!Surface::Read(ground, edge_.x + (x - edge_.x) * scale, edge_.z + (z - edge_.z) * scale, &g, used)) {
                Record(edge_.feature, edge_.station, x, z, [](Totals& t){ ++t.missingBand; });
            } else if ((g - (edge_.y + trace_.rate * distance)) * trace_.rate > 0) {
                if (distance < p.maxReach) return false;
                Record(edge_.feature, edge_.station, x, z, [](Totals& t){ ++t.clipped; });
            }
        } else {
            const auto contact = s_.Batter(edge_, x, z, ground, used, trace_);
            if (contact == Surface::Contact::Pending) return false;
            if (contact == Surface::Contact::Missing)
                Record(edge_.feature, edge_.station, x, z, [](Totals& t){ ++t.missingBand; });
            if (contact == Surface::Contact::Active) {
                const double depth = trace_.ground - trace_.y;
                Record(edge_.feature, edge_.station, x, z, [&](Totals& t) {
                    t.slopeArea += a;
                    if (!(p.remaining && std::fabs(depth) <= p.tolerance)) Add(t, depth, a);
                });
                if (edge_.d > p.maxReach - p.cell && edge_.d > 0) {
                    trace_.checkingReach = true;
                    trace_.next = 0;
                    return false;
                }
            }
        }
        trace_ = {};
        return true;
    }
    void Sum() {
        Totals s;
        for (const auto& f : r_.f) s.Include(f);
        r_.total = s;
    }

    Surface s_;
    Surface::Edge edge_;
    Surface::Trace trace_;
    Report r_;
    std::vector<std::vector<double>> cuts_;
    std::vector<Tile> tiles_;
    std::vector<int> ids_;
    size_t tile_ = 0;
    int cell_ = 0;
    bool running_ = false, done_ = false;
};

}  // namespace vol
