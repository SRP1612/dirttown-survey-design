// junction.h - one explicitly connected through road and branch. Immutable
// after Build. Geometry only, independent of colour, game stakes and vehicles.
#pragma once
#include "bank.h"
#include <limits>
#include <memory>
#include <string>

namespace junction {

struct Road {
    bank::Surface surface;
    double width = 0; // full width when a station has no override
    double Half(double s) const { return bank::WidthAt(surface, s, width) * .5; }
    // to the edge on the side of off (> 0: left of travel)
    double Half(double s, double off) const { return bank::HalfAt(surface, s, width, off); }
    double End() const { return surface.roadEnd > 0 ? surface.roadEnd : surface.total; }
    bool Contains(const bank::Where& w, double x, double z, double extra = 0) const {
        return ContainsAt(surface, width, w, x, z, extra);
    }
    // Keep steering room when a wide blade already spans both shoulders.
    // Use each tip's local width through tapers.
    static constexpr double kMaxTipMargin = 2.25; // lateral metres per tip
    // Shoulder allowance: a tip may reach one third of the road width past
    // each edge, whatever the blade's own allowance.
    static constexpr double kShoulderShare = 1.0 / 3.0;
    static double ShoulderAllowance(double halfRoad) {
        return halfRoad > 0 && std::isfinite(halfRoad) ? 2*halfRoad*kShoulderShare : 0;
    }
    static double TipMargin(double allowance, double halfBlade, double halfRoad) {
        if (allowance <= 0) return allowance; // no steering allowance (standalone trial)
        const double blade = halfBlade <= halfRoad ? allowance
                                                   : std::min(kMaxTipMargin, allowance + halfBlade - halfRoad);
        return std::max(blade, ShoulderAllowance(halfRoad));
    }
    // Use the fitted cross slope at a join, where the authored bank can
    // differ from the actual surface. Only called for a supported side tip.
    template<class Height>
    static bool TipHeight(const bank::Where& w, double half, double gap, Height height, double& y) {
        const double off = std::copysign(half,w.off);
        const double step = std::min(.125,half);
        const double inner = off-std::copysign(step,off);
        double edge, inside;
        if (!(step>0) || !height(w.fx-off*w.tz,w.fz+off*w.tx,&edge) ||
            !height(w.fx-inner*w.tz,w.fz+inner*w.tx,&inside)) return false;
        y = edge + gap*(edge-inside)/step;
        return std::isfinite(y);
    }
    static bool ContainsAt(const bank::Surface& surface, double width, const bank::Where& w,
                           double x, double z, double extra) {
        const double end = surface.roadEnd > 0 ? surface.roadEnd : surface.total;
        // Locate clamps to the endpoint of an arc. Reject points past its end plane.
        if (!surface.closed) {
            const double along = (x-w.fx)*w.tx + (z-w.fz)*w.tz;
            if ((w.s <= surface.roadStart + 1e-7 && along < -1e-7) ||
                (w.s >= end - 1e-7 && along > 1e-7)) return false;
        }
        return w.s >= surface.roadStart - 1e-7 && w.s <= end + 1e-7 &&
               w.d <= bank::HalfAt(surface,w.s,width,w.off) + extra + 1e-7;
    }
    static double LocalReach(double span) {
        // Allow for the outside centreline of a tight curve when the edge
        // is on the inside. A long trip around a fold is not a local sample.
        return 2*span + 1;
    }
    static bool LocalBlade(const bank::Surface& s, double width, double x, double z,
                           double dx, double dz, double extra, double arm) {
        bank::Where samples[3];
        bool covered[3]{};
        const double span = std::hypot(dx,dz);
        const double sides[] = {0,1,-1};
        for (size_t i=0; i<3; ++i) {
            const double px=x+sides[i]*dx, pz=z+sides[i]*dz;
            auto& w=samples[i];
            if (!bank::Locate(s,px,pz,&w)) continue;
            const double margin = i ? TipMargin(extra,arm,bank::HalfAt(s,w.s,width,w.off)) : 0;
            covered[i]=ContainsAt(s,width,w,px,pz,margin);
            if (!covered[i]) continue;
            // Near a tie, small motion can change the winning leg even when
            // the previous sample was valid. Ignore neighbouring arc seams.
            for (size_t el=0; el<s.el.size(); ++el) {
                if (el==w.el) continue;
                const auto other=bank::Project(s,el,px,pz);
                if (other.d<=w.d+.025 && bank::StationGap(s,w.s,other.s)>LocalReach(span) &&
                    ContainsAt(s,width,other,px,pz,margin)) return false;
            }
            for (size_t j=0; j<i; ++j) {
                if (covered[j] && bank::StationGap(s,w.s,samples[j].s)>LocalReach(std::abs(sides[i]-sides[j])*span))
                    return false;
            }
        }
        return true;
    }
};
struct Options {
    bool atEnd = false;     // true when the last branch point is the tie
    double length = 0;      // metres beyond the centreline exit, 0 selects automatically
    double gradeLimit = .25;
};

struct Fork {
    Road main, branch;
    bool atEnd = false;
    double exit = 0, finish = 0; // distance along branch from the attached end
    double grade = 0; // maximum slope used to extend the main road

