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
inline bool Check(uintptr_t machine,int expected,const trial::Edge& e) {
    if (!machine || expected<0 || expected>=128 || dtg::g_b!=&dtg::kPublic || !dtg::g_ib) return false;
    static const bool layout=trial::blade_midpoint::Layout();
    if (!layout) return false;
    uintptr_t def=0,bodies=0;
    int index=-1;
    uint8_t mounted=0;
    if (!dtg::Rd(machine+0x1D70,&def) || !def || !dtg::Rd(def+0x1068,&mounted) || mounted ||
        !dtg::Rd(def+0x1064,&index) || index!=expected ||
        !dtg::Rd(machine+0x1D80,&bodies) || !bodies) return false;
    const auto body=bodies+index*0x100;
    struct Column {float x,y,z;} axis;
    Vec origin{};
    return dtg::Rd(body+0x20,&axis) && dtg::Rd(body+0x60,&origin) &&
        Centred(e,origin,{axis.x,axis.y,axis.z});
}
} // namespace vehicle_geometry
