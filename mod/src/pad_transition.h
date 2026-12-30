// An explicitly linked road end and a triangulated convex pad. The pad stays
// intact, and only the road changes. The fitted object owns its geometry.
#pragma once
#include "junction.h"
#include "stakeout.h"
#include <map>

namespace junction {

struct PadTransition {
    Road road;
    stake::Feature pad;
    bool atEnd = false;
    double exit = 0, finish = 0, grade = 0;
    using Blade = Fork::Blade;

    double Station(double t) const { return atEnd ? road.End()-t : road.surface.roadStart+t; }
    double Distance(double s) const { return atEnd ? road.End()-s : s-road.surface.roadStart; }

    // As in Fork, each anchor supplies a pair of rounded grade cones tangent
    // to the adjoining face. On a straight triangle edge the anchor moves
    // linearly. Minimize over the whole segment so even a long oblique edge
    // meets the pad exactly between vertices, with no sampling interval.
    struct Bound {
        double x,z,r,y,dx,dz,dr,dy,invLength,shift;
        double Value(double px, double pz, double g) const {
            const double u = px-x, v = pz-z;
            const double along = (u*dx+v*dz-r*dr)*invLength;
            const double a = u-along*dx, b = v-along*dz, c = r+along*dr;
            // Minimize y + t*dy + g*distance to the lifted segment.
            const double t = std::clamp(along-shift*std::sqrt(a*a+b*b+c*c),0.,1.);
            const double ex = u-t*dx, ez = v-t*dz, er = r+t*dr;
            return y+t*dy+g*std::sqrt(ex*ex+ez*ez+er*er);
        }
    };
    std::vector<Bound> upper, lower; // lower bounds stored inverted
    void Bounds(double x,double z,double& lo,double& hi) const {
        hi = std::numeric_limits<double>::infinity(); lo = -hi;
        for (const auto& q : upper) hi = std::min(hi,q.Value(x,z,grade));
        for (const auto& q : lower) lo = std::max(lo,-q.Value(x,z,grade));
    }

    bool Height(double x,double z,double* out) const {
        if (!out || upper.empty() || !std::isfinite(x) || !std::isfinite(z)) return false;
        double y;
        if (!stake::PadTop(pad,x,z,&y)) {
            bank::Where w;
            if (!bank::Height(road.surface,x,z,&y,&w) || !road.Contains(w,x,z)) return false;
            if (Distance(w.s) < finish) {
                double lo,hi;
                Bounds(x,z,lo,hi);
                if (lo > hi+1e-7) return false;
                const double band = std::min(Fork::feather,(hi-lo)*.5);
                y = -Fork::SmoothMax(-hi,-Fork::SmoothMax(lo,y,band),band);
            }
        }
        if (!std::isfinite(y)) return false;
        *out = y;
        return true;
    }

    bool HeightGrad(double x,double z,double* h,double* gx,double* gz,double step=.125) const {
        double y;
        if (!h || !(step>0) || !std::isfinite(step) || !Height(x,z,&y)) return false;
        auto slope = [&](double dx,double dz,double& result) {
            double a=y,b=y;
            const int plus = Height(x+dx,z+dz,&a);
            const int minus = Height(x-dx,z-dz,&b);
            if (!plus && !minus) return false;
            result = (a-b)/((plus+minus)*step);
            return std::isfinite(result);
        };
        double dx,dz;
        if ((gx && !slope(step,0,dx)) || (gz && !slope(0,step,dz))) return false;
        *h=y;
        if (gx) *gx=dx;
        if (gz) *gz=dz;
        return true;
    }