    double Station(double t) const {
        return atEnd ? branch.End() - t : branch.surface.roadStart + t;
    }
    double Distance(double station) const {
        return atEnd ? branch.End() - station : station - branch.surface.roadStart;
    }

    // Lateral position as a fraction of the width on that side. Follow the same
    // fraction through tapers so the patch never spills beyond the road edges.
    bank::Edge Point(double t, double u) const {
        const double s = Station(t);
        bank::Edge l, r;
        const bank::Width w = bank::SidesAt(branch.surface, s, branch.width);
        bank::Edges(branch.surface, s, u * (u < 0 ? w.Right() : w.Left()) - w.shift, &l, &r); // Edges adds the shift
        return l;
    }

    // Each point on the shared edge supplies two rounded cones. They touch
    // the main road at the same height and tangent plane. The gradient norm
    // of either cone stays below grade (including across the road).
    struct Anchor {
        double x,z,y,sx,sz,rise,r;
        void Tighten() { sx *= .5; sz *= .5; rise *= .5; r *= .5; }
    };
    std::vector<Anchor> edge;
    static constexpr double radius = 1.5, feather = .08;
    void Bounds(double x,double z,double& low,double& high) const {
        low = -std::numeric_limits<double>::infinity(); high = -low;
        for (const auto& a : edge) {
            const double dx = x-a.x, dz = z-a.z;
            const double d2 = dx*dx + dz*dz + a.sx*a.sx + a.sz*a.sz + a.r*a.r;
            const double dot = 2*(dx*a.sx + dz*a.sz);
            low = std::max(low, a.y + a.rise - grade*std::sqrt(d2-dot));
            high = std::min(high, a.y - a.rise + grade*std::sqrt(d2+dot));
        }
    }
    static double SmoothMax(double a, double b, double band) {
        const double v = band - std::abs(a-b);
        return std::max(a,b) + (v>0 ? v*v/(4*band) : 0.);
    }

private:
    bool Evaluate(double x, double z, double* out, double margin) const {
        if (!out || edge.empty() || !std::isfinite(x) || !std::isfinite(z)) return false;
        bank::Where w;
        double y;
        if (bank::Height(main.surface,x,z,&y,&w) && main.Contains(w,x,z,margin)) {
            if (!std::isfinite(y)) return false;
            *out = y;
            return true;
        }
        if (!bank::Height(branch.surface,x,z,&y,&w) || !branch.Contains(w,x,z,margin)) return false;
        if (Distance(w.s) < finish) {
            double low, high;
            Bounds(x,z,low,high);
            if (low > high + 1e-6) return false;
            const double band = std::min(feather,(high-low)*.5);
            y = -SmoothMax(-high,-SmoothMax(low,y,band),band);
        }
        if (!std::isfinite(y)) return false;
        *out = y;
        return true;
    }

public:
    bool Height(double x, double z, double* out) const {
        return Evaluate(x,z,out,0);
    }

