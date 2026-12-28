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
// R9350 v2 has no grade_hold. The face origin is a reference for the
// profile, not the teeth. Only this reviewed definition uses these offsets.
// Project the five tooth ends onto a straight line across the declared face.
// This estimate is exclusively for manual clearance guidance.
namespace r9350 {
using trial::blade_midpoint::Frame;
inline constexpr float width=2.9296f;
inline bool Estimate(const Frame& stick,const Frame& bucket,trial::Edge& out) {
    if (!stick.Orthonormal() || !bucket.Orthonormal() || !(stick.across.Dot(bucket.across)>.999)) return false;
    // The hinge is 5.208 m along the stick. Reject a stale body index or a
    // shifted physics origin instead of using a frame from another tool.
    const auto hinge=trial::scraper_lip::World(stick,{0,0,5.208});
    const auto& p=bucket.origin;
    if (!(std::hypot(hinge.x-p.x,hinge.y-p.y,hinge.z-p.z)<.02)) return false;
    // cut.face.at - bucket.origin = (0,-.429,.951). Each tooth profile
    // terminates at (up -1.27, forward 3.88) relative to that face.
    const auto point=trial::scraper_lip::World(bucket,{0,-.429-1.27,.951+3.88});
    const auto& a=bucket.across;
    trial::Edge e{point.x,point.y,point.z,0,float(a.x),float(a.y),float(a.z),0,width};
    if (!trial::Valid(e)) return false;
    out=e;
    return true;
}
// Body transforms in memory share the origin of the definition, while F8 dumps
// report each body at its own declared origin. Move both to those hinge points.
// Checked against the running game on 28 December 2026.
inline void Rebase(Frame& stick,Frame& bucket) {
    stick.origin=trial::scraper_lip::World(stick,{-.3906,2.58387,11.034475});
    bucket.origin=trial::scraper_lip::World(bucket,{-.3906,2.58387,16.242475});
}
inline bool Read(uintptr_t m,trial::Edge& edge) {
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
} // namespace r9350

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
    if (!machine || expected<0 || expected>=128 || dtg::g_b!=&dtg::kStaging || !dtg::g_ib) return false;
    static const bool layout=trial::blade_midpoint::Layout();
    if (!layout) return false;
    uintptr_t def=0,bodies=0;
    int index=-1;
    uint8_t mounted=0;
    if (!dtg::Rd(machine+0x1D70,&def) || !def || !dtg::Rd(def+0x1148,&mounted) || mounted ||
        !dtg::Rd(def+0x1144,&index) || index!=expected ||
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