    bool SampleBlade(double x,double z,double halfX,double halfZ,Blade* out,double overhang=0,double halfBlade=0) const {
        Blade b;
        if (!out || !std::isfinite(halfX) || !std::isfinite(halfZ) ||
            !(overhang >= 0) || !std::isfinite(overhang) || !Height(x,z,&b.centre)) return false;
        if (!Road::LocalBlade(road.surface,road.width,x,z,halfX,halfZ,overhang,halfBlade)) return false;
        auto tip = [&](double px,double pz,double& y) {
            if (Height(px,pz,&y)) return true;
            // Only a lateral road shoulder can support an overhanging tip.
            bank::Where w;
            if (!overhang || !bank::Locate(road.surface,px,pz,&w)) return false;
            const double half = road.Half(w.s,w.off);
            const double margin = Road::TipMargin(overhang,halfBlade,half);
            if (!road.Contains(w,px,pz,margin)) return false;
            const double off = std::copysign(half,w.off);
            const double ex = w.fx-off*w.tz, ez = w.fz+off*w.tx;
            const double gap = std::hypot(ex-px,ez-pz);
            return gap <= margin+1e-7 && Road::TipHeight(w,half,gap,
                [this](double x,double z,double* h){return Height(x,z,h);},y);
        };
        if (!tip(x+halfX,z+halfZ,b.plus) || !tip(x-halfX,z-halfZ,b.minus)) return false;
        *out=b;
        return true;
    }
};

inline bool BuildPad(Road road,stake::Feature pad,Options options,PadTransition* out,std::string* error=nullptr) {
    if (error) error->clear();
    auto fail = [&](const char* reason) { if (error) *error=reason; return false; };
    if (!out || !(options.length >= 0 && std::isfinite(options.length)) ||
        !(options.gradeLimit > 0 && options.gradeLimit <= 1)) return fail("Invalid pad transition settings");
    if (road.surface.closed || road.surface.el.empty() || !(road.width>0 && std::isfinite(road.width)) ||
        !(road.surface.roadStart>=0 && road.End()>road.surface.roadStart &&
          road.End()<=road.surface.total && std::isfinite(road.surface.total))) return fail("Invalid open road");
    double prev=-1;
    for (const auto& [at,w,shift] : road.surface.widths) {
        if (!(at>=0 && at>prev && at<=road.surface.total && w>0 && std::isfinite(w) && bank::ValidSides({w,shift}))) return fail("Invalid road width");
        prev=at;
    }
    if (stake::Trimmed(pad))
        return fail("Road transitions need a whole pad. Increase Pad max edge or set it to 0");
    if (!pad.pad || !pad.shapedPad || pad.tri.empty() || !pad.trimmedTop.Empty())
        return fail("Choose a triangulated pad");
    road.surface.halfWidth=0;
    PadTransition f;
    f.road=std::move(road);
    f.atEnd=options.atEnd;
    f.pad=std::move(pad);
    const auto& surface=f.road.surface;
    const auto& pts=f.pad.pts;
    const double length=f.road.End()-surface.roadStart;
    // A boundary point can lie between hull vertices and have its own
    // elevation. Use the actual unpaired triangle edges, not the hull chord.
    struct Side { int i,j; double gx,gz,span=0; };
    std::map<std::pair<int,int>,Side> sides;
    double steepest=0;
    for (auto tri : f.pad.tri) {
        for (int id : tri) if (id<0 || size_t(id)>=pts.size()) return fail("Invalid pad triangle");
        const auto &a=pts[tri[0]], &b=pts[tri[1]], &c=pts[tri[2]];
        const double dx=b.x-a.x, dz=b.z-a.z, ex=c.x-a.x, ez=c.z-a.z;
        const double det=dx*ez-dz*ex;
        if (!(std::abs(det)>1e-9)) return fail("Degenerate pad triangle");
        const double gx=((b.y-a.y)*ez-(c.y-a.y)*dz)/det;
        const double gz=((c.y-a.y)*dx-(b.y-a.y)*ex)/det;
        const double slope=std::hypot(gx,gz);
        if (!(slope<options.gradeLimit)) return fail("Pad face exceeds transition grade");
        steepest=std::max(steepest,slope);
        for (int j=0;j<3;j++) {
            const int u=tri[j],v=tri[(j+1)%3];
            const std::pair<int,int> key=std::minmax(u,v);
            if (!sides.erase(key)) sides.emplace(key,det>0 ? Side{u,v,gx,gz} : Side{v,u,gx,gz});
        }
    }
    if (sides.size()<3) return fail("Missing pad boundary");
    // On a non-planar pad taper rounding to zero at corners. Distance
    // from edge point t to any other edge is at least span*min(t,1-t)
    // by convexity and the supporting line of that other edge.
    for (auto& [key,p] : sides) {
        const auto &a=pts[p.i], &b=pts[p.j];
        p.span=std::numeric_limits<double>::infinity();
        for (const auto& [other,q] : sides) {
            if (&p==&q) continue;
            const auto &c=pts[q.i], &d=pts[q.j];
            const double dx=d.x-c.x,dz=d.z-c.z;
            const auto dist=[&](const stake::P& v){return ((v.x-c.x)*dz-(v.z-c.z)*dx)/std::hypot(dx,dz);};
            const double da=dist(a),db=dist(b);
            if (da>1e-7 || db>1e-7) return fail("Pad must be convex");
            if (std::abs(p.gx-q.gx)+std::abs(p.gz-q.gz)<1e-10 &&
                std::abs(c.y-a.y-p.gx*(c.x-a.x)-p.gz*(c.z-a.z))<1e-9) continue;
            const double span=std::abs(da)+std::abs(db);
            p.span=std::min(p.span,span>1e-10 ? span : std::hypot(b.x-a.x,b.z-a.z));
        }
    }
    auto inside = [&](double t) {
        double x,z,y,tx,tz;
        return bank::At(surface,f.Station(t),&x,&z,&y,&tx,&tz) && stake::PadTop(f.pad,x,z,&y);
    };
    if (!inside(0)) return fail("Move the road end onto the pad");
    double hi=0;
    while (hi<length && inside(hi)) {
        if (hi>=200) return fail("Road overlaps the pad for more than 200 m");
        f.exit=hi;
        hi=std::min(length,hi+.25);
    }
    if (inside(hi)) return fail("Road never leaves the pad");
    for (int i=0;i<32;i++) {
        const double mid=(hi+f.exit)*.5;
        if (inside(mid)) f.exit=mid; else hi=mid;
    }

    auto fit = [&](double g) {
        if (!(g>steepest+1e-6)) return false;
        f.grade=g;
        f.upper.clear(); f.lower.clear();
        for (const auto& [key,p] : sides) {
            const auto &a=pts[p.i], &b=pts[p.j];
            const double slope=std::hypot(p.gx,p.gz);
            const double slack=std::sqrt(g*g-slope*slope);
            // Shifting a cone inward by its tangent offset can consume
            // at most radius*g*(g+slope)/slack of the vertical clearance.
            // Reserve half the available clearance for the opposite bound.
            const double rate=p.span*(g-steepest)*slack/(2*g*(g+slope));
            const double end=std::min(.5,Fork::radius/rate);
            const double maxRadius=std::min(Fork::radius,rate*.5);
            auto segment = [&](double t0,double t1,double r0,double r1) {
                if (t0==t1) return true;
                for (double sign : {1.,-1.}) {
                    const double shift=sign*r0/slack, ds=sign*(r1-r0)/slack;
                    const double x=std::lerp(a.x,b.x,t0)-shift*p.gx;
                    const double z=std::lerp(a.z,b.z,t0)-shift*p.gz;
                    const double y=sign*std::lerp(a.y,b.y,t0)-r0*g*g/slack;
                    const double dx=(b.x-a.x)*(t1-t0)-ds*p.gx;
                    const double dz=(b.z-a.z)*(t1-t0)-ds*p.gz;
                    const double dy=sign*(b.y-a.y)*(t1-t0)-(r1-r0)*g*g/slack;
                    const double dr=r1-r0, len2=dx*dx+dz*dz+dr*dr;
                    const double den=g*g*len2-dy*dy;
                    if (!(den>0)) return false;
                    (sign>0 ? f.upper : f.lower).push_back({x,z,r0,y,dx,dz,dr,dy,1/len2,dy/std::sqrt(den*len2)});
                }
                return true;
            };
            if (!segment(0,end,0,maxRadius) || !segment(end,1-end,maxRadius,maxRadius) ||
                !segment(1-end,1,maxRadius,0)) return false;
        }
        return true;
    };
    if (!fit(options.gradeLimit)) return fail("Could not fit pad grade");
    auto clear = [&](double t) {
        const auto s=f.Station(t);
        bank::Edge l,r;
        if (!bank::Edges(surface,s,f.road.Half(s),&l,&r)) return false;
        // Bounds are grade-Lipschitz and each lane of this cross-section is linear.
        // Reserve enough clearance for the spaces between our samples. The steeper lane sets
        // it, whether the slope comes from a bank, the road's crown or one leg's crossfall.
        const auto lanes=bank::LanesAt(surface,s);
        const double gap=(f.grade+std::max(std::abs(lanes.left),std::abs(lanes.right)))*std::hypot(l.x-r.x,l.z-r.z)/128;
        for (int i=0;i<=64;i++) {
            const double u=i/64.;
            bank::Edge at;
            if (!bank::Across(surface,s,f.road.Half(s),u,&at)) return false;
            const double x=at.x, z=at.z, y=at.y;
            double lo,hi;
            if (stake::PadTop(f.pad,x,z,&lo)) return false;
            f.Bounds(x,z,lo,hi);
            if (!(y>=lo+Fork::feather+gap && y<=hi-Fork::feather-gap)) return false;
        }
        return true;
    };
    if (options.length) {
        f.finish=f.exit+options.length;
        if (f.finish>length || !clear(f.finish)) return fail("Increase transition length or adjust road heights");
        double low=steepest, high=options.gradeLimit;
        for (int i=0;i<12;i++) {
            const double mid=(low+high)*.5;
            if (fit(mid) && clear(f.finish)) high=mid; else low=mid;
        }
        if (!fit(high)) return fail("Could not fit pad transition");
    } else {
        f.finish=std::min(length,f.exit+1);
        while (!clear(f.finish)) {
            if (f.finish>=length || f.finish>=f.exit+100) return fail("Insufficient length for pad transition");
            f.finish=std::min(length,f.finish+.5);
        }
    }
    // A later re-entry would cause a jump from the original road back
    // onto the pad. For each interval prove the whole swept cross-section
    // is outside a separating axis, subdividing only near the boundary.
    // The centre travels at unit speed. Above a straight or arc element
    // the additional motion is bounded by taper and rotation of the edge.
    auto separate = [&](auto&& self,double a,double b,double curvature,int depth)->bool {
        double x,z,y,tx,tz;
        const double m=(a+b)*.5, half=std::max(f.road.Half(m,1),f.road.Half(m,-1)); // the wider side covers both
        if (!bank::At(surface,m,&x,&z,&y,&tx,&tz)) return false;
        const double travel=(b-a)*.5*(1+half*curvature)+std::max(std::abs(f.road.Half(a,1)-f.road.Half(b,1)),
                                                               std::abs(f.road.Half(a,-1)-f.road.Half(b,-1)))*.5;
        double low=std::numeric_limits<double>::infinity(), high=-low;
        for (const auto& [key,p] : sides) {
            const auto &u=pts[p.i], &v=pts[p.j];
            const double dx=v.x-u.x,dz=v.z-u.z;
            const double outside=(x-u.x)*dz-(z-u.z)*dx;
            if (outside>travel*std::hypot(dx,dz)+half*std::abs(dx*tx+dz*tz)) return true;
            const double along=(u.x-x)*tx+(u.z-z)*tz;
            low=std::min(low,along); high=std::max(high,along);
        }
        if (low>travel || high<-travel) return true;
        if (depth==0 || b-a<.001) return false;
        return self(self,a,m,curvature,depth-1) && self(self,m,b,curvature,depth-1);
    };
    for (const auto& e : surface.el) {
        double a=std::max(e.s0,f.atEnd ? surface.roadStart : f.Station(f.finish));
        const double b=std::min(e.s0+e.len,f.atEnd ? f.Station(f.finish) : f.road.End());
        if (b<=a) continue;
        const double curvature=e.arc ? 1./e.R : 0.;
        for (const auto& w : surface.widths) if (w.first>a && w.first<b) {
            if (!separate(separate,a,w.first,curvature,20)) return fail("Road returns to this pad");
            a=w.first;
        }
        if (!separate(separate,a,b,curvature,20)) return fail("Road returns to this pad");
    }
    *out=std::move(f);
    return true;
}

inline bool SameShape(const PadTransition& a, const PadTransition& b) {
    const auto& p=a.pad; const auto& q=b.pad;
    return a.atEnd==b.atEnd && a.exit==b.exit && a.finish==b.finish && a.grade==b.grade && SameShape(a.road,b.road) &&
        p.area==q.area && p.ring==q.ring && p.tri==q.tri && p.trimmedTop.tri==q.trimmedTop.tri &&
        std::equal(p.pts.begin(),p.pts.end(),q.pts.begin(),q.pts.end(),
            [](const stake::P& u,const stake::P& v) { return u.x==v.x && u.z==v.z && u.y==v.y; }) &&
        std::equal(p.trimmedTop.v.begin(),p.trimmedTop.v.end(),q.trimmedTop.v.begin(),q.trimmedTop.v.end(),
            [](const auto& u,const auto& v) { return u.x==v.x && u.z==v.z && u.y==v.y; });
}

} // namespace junction