    // Only a tip can borrow the nearest physical edge. Never extend the
    // road past an endpoint, or change the map/volume/centre footprint.
    struct Blade { double centre, plus, minus; };
    template<class Roads, class HeightFn>
    static bool SampleRoads(const Roads& roads, HeightFn height, double x, double z, double halfX,
                            double halfZ, Blade* out, double overhang, double halfBlade) {
        Blade b;
        if (!out || !(overhang >= 0) || !std::isfinite(overhang) ||
            !std::isfinite(halfX) || !std::isfinite(halfZ) || !height(x,z,&b.centre)) return false;
        for (const auto* road : roads)
            if (!Road::LocalBlade(road->surface,road->width,x,z,halfX,halfZ,overhang,halfBlade)) return false;
        auto tip = [&](double px, double pz, double& y) {
            if (height(px,pz,&y)) return true;
            if (overhang == 0) return false;
            double best = std::numeric_limits<double>::infinity();
            bool found = false;
            for (const auto* road : roads) {
                bank::Where w;
                if (!bank::Locate(road->surface,px,pz,&w)) continue;
                const double half = road->Half(w.s,w.off);
                const double margin = Road::TipMargin(overhang,halfBlade,half);
                if (!road->Contains(w,px,pz,margin)) continue;
                const double off = std::copysign(half,w.off);
                const double ex = w.fx-off*w.tz, ez = w.fz+off*w.tx;
                const double gap = std::hypot(ex-px,ez-pz);
                double candidate;
                if (gap <= margin+1e-7 && gap < best && Road::TipHeight(w,half,gap,
                    height,candidate)) {
                    y=candidate; found=true; best=gap;
                }
            }
            return found;
        };
        if (!tip(x+halfX,z+halfZ,b.plus) || !tip(x-halfX,z-halfZ,b.minus)) return false;
        *out = b;
        return true;
    }

    bool SampleBlade(double x, double z, double halfX, double halfZ, Blade* out,
                     double overhang = 0, double halfBlade = 0) const {
        const Road* roads[] = {&main,&branch};
        return SampleRoads(roads,[this](double a,double b,double* h){return Height(a,b,h);},
                           x,z,halfX,halfZ,out,overhang,halfBlade);
    }

