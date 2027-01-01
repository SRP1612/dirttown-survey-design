// pad_slope.h - cut and fill faces around a pad, as the world overlay draws them (DT-0563). Each face follows
// road_slope::Trace from the pad's actual boundary to first ground contact. Ownership is volumes.h's: a spot belongs
// to the nearest pad edge or road shoulder, so faces meet at inside corners and stop beside a road or another pad.
// Roads count as drawn: their own shoulders, ending flat at the last station. ClipRoad stops a road's faces at the
// same line from the other side.
// Display only: guidance, quantities and the design never read it. No game, no ImGui.
// Tested by tests/pad_slope_test.cpp.
#pragma once
#include "road_slope.h"
#include "stakeout.h"
#include <array>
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

// The stations a road is drawn at, about every metre.
struct Stations {
    double lo=0, hi=0; int n=-1;                // n < 0: no road
    explicit Stations(const bank::Surface& s) : lo(s.roadStart), hi(s.roadEnd) {
        if (hi>lo) n=std::clamp(int(std::ceil(hi-lo)),2,4000);
    }
    double At(int i) const { return lo+(hi-lo)*i/n; }
};
// A road's top as drawn: its left and right edge at each station, without the ones inside a straight stretch.
struct Ribbon {
    std::vector<bank::Edge> left, right;
    bool closed=false;                          // a loop has no ends
};
inline Ribbon RoadRibbon(const bank::Surface& s,double width) {
    Ribbon out;
    out.closed=s.closed;
    const Stations stations(s);
    bank::StationCursor cursor(s);
    auto straight=[](const bank::Edge& a,const bank::Edge& b,const bank::Edge& c) {
        const double dx=c.x-a.x, dz=c.z-a.z, n=std::hypot(dx,dz);
        return n>1e-9 && std::abs((b.x-a.x)*dz-(b.z-a.z)*dx)<=1e-5*n && (b.x-a.x)*(c.x-b.x)+(b.z-a.z)*(c.z-b.z)>0;
    };
    for (int i=0;i<=stations.n;++i) {
        bank::Edge l,r;
        const double at=stations.At(i);
        if (!cursor.Edges(at,bank::WidthAt(s,at,width)*.5,&l,&r) || !std::isfinite(l.x+l.z+r.x+r.z)) return {};
        const size_t n=out.left.size();
        if (n>1 && straight(out.left[n-2],out.left[n-1],l) && straight(out.right[n-2],out.right[n-1],r)) {
            out.left.back()=l; out.right.back()=r;
        } else { out.left.push_back(l); out.right.push_back(r); }
    }
    return out;
}

struct Box {
    double x0=1e300, z0=1e300, x1=-1e300, z1=-1e300;
    template<class P> void Add(const P& p) {
        x0=std::min(x0,p.x); x1=std::max(x1,p.x); z0=std::min(z0,p.z); z1=std::max(z1,p.z);
    }
    bool Near(const Box& b,double d) const { return b.x1>=x0-d && b.x0<=x1+d && b.z1>=z0-d && b.z0<=z1+d; }
};

