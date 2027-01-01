// Debug journal only. Read the same fields printed by state.txt.
// These are game input channels, not key states, actuator commands or forces.
#pragma once
#include "grade_vehicle.h"
#include "stakeless.h"
#include "evidence.h"

namespace loader_diagnostic {
inline bool Layout() {
    if (dtg::Staging()) {
        // The dump loop uses the same index for site.machines and site.inputs.
        // Its loader lookup returns the matching machine from the native loader list.
        return dtg::g_machShift==0x30 &&
            grade_vehicle::MountLayout() && trial::Supported() &&
            dtg::Is(0x105E981,"498d8620180100") &&
            dtg::Is(0x105E9F2,"488b8c24d00100004889f2e89e6a9d00488b8c24a80300004989f0") &&
            dtg::Is(0x1063575,"493bb6081a01000f82b60a0000") &&
            dtg::Is(0x1064038,"4869eee80000004903ae001a0100488d157bf2bb00") &&
            dtg::Is(0x106415A,"c5825a450cc5f913442428c5825a4508c5f913442420") &&
            dtg::Is(0xC336B3,"488b81a8e700004c8b48084989d34d85c90f849d0100004c8b00") &&
            dtg::Is(0xC33873,"498b0cd0c5fe6fca4939cb0f847c010000") &&
            dtg::Is(0x1060F2B,"4889da4c89f1e83aadbcff4885c07448c57a102d7147bc00c5925980b8130000488d15101bbc00c51259a8b4130000") &&
            dtg::Is(0x1C256B4,"e12e6542") && // radians to degrees
            dtg::Is(0x1062FED,"440fb683ec050000") &&
            dtg::Is(0x1063027,"c5825a83f00500004584c0740e4531c980bbd40c000002410f94c1");
    }
    // The dump loop uses the same index for site.machines and site.inputs.
    // Its loader lookup returns the matching machine from the native loader list.
    return dtg::g_b==&dtg::kPublic && dtg::g_machShift==0x30 &&
        grade_vehicle::MountLayout() && trial::Supported() &&
        dtg::Is(0x116D945,"498d8760570100") &&
        dtg::Is(0x116D978,"488b8c24480100004889f2e87863a7004c8b48084989f04889c3") &&
        dtg::Is(0x116F961,"493bb7605901000f82ee200000") &&
        dtg::Is(0x1171A5C,"4c69eee40000004d03af58590100488d15efedcc00") &&
        dtg::Is(0x1171B83,"c4c14a5a450cc5f913442428c4c14a5a4508c5f913442420") &&
        dtg::Is(0xD0CF73,"488b81d81b01004c8b48084989d34d85c90f849d0100004c8b00") &&
        dtg::Is(0xD0D133,"498b0cd0c5fe6fca4939cb0f847c010000") &&
        dtg::Is(0x116E212,"4889da4c89f9e853edb9ff4885c07448c57a1005d649cd00c5ba5980b8130000488d15c11dcd00c53a5980b4130000") &&
        dtg::Is(0x1E42C00,"e12e6542") && // radians to degrees
        dtg::Is(0x116EDA3,"440fb683ec050000") &&
        dtg::Is(0x116EDEE,"c5ca5a83f00500004584c0740b80bbd40c000002410f94c1");
}
inline bool NativeLoader(uintptr_t site,uintptr_t machine) {
    uintptr_t registry=0,list=0;
    uint64_t count=0;
    if (!dtg::SupportedBuild() || !dtg::Rd(site+dtg::g_b->loaderRegistry,&registry) || !registry ||
        !dtg::Rd(registry,&list) || !list || !dtg::Rd(registry+8,&count) || count>4096) return false;
    for (uint64_t i=0;i<count;++i) {
        uintptr_t item=0;
        if (!dtg::Rd(list+i*8,&item)) return false;
        if (item==machine) return true;
    }
    return false;
}
// Called on the frame thread after validating the build and the local solo seat.
// The pose reader is injectable for offline replay. Never retain game pointers.
template<class Pose>
inline bool Sample(uintptr_t site,uintptr_t machine,const std::string& name,uint64_t now,
                   Pose pose,evidence::Object& out) {
    using dtg::Rd;
    int seat=-1, pending=0;
    uint8_t online=1,holding=0,driver=0;
    uintptr_t inputs=0,tool=0;
    uint64_t count=0;
    char attachment[224]{};
    if (!site || !machine || !dtg::SupportedBuild() || !dtg::g_ml || !dtg::g_ml->MachineName ||
        !Rd(site+dtg::g_b->online,&online) || online || !Rd(site+dtg::g_b->pending,&pending) || pending!=-1 ||
        !Rd(site+dtg::g_b->seat,&seat) || seat<0 || dtg::MachineAt(site,seat)!=machine ||
        grade_vehicle::Vehicle(site)!=machine || !NativeLoader(site,machine) ||
        !grade_vehicle::Mounted(site,machine,tool) || !tool ||
        !dtg::g_ml->MachineName(tool,attachment,sizeof attachment) ||
        std::string_view(attachment)!="large_loader_bucket" ||
        !Rd(site+dtg::g_b->inputs,&inputs) || !inputs || !Rd(site+dtg::g_b->inputs+8,&count) || count>4096 || uint64_t(seat)>=count)
        return false;
    const auto row=inputs+uintptr_t(seat)*dtg::g_b->inputStride;
    float lift=0,tilt=0,arm=0,curl=0,holdY=0;
    trial::Edge e{};
    if (!Rd(row+8,&lift) || !Rd(row+12,&tilt) || !(std::abs(lift)<=1 && std::abs(tilt)<=1) ||
        !Rd(machine+0x13B4,&arm) || !Rd(machine+0x13B8,&curl) ||
        !Rd(machine+0x5EC,&holding) || holding>1 ||
        // state.txt only consults the engagement byte when holding.
        (holding && (!Rd(machine+0xCD4,&driver) || !Rd(machine+0x5F0,&holdY) || !std::isfinite(holdY))) ||
        !pose(machine,&e) || !trial::Valid(e) || std::abs(e.width-2.7198f)>.01f) return false;
    // Stock large_loader [arm] limits with one degree of tolerance.
    constexpr float degrees=57.29578f;
    arm*=degrees; curl*=degrees;
    if (!(arm>=-42.075f && arm<=44.925f && curl>=-56 && curl<=46)) return false;
    out.Add("mono_ms",now).Add("machine","large_loader").Add("machine_instance",name).Add("seat",seat).Add("attachment",attachment)
       .Add("source","state.txt:input,joints,grade_hold").Add("edge_source","live_pose")
       .Add("lift_input",lift).Add("tilt_input",tilt).Add("lift_deg",arm).Add("tilt_deg",curl)
       .Add("native_hold",holding!=0).Add("hold_engaged",holding!=0 && driver==2)
       .Add("edge_x_m",e.x).Add("edge_y_m",e.y).Add("edge_z_m",e.z)
       .Add("width_m",e.width).Add("tip_delta_m",e.width*e.dy);
    if (holding) out.Add("hold_y_m",holdY);
    return true;
}
} // namespace loader_diagnostic