    // Differentiate the final surface, including the change in blend. At the
    // branch perimeter, continue the patch just for the difference stencil.
    // Otherwise the two one-sided axes can straddle different slopes. The
    // centre and both tips still require actual coverage.
    bool HeightGrad(double x, double z, double* h, double* gx, double* gz, double step=.125) const {
        double y;
        if (!h || !(step > 0) || !std::isfinite(step) || !Height(x,z,&y)) return false;
        auto derivative = [&](double dx, double dz, double& slope) {
            double a, b;
            bool plus = Height(x+dx,z+dz,&a), minus = Height(x-dx,z-dz,&b);
            if (!plus || !minus) {
                bank::Where w;
                if (bank::Locate(branch.surface,x,z,&w) && branch.Contains(w,x,z)) {
                    if (!plus) plus = Evaluate(x+dx,z+dz,&a,step);
                    if (!minus) minus = Evaluate(x-dx,z-dz,&b,step);
                }
            }
            if (!plus && !minus) return false;
            slope = ((plus ? a : y) - (minus ? b : y)) / (plus && minus ? 2*step : step);
            return std::isfinite(slope);
        };
        double dx, dz;
        if ((gx && !derivative(step,0,dx)) || (gz && !derivative(0,step,dz))) return false;
        *h = y;
        if (gx) *gx = dx;
        if (gz) *gz = dz;
        return true;
    }
};

// Fit once when either road changes. Queries do not allocate or track travel direction.
inline bool Build(Road main, Road branch, Options options, Fork* out, std::string* error = nullptr) {
    if (error) error->clear();
    auto fail = [&](const char* why) { if (error) *error = why; return false; };
    if (!out || branch.surface.closed || !(options.length >= 0) || !std::isfinite(options.length) ||
        !(options.gradeLimit > 0 && options.gradeLimit <= 1)) return fail("Invalid fork settings");
    for (const auto& road : {&main,&branch}) {
        if (road->surface.el.empty() || !(road->width > 0) || !std::isfinite(road->width) ||
            !(road->surface.roadStart >= 0 && road->End() > road->surface.roadStart &&
              road->End() <= road->surface.total && std::isfinite(road->surface.total))) return fail("Invalid road extent");
        double prev = -1;
        for (auto [at,width,shift] : road->surface.widths) {
            if (!(at >= 0 && at <= road->surface.total && at > prev && width > 0 &&
                  std::isfinite(width) && bank::ValidSides({width,shift}))) return fail("Invalid width transition");
            prev = at;
        }
    }
    // Use the actual cross slope up to each edge. Shoulder clamping would
    // halve the slope obtained by central differences on a banked edge.
    main.surface.halfWidth = branch.surface.halfWidth = 0;
    Fork f{std::move(main),std::move(branch),options.atEnd};
    const double length = f.branch.End() - f.branch.surface.roadStart;
    const auto& s = f.main.surface;
    auto inside = [&](double t, bank::Where& w) {
        auto p = f.Point(t,0);
        return bank::Locate(s,p.x,p.z,&w) && f.main.Contains(w,p.x,p.z);
    };
    bank::Where w;
    if (!inside(0,w)) return fail("Branch must start on the through road");
    double lo = 0, hi = 0;
    while (hi < length && inside(hi,w)) {
        if (hi >= 200) return fail("Overlap exceeds 200 m");
        lo = hi;
        hi = std::min(length,hi+.25);
    }
    if (inside(hi,w)) return fail("Branch never clears the through road");
    for (int j=0; j<30; ++j) {
        const double mid = (lo+hi)*.5;
        if (inside(mid,w)) lo = mid; else hi = mid;
    }
    f.exit = lo;
    inside(lo,w);
    if (std::abs(w.d-f.main.Half(w.s,w.off)) > 1e-4) return fail("Expected a side junction");
    const double centre = w.s;
    struct Boundary { double x,z,y,gx,gz; };
    std::vector<Boundary> boundary;
    double lastContact = f.exit;

    // Both edges matter. At a tangential fork the outside corner of the
    // branch can briefly protrude through the opposite edge near its start.
    for (int i=-2000; i<=2000; ++i) {
        const double st = centre + .1*i;
        if (st < s.roadStart || st > f.main.End()) continue;
        bank::Edge left, right;
        bank::Edges(s,st,f.main.Half(st),&left,&right);
        for (const auto& p : {left,right}) {
            bank::Where b;
            if (!bank::Locate(f.branch.surface,p.x,p.z,&b) || !f.branch.Contains(b,p.x,p.z)) continue;
            if (std::abs(i) == 2000) return fail("Overlap exceeds 200 m");
            double y,gx,gz;
            if (!bank::HeightGrad(s,p.x,p.z,&y,&gx,&gz,.025) || !std::isfinite(y) || !std::isfinite(gx) || !std::isfinite(gz))
                return fail("Invalid main road");
            boundary.push_back({p.x,p.z,y,gx,gz});
            lastContact = std::max(lastContact,f.Distance(b.s));
        }
    }
    if (boundary.empty()) return fail("No common edge");
    auto fit = [&](double grade) {
        f.grade = grade;
        f.edge.clear();
        for (const auto& p : boundary) {
            const double slack = grade*grade-p.gx*p.gx-p.gz*p.gz;
            if (!(slack > 1e-8)) return false;
            const double scale = Fork::radius/std::sqrt(slack);
            f.edge.push_back({p.x,p.z,p.y,p.gx*scale,p.gz*scale,scale*grade*grade,Fork::radius});
        }
        // For every lower/upper pair, the least sum of the two distances
        // is the distance between the lifted tips on opposite sides of the
        // query plane (triangle inequality). Reduce rounding locally at sharp
        // grade changes until the two bounds cannot cross anywhere. Shrinking
        // one radius only loosens its bounds, so earlier pairs stay valid.
        for (auto& a : f.edge) for (auto& b : f.edge) {
            if (&a == &b) continue;
            for (;;) {
                const double dx = a.x-b.x+a.sx+b.sx, dz = a.z-b.z+a.sz+b.sz, dr = a.r+b.r;
                if (a.y-b.y+a.rise+b.rise <= grade*std::sqrt(dx*dx+dz*dz+dr*dr)+1e-10) break;
                if (a.r < .09 && b.r < .09) return false;
                if (a.r >= b.r) a.Tighten(); else b.Tighten();
            }
        }
        return true;
    };
    if (!fit(options.gradeLimit)) return fail("Through road is too steep or changes grade too abruptly");
    // Rejoin only where the entire cross-section is clear of the overlap
    // and the original grade already lies inside the bounds with room to spare.
    auto clear = [&](double t) {
        if (t <= lastContact) return false;
        for (int i=-32; i<=32; ++i) {
            const auto p = f.Point(t,i/32.);
            bank::Where a;
            if (!bank::Locate(s,p.x,p.z,&a) || f.main.Contains(a,p.x,p.z)) return false;
            double low, high;
            f.Bounds(p.x,p.z,low,high);
            if (!(p.y >= low+Fork::feather && p.y <= high-Fork::feather)) return false;
        }
        return true;
    };
    if (options.length) {
        f.finish = f.exit+options.length;
        if (f.finish > length || !clear(f.finish)) return fail("Increase transition length or adjust branch elevations");
        // A longer user-specified run should produce a shallower transition.
        double lower = 0, upper = options.gradeLimit;
        for (int i=0; i<12; ++i) {
            const double mid = (lower+upper)*.5;
            if (fit(mid) && clear(f.finish)) upper = mid;
            else lower = mid;
        }
        if (!fit(upper)) return fail("Could not fit branch grade");
    } else {
        f.finish = std::min(length,f.exit+1);
        while (!clear(f.finish)) {
            if (f.finish >= length || f.finish >= f.exit+100) return fail("Insufficient length for branch grade");
            f.finish = std::min(length,f.finish+.5);
        }
    }
    *out = std::move(f);
    return true;
}

// One immutable sampling surface per connected component. Each fit only
// modifies its own branch, up to finish. A middle road can be both a
// branch and the through road for the next junction.
struct Network {
    std::vector<std::shared_ptr<const Fork>> links;
    std::vector<const Road*> roads; // point into the shared immutable fits

