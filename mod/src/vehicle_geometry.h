#pragma once
#include "stakeless.h"

namespace vehicle_geometry {
using trial::blade_midpoint::Vec;
struct Line {
    Vec minus,centre,plus;
};
inline Line Points(const trial::Edge& e) {
    const double r=e.width*.5;
    return {{e.x-r*e.dx,e.y-r*e.dy,e.z-r*e.dz},{e.x,e.y,e.z},
            {e.x+r*e.dx,e.y+r*e.dy,e.z+r*e.dz}};
}
// These fixed buckets have no native grade edge. Only the exact reviewed
// definition and step script can use the tooth estimate, never powered lift.
struct ToothProfile {
    Vec stickOrigin, bucketOrigin, tip;
    float width;
    using Frame=trial::blade_midpoint::Frame;
    bool Estimate(const Frame& stick,const Frame& bucket,trial::Edge& out) const {
        if (!stick.Orthonormal() || !bucket.Orthonormal() || !(stick.across.Dot(bucket.across)>.999)) return false;
        // A wrong body index or shifted origin must not brake another tool.
        const auto hinge=trial::scraper_lip::World(stick,{bucketOrigin.x-stickOrigin.x,
            bucketOrigin.y-stickOrigin.y,bucketOrigin.z-stickOrigin.z});
        const auto& p=bucket.origin;
        if (!(std::hypot(hinge.x-p.x,hinge.y-p.y,hinge.z-p.z)<.02)) return false;
        const auto point=trial::scraper_lip::World(bucket,tip);
        const auto& a=bucket.across;
        trial::Edge e{point.x,point.y,point.z,0,float(a.x),float(a.y),float(a.z),0,width};
        if (!trial::Valid(e)) return false;
        out=e;
        return true;
    }
    // Body memory uses the shared definition origin. F8 shows the rebased hinges.
    void Rebase(Frame& stick,Frame& bucket) const {
        stick.origin=trial::scraper_lip::World(stick,stickOrigin);
        bucket.origin=trial::scraper_lip::World(bucket,bucketOrigin);
    }
    bool Read(uintptr_t m,trial::Edge& edge) const {
        using namespace trial::blade_midpoint;
        uintptr_t bodies=0,definition=0;
        size_t count=0;
        Frame stick{},bucket{};
        if (!m || !Layout() || !dtg::Rd(m+0x1D70,&definition) || !definition ||
            !dtg::Rd(definition+0x28,&count) || count!=5 || !dtg::Rd(m+0x1D80,&bodies) ||
            !ReadBody(bodies,3,stick) || !ReadBody(bodies,4,bucket)) return false;
        Rebase(stick,bucket);
        return Estimate(stick,bucket,edge);
    }
};
// R9350 v2 tooth ends in the collision profile, relative to the pivot.
inline constexpr ToothProfile r9350{{-.3906,2.58387,11.034475},{-.3906,2.58387,16.242475},{0,-1.699,4.831},2.9296f};
// CAT 245B ME v32 visible teeth extend about 6 cm past the cab's lip marker.
inline constexpr ToothProfile cat245b{{-.16,6.7551,6.1959},{-.16,3.4471,7.5277},{0,-2.204,-1.310},1.97f};

// A side contact cannot stand in for a midpoint. In particular a bucket
// side wall can become the low point as the carrier rolls on a crossfall.
inline bool Centred(const trial::Edge& e,Vec origin,Vec across) {
    Vec delta{e.x-origin.x,e.y-origin.y,e.z-origin.z};
    return trial::Valid(e) && across.Unit() && across.Dot({e.dx,e.dy,e.dz})>.999 &&
        std::abs(delta.Dot(across))<.005;
}
// Same fixed-edge layout as the shared grade reader. Index must agree
// with the named cutting body in the loaded definition, never a save file.
// lip comes from the matched profile and stays with the session. It never depends on reading the
// machine's name or width again, so a missed name can only stop tracking.
inline bool Check(uintptr_t machine,int expected,const trial::Edge& e,bool lip=false) {
    if (!machine || expected<0 || expected>=128 || !dtg::SupportedBuild() || !dtg::g_ib) return false;
    static const bool layout=trial::blade_midpoint::Layout();
    if (!layout) return false;
    uintptr_t def=0,bodies=0;
    int index=-1;
    uint8_t mounted=0;
    if (!dtg::Rd(machine+0x1D70,&def) || !def || !dtg::Rd(def+dtg::g_b->mounted,&mounted) || mounted ||
        !dtg::Rd(def+dtg::g_b->bodyIndex,&index) || index!=expected ||
        !dtg::Rd(machine+0x1D80,&bodies) || !bodies) return false;
    const auto body=bodies+index*0x100;
    struct Column {float x,y,z;} axis;
    Vec origin{};
    return dtg::Rd(body+0x20,&axis) && dtg::Rd(body+0x60,&origin) &&
        Centred(e,origin,{axis.x,axis.y,axis.z}) &&
        (!lip || trial::scraper_lip::Confirm(machine,e));
}
// The end of a calibration move. It counts as travel only if the edge stopped clear of the ground and
// stayed there, in the same place, until its joint reading was taken.
struct Endpoint {
    trial::Edge stop{};
    bool proven=false;
    void Begin(const trial::Edge& e,bool clear) { stop=e; proven=clear; }
    void Watch(const trial::Edge& e,bool clear) {
        const double turned=e.width*.5*std::hypot(e.dx-stop.dx,e.dy-stop.dy,e.dz-stop.dz);
        if (!clear || !(std::hypot(e.x-stop.x,e.y-stop.y,e.z-stop.z)+turned<=.01)) proven=false;
    }
};
// Probes every 5 cm, well inside the game's 25 cm ground cells, along the edge and just before and behind
// it. A missing reading counts as contact.
template<class Ground>
inline bool ClearOfGround(const trial::Edge& e,Ground ground) {
    const double level=std::hypot(e.dx,e.dz);
    if (!trial::Valid(e) || !(level>.5)) return false;
    const int parts=int(std::ceil(e.width/.05));
    for (int row=-1;row<=1;++row) for (int i=0;i<=parts;++i) {
        const double arm=e.width*(double(i)/parts-.5), off=.15*row;
        float y=0;
        if (!ground(float(e.x+arm*e.dx-off*e.dz/level),float(e.z+arm*e.dz+off*e.dx/level),&y) || !std::isfinite(y) ||
            !(e.y+arm*e.dy-y>=.05)) return false;
    }
    return true;
}
} // namespace vehicle_geometry