// The design around one pad or road that its side slopes must stop at.
class Neighbours {
public:
    // A slope gets at most `reach` out, and only a surface nearer than that to it matters.
    Neighbours(const Box& area,double reach) : area_(area), far_(2*reach+.01) {}
    bool Empty() const { return surfaces_.empty(); }
    void Add(const std::vector<Edge>& own) {
        Surface s;
        for (const auto& e : own) Put(s,e.a,e.b);
        surfaces_.push_back(std::move(s));
    }
    void Add(const stake::Feature& pad) {
        if (!pad.pad || pad.unlinked || pad.pts.empty()) return;
        Box box;
        for (const auto& q : pad.pts) box.Add(q);
        if (!area_.Near(box,far_)) return;
        Surface s;
        s.pad=&pad;                             // kept even with every edge out of reach: it can surround this one
        for (const auto& e : Boundary(pad)) Put(s,e.a,e.b);
        s.box=box;
        surfaces_.push_back(std::move(s));
    }
    void Add(const Ribbon& road) {
        Surface s;
        const auto &l=road.left, &r=road.right;
        for (size_t i=1;i<l.size();++i) {
            Box box;
            for (const auto* p : {&l[i-1],&l[i],&r[i-1],&r[i]}) box.Add(*p);
            if (!area_.Near(box,far_)) continue;
            s.box.Add(stake::P{box.x0,box.z0}); s.box.Add(stake::P{box.x1,box.z1});
            s.quads.push_back({l[i-1],r[i-1],r[i],l[i]});
            Put(s,l[i-1],l[i]); Put(s,r[i-1],r[i]);
        }
        if (s.quads.empty()) return;
        if (!road.closed) { Put(s,l.front(),r.front()); Put(s,l.back(),r.back()); }
        surfaces_.push_back(std::move(s));
    }
    // How far a slope can run from here before another edge or shoulder is nearer. 0 on or beside another surface.
    double Limit(const bank::Edge& p,double dx,double dz,double reach) const {
        Box here;
        here.Add(p);
        for (const auto& s : surfaces_)
            if (here.Near(s.box,2*kTouch) && s.Covers(p.x+dx*kTouch,p.z+dz*kTouch)) return 0;
        for (const auto& s : surfaces_) {
            if (!here.Near(s.box,2*reach)) continue;
            for (const auto& line : s.lines) {
                // The distance changes no faster than the slope advances, so once nearer it stays nearer.
                auto clear=[&](double d) { return line.Distance(p.x+dx*d,p.z+dz*d)>=d-1e-6; };
                if (clear(reach)) continue;
                if (!clear(kTouch)) return 0;
                double lo=kTouch;
                while (reach-lo>1e-4) { const double mid=(lo+reach)*.5; (clear(mid) ? lo : reach)=mid; }
                reach=lo;
            }
        }
        return reach;
    }
private:
    struct Line {
        double ax,az,vx,vz,n;
        double Distance(double x,double z) const {
            const double t=n>0 ? std::clamp(((x-ax)*vx+(z-az)*vz)/n,0.,1.) : 0;
            return std::hypot(x-ax-vx*t,z-az-vz*t);
        }
    };
    struct Surface {
        Box box;
        std::vector<Line> lines;
        const stake::Feature* pad=nullptr;
        std::vector<std::array<bank::Edge,4>> quads;        // a road's top
        bool Covers(double x,double z) const {
            double y;
            if (pad) return stake::PadTop(*pad,x,z,&y);
            auto in=[&](const bank::Edge& a,const bank::Edge& b,const bank::Edge& c) {
                auto side=[&](const bank::Edge& p,const bank::Edge& q) { return (q.x-p.x)*(z-p.z)-(q.z-p.z)*(x-p.x); };
                const double u=side(a,b), v=side(b,c), w=side(c,a);
                return std::abs(u+v+w)>1e-9 && ((u>=0 && v>=0 && w>=0) || (u<=0 && v<=0 && w<=0));
            };
            for (const auto& q : quads) if (in(q[0],q[1],q[2]) || in(q[0],q[2],q[3])) return true;
            return false;
        }
    };
    template<class P> void Put(Surface& s,const P& a,const P& b) const {
        Box box;
        box.Add(a); box.Add(b);
        if (!area_.Near(box,far_)) return;
        s.box.Add(a); s.box.Add(b);
        const double vx=b.x-a.x, vz=b.z-a.z;
        s.lines.push_back({a.x,a.z,vx,vz,vx*vx+vz*vz});
    }
    Box area_;
    double far_;
    std::vector<Surface> surfaces_;
};