    void Add(const std::shared_ptr<const Fork>& f) {
        links.push_back(f);
        for (auto* r : {&f->main,&f->branch})
            if (std::none_of(roads.begin(),roads.end(),[&](auto* a){return a->surface.feature==r->surface.feature;}))
                roads.push_back(r);
    }
    const Fork* At(double x, double z) const {
        if (links.size()==1) return links.front().get();
        const Fork* fallback = nullptr;
        for (const auto& f : links) {
            bank::Where w;
            if (bank::Locate(f->branch.surface,x,z,&w) && f->branch.Contains(w,x,z)) {
                if (f->Distance(w.s) < f->finish) {
                    // Inside the parent, defer to its own fitted surface.
                    bank::Where m;
                    if (!bank::Locate(f->main.surface,x,z,&m) || !f->main.Contains(m,x,z)) return f.get();
                }
                fallback = f.get();
            } else if (!fallback && bank::Locate(f->main.surface,x,z,&w) && f->main.Contains(w,x,z))
                fallback = f.get();
        }
        return fallback;
    }
    bool Height(double x,double z,double* h) const {
        const auto* f = At(x,z);
        return f && f->Height(x,z,h);
    }
    bool HeightGrad(double x,double z,double* h,double* gx,double* gz) const {
        const auto* f = At(x,z);
        return f && f->HeightGrad(x,z,h,gx,gz);
    }
    bool SampleBlade(double x,double z,double dx,double dz,Fork::Blade* out,double margin,double arm) const {
        return Fork::SampleRoads(roads,[this](double a,double b,double* h){return Height(a,b,h);},
                                 x,z,dx,dz,out,margin,arm);
    }
};

// Build fits a join from exactly these, so equal inputs and extents give the same surface.
inline bool SameShape(const Road& a, const Road& b) { return a.width==b.width && bank::SameShape(a.surface,b.surface); }
inline bool SameShape(const Network& a, const Network& b) {
    return a.roads.size()==b.roads.size() &&
        std::equal(a.roads.begin(),a.roads.end(),b.roads.begin(),[](const Road* p,const Road* q) { return SameShape(*p,*q); }) &&
        std::equal(a.links.begin(),a.links.end(),b.links.begin(),b.links.end(),[](const auto& p,const auto& q) {
            return p->atEnd==q->atEnd && p->exit==q->exit && p->finish==q->finish && p->grade==q->grade &&
                SameShape(p->main,q->main) && SameShape(p->branch,q->branch);
        });
}

} // namespace junction
