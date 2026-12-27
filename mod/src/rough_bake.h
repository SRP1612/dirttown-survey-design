#pragma once
#include "bake_sections.h"
#include "design_tools.h"

// A pad interpolates planes between rounded game marks. Checking stake
// heights alone misses the crown between edges and a crest between rows.
// Compare each triangle with the finished design only where the two overlap.
namespace rough_bake {
inline constexpr const char* kRefusal="Rough pad could cut below the finish. Try a shorter section or track the road directly.";
struct Plane {
    double x,z,y,dx,dz;
    double At(double px,double pz) const {return y+dx*(px-x)+dz*(pz-z);}
};
// Between two knots the finished height at a fixed offset is at most cubic
// (grade parabola, linear bank, cubic leg easing), and each side is linear.
// Four samples give it exactly, with bounds on its size and derivatives.
struct Cubic {
    double c0=0,c1=0,c2=0,c3=0; // of 0..1 along the interval
    double most=0,slope=0,curve=0; // largest value, and derivatives per metre
    Cubic()=default;
    Cubic(const double (&f)[4],double length) {
        c0=f[0];
        c1=(-11*f[0]+18*f[1]-9*f[2]+2*f[3])/2;
        c2=(18*f[0]-45*f[1]+36*f[2]-9*f[3])/2;
        c3=(-9*f[0]+27*f[1]-27*f[2]+9*f[3])/2;
        const double bend=2*std::abs(c2)+6*std::abs(c3);
        for (double v:f) most=std::max(most,std::abs(v));
        most+=bend/72;
        slope=(std::abs(c1)+2*std::abs(c2)+3*std::abs(c3))/length;
        curve=bend/(length*length);
    }
    double At(double t) const {return c0+t*(c1+t*(c2+t*c3));}
};
struct Place {double x,z,tx,tz;};
// The finished road between two knots, on one tangent or one bend.
struct Cell {
    const bank::El* el=nullptr;
    double from=0,length=0;
    Cubic y,leftSlope,rightSlope,left,right;
    double reach=0;           // the wider side
    Place start{},end{};      // cross-sections closing the cell
    double x=0,z=0,radius=0;  // a circle around it
    Place At(double station,double off) const {
        const double u=station-el->s0;
        Place p;
        if (el->arc) bank::ArcAt(*el,u/el->R,&p.x,&p.z,&p.tx,&p.tz);
        else p={el->ax+el->tx*u,el->az+el->tz*u,el->tx,el->tz};
        p.x-=p.tz*off;p.z+=p.tx*off;
        return p;
    }
    // Station within the cell as 0..1, and the offset to the left of travel.
    void Foot(double px,double pz,double* t,double* off) const {
        if (!el->arc) {
            const double dx=px-el->ax,dz=pz-el->az;
            *t=(el->s0+dx*el->tx+dz*el->tz-from)/length;
            *off=dz*el->tx-dx*el->tz;
            return;
        }
        const double dx=px-el->cx,dz=pz-el->cz,middle=from+length*.5;
        const double turn=el->turn*(std::atan2(dz,dx)-el->a0)-(middle-el->s0)/el->R;
        *t=.5+el->R*std::remainder(turn,2*align::kPi)/length;
        *off=el->turn*(el->R-std::hypot(dx,dz));
    }
};
inline bool MakeCell(const bank::Surface& finish,double width,const bank::El& el,double from,double to,Cell& c) {
    c.el=&el;c.from=from;c.length=to-from;
    double y[4],left[4],right[4],l[4],r[4];
    for (int i=0;i<4;++i) {
        const double at=std::lerp(from,to,i/3.);
        double x,z,tx,tz;
        if (!bank::At(finish,at,&x,&z,&y[i],&tx,&tz)) return false;
        const auto q=bank::LanesAt(finish,at);
        const auto sides=bank::SidesAt(finish,at,width);
        left[i]=q.left;right[i]=q.right;l[i]=sides.Left();r[i]=sides.Right();
        if (!std::isfinite(y[i]+q.left+q.right+l[i]+r[i])) return false;
    }
    c.y={y,c.length};
    c.leftSlope={left,c.length};c.rightSlope={right,c.length};
    c.left={l,c.length};c.right={r,c.length};
    c.reach=std::max(c.left.most,c.right.most);
    c.start=c.At(from,0);c.end=c.At(to,0);
    const auto middle=c.At(from+c.length*.5,0);
    c.x=middle.x;c.z=middle.z;c.radius=c.length*.5+c.reach;
    return true;
}
// Heights and positions are floats in the game. Allow the rounding of one
// float, a few microns, and nothing else: 10.04 is stored just below 10.04.
inline double Ulp(double v) {
    const float f=std::abs(float(v));
    return double(std::nextafter(f,std::numeric_limits<float>::infinity()))-f;
}

// One line through the overlap: how far the finish stands above the triangle
// and N distances that are negative outside the overlap.
template<size_t N> struct Probe {double gap;std::array<double,N> inside;};
template<size_t N> struct Bends {double gap;std::array<double,N> inside;}; // most curvature of each
// True only when the finish is proven not to stand above the triangle anywhere on [a,b]
// that lies in the overlap. at(t) returns a Probe and bends(a,b) bounds its curvature.
template<size_t N,class At,class Bound>
bool Under(const At& at,const Bound& bends,double a,double b,double slack,int& budget,int depth=40) {
    for (;;) {
        if (--budget<0) return false;
        const Bends<N> most=bends(a,b);
        const double h=b-a;
        auto first=at(a),last=at(b);
        // Drop the ends that are certainly outside. A curve stays within
        // curvature * h^2 / 8 of its chord.
        double lo=a,hi=b;
        for (size_t i=0;i<N;++i) {
            const double bump=most.inside[i]*h*h/8,u=first.inside[i]+bump,v=last.inside[i]+bump;
            if (u<0 && v<0) return true;
            if (u<0) lo=std::max(lo,a+h*u/(u-v));
            else if (v<0) hi=std::min(hi,b-h*v/(v-u));
        }
        if (lo>hi) return true;
        if (hi-lo<.5*h && depth>0) {a=lo;b=hi;--depth;continue;}
        first=at(lo);last=at(hi);
        const double bend=most.gap*(hi-lo)*(hi-lo)/2,rise=last.gap-first.gap;
        double top=std::max(first.gap,last.gap);
        if (bend>std::abs(rise)) top=(first.gap+last.gap)/2+bend/4+rise*rise/(4*bend);
        if (top<=slack) return true;
        const double middle=(lo+hi)/2;
        auto centre=at(middle);
        for (const auto* p:{&first,&last,&centre})
            if (p->gap>slack && std::all_of(p->inside.begin(),p->inside.end(),[](double d){return d>=0;})) return false;
        if (depth<=0 || hi-lo<1e-7) return false;
        if (!Under<N>(at,bends,lo,middle,slack,budget,depth-1)) return false;
        a=middle;b=hi;--depth;
    }
}
// Across one lane at one station both surfaces are straight lines, so their
// largest difference lies on the survey line, a road edge or a triangle side.
inline bool Clears(const Cell& c,const bake::Pt (&t)[3],const Plane& plane,int& budget) {
    const double tilt=std::hypot(plane.dx,plane.dz);
    double height=0,place=0;
    for (const auto& p:t) {
        height=std::max(height,Ulp(p.y));
        place=std::max({place,Ulp(p.x),Ulp(p.z)});
    }
    const double lanes=std::max(c.leftSlope.most,c.rightSlope.most),roll=std::max(c.leftSlope.slope,c.rightSlope.slope);
    const double slack=1e-8+height+place*(tilt+c.y.slope+lanes+roll*c.reach);
    const double cx=(t[0].x+t[1].x+t[2].x)/3,cz=(t[0].z+t[1].z+t[2].z)/3;
    struct Side {double nx,nz,d;} sides[3]; // inward
    for (int i=0;i<3;++i) {
        const auto &a=t[i],&b=t[(i+1)%3];
        const double l=std::hypot(b.x-a.x,b.z-a.z);
        double nx=-(b.z-a.z)/l,nz=(b.x-a.x)/l;
        if ((cx-a.x)*nx+(cz-a.z)*nz<0) {nx=-nx;nz=-nz;}
        sides[i]={nx,nz,a.x*nx+a.z*nz};
    }
    const auto& e=*c.el;
    // The survey line, then each road edge, where it passes through the triangle.
    const Cubic none;
    const struct {const Cubic *off,*lane;double sign;} lines[]={
        {&none,&c.leftSlope,1},{&c.left,&c.leftSlope,1},{&c.right,&c.rightSlope,-1}};
    for (const auto& line:lines) {
        const auto &off=*line.off,&q=*line.lane;
        const double path=off.curve+(e.arc ? (1+off.most/e.R)/e.R+2*off.slope/e.R : 0);
        const Bends<3> most{c.y.curve+q.curve*off.most+2*q.slope*off.slope+q.most*off.curve+tilt*path,{path,path,path}};
        auto at=[&](double station) {
            const double u=(station-c.from)/c.length,o=line.sign*off.At(u);
            const auto p=c.At(station,o);
            Probe<3> r{c.y.At(u)+q.At(u)*o-plane.At(p.x,p.z),{}};
            for (int i=0;i<3;++i) r.inside[i]=p.x*sides[i].nx+p.z*sides[i].nz-sides[i].d;
            return r;
        };
        if (!Under<3>(at,[&](double,double){return most;},c.from,c.from+c.length,slack,budget)) return false;
    }
    // Each triangle side, where it crosses the left lane and then the right.
    for (int i=0;i<3;++i) {
        const auto &a=t[i],&b=t[(i+1)%3];
        const double l=std::hypot(b.x-a.x,b.z-a.z),dx=(b.x-a.x)/l,dz=(b.z-a.z)/l;
        double lo=0,hi=l;
        for (const auto& [end,sign]:{std::pair{&c.start,1.},std::pair{&c.end,-1.}}) {
            const double u=sign*((a.x-end->x)*end->tx+(a.z-end->z)*end->tz),v=sign*(dx*end->tx+dz*end->tz);
            if (u<0 && u+v*l<0) {lo=1;hi=0;break;}
            if (u<0) lo=std::max(lo,-u/v);
            else if (u+v*l<0) hi=std::min(hi,-u/v);
        }
        if (lo>hi) continue;
        auto offset=[&](double s) {
            double u,off;
            c.Foot(a.x+dx*s,a.z+dz*s,&u,&off);
            return std::abs(off);
        };
        for (const double sign:{1.,-1.}) {
            const auto &q=sign>0 ? c.leftSlope : c.rightSlope,&wide=sign>0 ? c.left : c.right;
            auto at=[&](double s) {
                double u,off;
                c.Foot(a.x+dx*s,a.z+dz*s,&u,&off);
                return Probe<2>{c.y.At(u)+q.At(u)*off-plane.At(a.x+dx*s,a.z+dz*s),{sign*off,wide.At(u)-sign*off}};
            };
            // Bounds for the station and offset of a straight line on this cell.
            auto bends=[&](double s0,double s1) {
                double s=std::abs(dx*e.tx+dz*e.tz),o=std::abs(dz*e.tx-dx*e.tz),ss=0,oo=0;
                double widest=std::max({wide.most,offset(s0),offset(s1)});
                if (e.arc) {
                    const double n=std::clamp((e.cx-a.x)*dx+(e.cz-a.z)*dz,s0,s1);
                    const double r=std::max(1e-6,std::hypot(a.x+dx*n-e.cx,a.z+dz*n-e.cz));
                    s=e.R/r;o=1;ss=s/r;oo=1/r;
                    widest=std::max(widest,std::abs(e.R-r));
                }
                return Bends<2>{c.y.curve*s*s+c.y.slope*ss+widest*(q.curve*s*s+q.slope*ss)+2*q.slope*s*o+q.most*oo,
                    {oo,wide.curve*s*s+wide.slope*ss+oo}};
            };
            if (!Under<2>(at,bends,lo,hi,slack,budget)) return false;
        }
    }
    return true;
}
inline bool Protect(const bank::Surface& road,double width,std::vector<bake::Pt>& points,const bake::Tin& tin) {
    if (!road.rough) return true;
    if (road.el.empty() || !(road.total>0) || !(width>0) || road.closed || !tin.oneLoop || tin.tri.empty() || bake::Rows(points)!=2) return false;
    auto finish=road;
    finish.rough=false;
    const double start=road.roadStart,end=road.roadEnd>0 ? road.roadEnd : road.total;
    // Check the entire underlying alignment, even when the selected
    // section starts in a transition or a split overlaps its neighbour.
    std::vector<double> knots{0,road.total,start,end};
    auto add=[&](double u){if (u>0 && u<road.total) knots.push_back(u);};
    for (const auto& e:road.el) add(e.s0);
    for (const auto& w:road.widths) add(w.first);
    for (const auto& g:road.grades) {add(g.station-g.half);add(g.station);add(g.station+g.half);}
    for (const auto& c:road.cv) {
        if (c.e>0 && c.len<=1e-3) return false; // abrupt bank cannot be certified
        add(c.sPC);add(c.sPT);add((c.sPC+c.sPT)/2);add((c.sLevelIn+c.sLevelOut)/2);
        add(c.sLevelIn);add(c.sLevelOut);add(c.sFullIn);add(c.sFullOut);
        add(c.sLevelIn+c.len);add(c.sLevelOut-c.len);
    }
    bake::CrownStations(finish,add);
    for (const auto& f:road.falls) {add(f.start);add(f.end);add(f.start+f.easeIn);add(f.end-f.easeOut);}
    std::sort(knots.begin(),knots.end());
    knots.erase(std::unique(knots.begin(),knots.end()),knots.end());
    std::vector<Cell> cells;
    size_t el=0;
    for (size_t k=1;k<knots.size();++k) {
        const double from=knots[k-1],to=knots[k];
        if (to-from<1e-9) continue; // the same station, worked out two ways
        while (el+1<finish.el.size() && finish.el[el+1].s0<=from) ++el;
        Cell c;
        if (!MakeCell(finish,width,finish.el[el],from,to,c)) return false;
        cells.push_back(c);
    }
    auto marked=points;
    std::vector<double> above; // each stake over the exact Rough design
    for (auto& p:marked) {
        p.x=float(p.x);p.z=float(p.z);p.y=dtools::NativeMark(p.y);
        double design;
        if (!dtools::NativePointInRange(p.x,p.z,p.y) || !bank::Height(road,p.x,p.z,&design)) return false;
        above.push_back(p.y-design);
    }
    // Rebuild at game coordinates. A changed diagonal needs a fresh fit.
    if (bake::PadTin(marked).tri!=tin.tri) return false;
    // Every triangle is tested, including fill beyond a bend: it can still
    // reach the pavement of another leg.
    std::vector<std::vector<size_t>> close(tin.tri.size());
    for (size_t i=0;i<tin.tri.size();++i) {
        const auto &a=marked[tin.tri[i][0]],&b=marked[tin.tri[i][1]],&c=marked[tin.tri[i][2]];
        const double x=(a.x+b.x+c.x)/3,z=(a.z+b.z+c.z)/3;
        const double r=std::max({std::hypot(a.x-x,a.z-z),std::hypot(b.x-x,b.z-z),std::hypot(c.x-x,c.z-z)});
        for (size_t k=0;k<cells.size();++k)
            if (std::hypot(cells[k].x-x,cells[k].z-z)<=cells[k].radius+r+1e-6) close[i].push_back(k);
    }
    // A low triangle may rise by one game mark per stake, once. Raise its whole
    // face first. If that stands too high, raise only its lowest stake in turn.
    for (const bool whole:{true,false}) {
        auto trial=marked;
        int budget=500000;
        std::vector<bool> raised(trial.size()),dirty(tin.tri.size(),true);
        for (;;) {
            std::set<size_t> up;
            for (size_t i=0;i<tin.tri.size();++i) {
                if (!dirty[i]) continue;
                const auto& t=tin.tri[i];
                const bake::Pt corner[3]={trial[t[0]],trial[t[1]],trial[t[2]]};
                const auto &a=corner[0],&b=corner[1],&c=corner[2];
                const double det=(b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);
                if (!(std::abs(det)>1e-10)) return false;
                const Plane plane{a.x,a.z,a.y,((b.y-a.y)*(c.z-a.z)-(c.y-a.y)*(b.z-a.z))/det,
                    ((c.y-a.y)*(b.x-a.x)-(b.y-a.y)*(c.x-a.x))/det};
                if (std::all_of(close[i].begin(),close[i].end(),[&](size_t k){return Clears(cells[k],corner,plane,budget);})) continue;
                if (budget<0) return false;
                int lowest=-1;
                for (int index:t) {
                    if (raised[index]) continue;
                    if (whole) up.insert(size_t(index));
                    if (lowest<0 || above[index]<above[lowest]) lowest=index;
                }
                if (lowest<0) return false; // still below the finish with every stake up
                up.insert(size_t(lowest));
            }
            if (up.empty()) break;
            for (size_t index:up) {
                auto& p=trial[index];
                p.y=dtools::NativeMark(p.y+.02);
                if (!dtools::NativePointInRange(p.x,p.z,p.y)) return false;
                raised[index]=true;
            }
            for (size_t i=0;i<tin.tri.size();++i) {
                const auto& t=tin.tri[i];
                dirty[i]=std::any_of(t.begin(),t.end(),[&](int index){return up.contains(size_t(index));});
            }
        }
        if (!bake::Verify(road,trial,tin,width,.02,start,end,&raised).ok) continue;
        points.swap(trial);
        return true;
    }
    return false;
}
// Checks only a complete chosen split, never speculative search nodes. The fewest
// stakes can leave a triangle too flat for a rolling bank, so try closer ones before
// refusing. `limit` is the most colours the road may use.
template<class Dense>
bool ProtectPlan(const bank::Surface& road,double width,bake_sections::Plan& plan,Dense dense,
                 double gapM,const std::vector<gap::Pt>& occupied,size_t colours,size_t limit) {
    auto clear=[&](std::vector<bake_sections::Pad>& pads) {
        return !pads.empty() && std::all_of(pads.begin(),pads.end(),[&](auto& pad){return Protect(road,width,pad.points,pad.tin);});
    };
    if (!road.rough || clear(plan.pads)) return true;
    auto closer=dense();
    if (closer.empty()) return false;
    auto other=bake_sections::Divide(road,width,std::move(closer),gapM,occupied,colours);
    if (other.pads.size()>limit || !clear(other.pads)) return false;
    plan=std::move(other);
    return true;
}
} // namespace rough_bake