// Where a road's own side slopes stop for the pads near it.
struct RoadClip {
    struct Side {
        double reach=0;                         // 0: this shoulder is on or beside a pad
        double turn=NAN, turnReach=0;           // the station since the last one where the shoulder leaves or enters a pad
    };
    double reach=0, lo=0, hi=0;                 // for a road drawn from station lo to hi
    std::vector<std::array<Side,2>> at;         // left and right at each of the road's stations. Empty: no pad near.
    double Reach(int i,int side) const { return at.empty() ? reach : at[size_t(i)][side].reach; }
    // The faces of one shoulder between stations i-1 and i. trace(station,reach): the section there.
    template<class Trace,class Emit>
    void Between(int i,int side,const Section& from,const Section& to,Trace trace,Emit emit) const {
        if (at.empty()) { emit(from,to,true); return; }
        const auto &was=at[size_t(i)-1][side], &now=at[size_t(i)][side];
        // Along the line where a pad's face takes over there is no contact to draw.
        auto join=[&](const Section& a,double ra,const Section& b,double rb) {
            auto seam=[&](const Section& s,double r) { return r<reach && s.length>=r-1e-9; };
            emit(a,b,!(seam(a,ra) && seam(b,rb)));
        };
        if (std::isnan(now.turn)) { join(from,was.reach,to,now.reach); return; }
        const auto cut=trace(now.turn,now.turnReach);
        if (was.reach>0) join(from,was.reach,cut,now.turnReach);
        else join(cut,now.turnReach,to,now.reach);
    }
};
inline RoadClip ClipRoad(const std::vector<stake::Feature>& f,const bank::Surface& road,double width,double reach) {
    RoadClip out;
    out.reach=reach;
    const Stations stations(road);
    out.lo=stations.lo; out.hi=stations.hi;
    const auto ribbon=RoadRibbon(road,width);
    if (stations.n<0 || ribbon.left.empty() || !(reach>0)) return out;
    Box area;
    for (const auto* side : {&ribbon.left,&ribbon.right}) for (const auto& p : *side) area.Add(p);
    Neighbours pads(area,reach);
    for (const auto& pad : f) pads.Add(pad);
    if (pads.Empty()) return out;
    bank::StationCursor cursor(road);
    auto limit=[&](double at,int side) {
        bank::Edge l,r;
        if (!cursor.Edges(at,bank::WidthAt(road,at,width)*.5,&l,&r)) return 0.;
        const double across=std::hypot(l.x-r.x,l.z-r.z);
        if (across<1e-6) return 0.;
        const double dx=(l.x-r.x)/across, dz=(l.z-r.z)/across;
        const double d=side ? pads.Limit(r,-dx,-dz,reach) : pads.Limit(l,dx,dz,reach);
        return d>kTouch ? d : 0;
    };
    out.at.resize(size_t(stations.n)+1);
    for (int i=0;i<=stations.n;++i) for (int side=0;side<2;++side) {
        auto& now=out.at[size_t(i)][side];
        now.reach=limit(stations.At(i),side);
        if (!i) continue;
        const double was=out.at[size_t(i)-1][side].reach;
        if ((was>0)==(now.reach>0)) continue;
        double open=stations.At(was>0 ? i-1 : i), shut=stations.At(was>0 ? i : i-1);
        now.turnReach=std::max(was,now.reach);
        while (std::abs(open-shut)>1e-3) {
            const double mid=(open+shut)*.5, d=limit(mid,side);
            if (d>0) { open=mid; now.turnReach=d; } else shut=mid;
        }
        now.turn=open;
    }
    return out;
}

// roads: the ribbon of each road by feature index
inline std::vector<Face> Build(const std::vector<stake::Feature>& f, size_t self, const eg::Grid& grid, Settings settings,
                               const std::vector<Ribbon>& roads) {
    std::vector<Face> out;
    if (self>=f.size() || !settings.Enabled()) return out;
    const auto edges=Boundary(f[self]);
    if (edges.empty()) return out;
    Box area;
    for (const auto& e : edges) { area.Add(e.a); area.Add(e.b); }
    Neighbours others(area,settings.reach);
    others.Add(edges);
    for (size_t i=0;i<f.size();++i) if (i!=self) others.Add(f[i]);
    for (const auto& road : roads) others.Add(road);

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
