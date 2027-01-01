// pad_slope.h - cut and fill faces around a pad, as the world overlay draws them (DT-0563). Each face follows
// road_slope::Trace from the pad's actual boundary to first ground contact. Ownership is volumes.h's: a spot belongs
// to the nearest pad edge or road shoulder, so faces meet at inside corners and stop beside a road or another pad.
// Display only: guidance, quantities and the design never read it. No game, no ImGui.
// Tested by tests/pad_slope_test.cpp.
#pragma once
#include "road_slope.h"
#include "stakeout.h"
#include <map>
#include <numbers>
#include <vector>

namespace pad_slope {

using road_slope::Section;
using road_slope::Settings;

struct Face {
    Section from, to;
    bool bar=false;     // a crossbar along `to`
    bool edge=true;     // an outer line. None where two faces meet.
};

inline constexpr double kStep=1, kBar=3;        // metres along the boundary
inline constexpr double kOnGrade=.005;          // a smaller step has no face worth drawing
inline constexpr double kTouch=1e-3;            // closer to another surface than this is a shared edge

struct Edge {
    stake::P a, b;
    double nx=0, nz=0, length=0;                // outward in plan
};
// Boundary of the kept triangles. A point between two corners can have its own height, so the corner ring is not enough.
inline std::vector<Edge> Boundary(const stake::Feature& pad) {
    std::vector<Edge> out;
    if (!pad.pad || pad.unlinked) return out;
    for (const auto& q : pad.pts) if (!std::isfinite(q.x) || !std::isfinite(q.z) || !std::isfinite(q.y)) return out;
    std::map<std::pair<int,int>,bool> open;     // directed, pad on the left
    auto add=[&](int a,int b) { if (!open.erase({b,a})) open[{a,b}]=true; };
    auto cross=[&](int a,int b,int c) {
        const auto &p=pad.pts[a], &q=pad.pts[b], &r=pad.pts[c];
        return (q.x-p.x)*(r.z-p.z)-(q.z-p.z)*(r.x-p.x);
    };
    for (auto t : pad.tri) {
        const double area=cross(t[0],t[1],t[2]);
        if (std::abs(area)<1e-9) continue;
        if (area<0) std::swap(t[1],t[2]);
        for (int i=0;i<3;++i) add(t[i],t[(i+1)%3]);
    }
    if (pad.tri.empty() && !pad.shapedPad) {
        const int n=int(stake::Ring(pad));
        double area=0;
        for (int i=1;i+1<n;++i) area+=cross(0,i,i+1);
        if (n>2 && std::abs(area)>1e-9) for (int i=0;i<n;++i) {
            const int j=(i+1)%n;
            area>0 ? add(i,j) : add(j,i);
        }
    }
    for (const auto& [ids,_] : open) {
        Edge e{pad.pts[ids.first],pad.pts[ids.second]};
        const double dx=e.b.x-e.a.x, dz=e.b.z-e.a.z;
        e.length=std::hypot(dx,dz);
        if (e.length<1e-6) continue;
        e.nx=dz/e.length; e.nz=-dx/e.length;
        out.push_back(e);
    }
    return out;
}

// Other design near one pad, and the pad's own boundary.
class Neighbours {
public:
    // half(feature): a road's half width where its projection has none of its own
    template<class Half>
    Neighbours(const std::vector<stake::Feature>& f, size_t self, const std::vector<Edge>& own, double reach, Half half) {
        double x0=1e300,z0=1e300,x1=-1e300,z1=-1e300;
        for (const auto& e : own) for (const auto& q : {e.a,e.b}) {
            x0=std::min(x0,q.x); x1=std::max(x1,q.x); z0=std::min(z0,q.z); z1=std::max(z1,q.z);
        }
        // A slope gets at most `reach` out, and only a surface nearer than that to it matters.
        auto close=[&](const stake::P& a,const stake::P& b,double more) {
            const double m=2*reach+more+.01;
            return std::max(a.x,b.x)>=x0-m && std::min(a.x,b.x)<=x1+m && std::max(a.z,b.z)>=z0-m && std::min(a.z,b.z)<=z1+m;
        };
        for (const auto& e : own) lines_.push_back({e.a,e.b,-1});
        for (size_t i=0;i<f.size();++i) {
            if (i==self || f[i].unlinked) continue;
            if (f[i].pad) {
                bool any=false;
                for (const auto& e : Boundary(f[i])) if (close(e.a,e.b,0)) { lines_.push_back({e.a,e.b,-1}); any=true; }
                // A bigger pad can surround this one with every edge out of reach.
                if (!any && !f[i].pts.empty()) {
                    auto lo=f[i].pts[0], hi=lo;
                    for (const auto& q : f[i].pts) {
                        lo.x=std::min(lo.x,q.x); lo.z=std::min(lo.z,q.z); hi.x=std::max(hi.x,q.x); hi.z=std::max(hi.z,q.z);
                    }
                    any=close(lo,hi,0);
                }
                if (any) pads_.push_back(&f[i]);
                continue;
            }
            const auto& p=f[i].pts;
            const size_t legs=f[i].closed && p.size()>2 ? p.size() : p.empty() ? 0 : p.size()-1;
            for (size_t k=0;k<legs;++k) {
                const auto &a=p[k], &b=p[(k+1)%p.size()];
                const double w=half(i), wide=std::max({w,a.projectedHalf+std::abs(a.projectedShift),b.projectedHalf+std::abs(b.projectedShift)});
                if (close(a,b,wide)) lines_.push_back({a,b,w});
            }
        }
    }
    // How far a slope can run from here before another edge or shoulder is nearer. 0 on or beside another surface.
    double Limit(const bank::Edge& p,double dx,double dz,double reach) const {
        double y;
        for (const auto* pad : pads_)
            if (stake::PadTop(*pad,p.x+dx*kTouch,p.z+dz*kTouch,&y)) return 0;
        for (const auto& line : lines_) {
            // The distance changes no faster than the slope advances, so once nearer it stays nearer.
            auto clear=[&](double d) { return Distance(line,p.x+dx*d,p.z+dz*d)>=d-1e-6; };
            if (clear(reach)) continue;
            if (!clear(kTouch)) return 0;
            double lo=kTouch;
            while (reach-lo>1e-4) { const double mid=(lo+reach)*.5; (clear(mid) ? lo : reach)=mid; }
            reach=lo;
        }
        return reach;
    }
private:
    struct Line { stake::P a,b; double half; };         // half < 0: a pad edge
    static double Distance(const Line& l,double x,double z) {
        const double vx=l.b.x-l.a.x, vz=l.b.z-l.a.z, n=vx*vx+vz*vz;
        const double t=n>0 ? std::clamp(((x-l.a.x)*vx+(z-l.a.z)*vz)/n,0.,1.) : 0;
        const double d=std::hypot(x-l.a.x-vx*t,z-l.a.z-vz*t);
        return l.half<0 ? d : std::max(0.,d-stake::RoadHalf(l.a,l.b,t,l.half,x,z));
    }
    std::vector<Line> lines_;
    std::vector<const stake::Feature*> pads_;
};

template<class Half>
std::vector<Face> Build(const std::vector<stake::Feature>& f, size_t self, const eg::Grid& grid, Settings settings, Half half) {
    std::vector<Face> out;
    if (self>=f.size() || !settings.Enabled()) return out;
    const auto edges=Boundary(f[self]);
    if (edges.empty()) return out;
    const Neighbours others(f,self,edges,settings.reach,half);

    struct Spot { bank::Edge at; double dx=0,dz=0,limit=0; int side=0; };       // side: 1 cut, -1 fill, 0 no face
    auto probe=[&](bank::Edge at,double dx,double dz) {
        Spot s{at,dx,dz};
        float ground;
        if (!grid.Height(at.x,at.z,&ground)) return s;
        const double step=ground-at.y;
        if (!(std::abs(step)>=kOnGrade) || !((step>0 ? settings.cut : settings.fill)>0)) return s;
        s.limit=others.Limit(at,dx,dz,settings.reach);
        if (s.limit>kTouch) s.side=step>0 ? 1 : -1;
        return s;
    };
    auto trace=[&](const Spot& s) {
        auto limits=settings;
        limits.reach=s.limit;
        return road_slope::Trace(grid,limits,s.at,s.dx,s.dz,[](const bank::Edge&) { return false; },true);
    };
    auto seam=[&](const Spot& s,const Section& c) { return s.limit<settings.reach && c.length>=s.limit-1e-9; };
    Spot last;
    Section previous;
    auto begin=[&](const Spot& s) { last=s; if (s.side) previous=trace(s); };
    auto join=[&](const Spot& s,bool bar) {             // both on the same side
        if (s.side) {
            const auto next=trace(s);
            Face face{previous,next,bar,!(seam(last,previous) && seam(s,next))};
            // Never stretch a face across ground with no reading.
            if (previous.gap || next.gap) {
                face.from.length=face.to.length=std::min(previous.length,next.length);
                face.from.projected=face.to.projected=0;
            }
            if (face.from.length>0 && face.to.length>0) out.push_back(face);
            previous=next;
        }
        last=s;
    };
    for (const auto& e : edges) {
        auto at=[&](double d) {
            const double t=d/e.length;
            return probe({std::lerp(e.a.x,e.b.x,t),std::lerp(e.a.z,e.b.z,t),std::lerp(e.a.y,e.b.y,t)},e.nx,e.nz);
        };
        const int n=int(std::clamp(std::ceil(e.length/kStep-1e-9),1.,4096.));
        double done=0, bar=0;
        begin(at(0));
        for (int i=1;i<=n;++i) {
            const double end=e.length*i/n;
            const auto next=at(end);
            // Cut turning to fill, the end of the survey, a road shoulder: find the spot, and start again past it.
            for (int k=0;k<4 && last.side!=next.side;++k) {
                double lo=done, hi=end;
                Spot a=last, b=next;
                while (hi-lo>1e-3) {
                    const double mid=(lo+hi)*.5;
                    const auto s=at(mid);
                    if (s.side==a.side) { a=s; lo=mid; } else { b=s; hi=mid; }
                }
                if (lo>done) join(a,true);
                begin(b);
                done=hi; bar=hi;
            }
            if (last.side!=next.side) begin(next);
            else if (end>done) {
                const bool mark=end-bar>=kBar-1e-6 || i==n;
                if (mark) bar=end;
                join(next,mark);
            }
            done=end;
        }
        // An outside corner: fan from this edge to the next one around the pad. Where kept triangles only touch at
        // a point, the next one is the first edge met turning through the ground outside.
        const double back=std::atan2(e.a.z-e.b.z,e.a.x-e.b.x);
        double open=1e300;
        for (const auto& q : edges) if (q.a.x==e.b.x && q.a.z==e.b.z) {
            double turn=std::atan2(q.b.z-q.a.z,q.b.x-q.a.x)-back;
            while (turn<=1e-9) turn+=2*std::numbers::pi;
            open=std::min(open,turn);
        }
        const double turn=open-std::numbers::pi;
        if (open>7 || turn<1e-3) continue;
        const int rays=std::max(1,int(std::ceil(turn*18/std::numbers::pi-1e-9)));       // every 10 degrees or less
        begin(probe({e.b.x,e.b.z,e.b.y},e.nx,e.nz));
        for (int i=1;i<=rays;++i) {
            const double c=std::cos(turn*i/rays), s=std::sin(turn*i/rays);
            const auto next=probe({e.b.x,e.b.z,e.b.y},e.nx*c-e.nz*s,e.nx*s+e.nz*c);
            if (next.side==last.side) join(next,i%3==0 || i==rays);
            else begin(next);
        }
    }
    return out;
}

} // namespace pad_slope
