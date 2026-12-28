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
