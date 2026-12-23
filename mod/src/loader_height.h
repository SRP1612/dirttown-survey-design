#pragma once
#include "contour_control.h"
#include "loader_diagnostic.h"

// Private, single-approach height test. No automatic profile or saved preference.
// Normal Detect/Install still return guidance for every wheel loader.
namespace loader_height {
using namespace contour;
inline bool Requested(bool debug) {
    char value[32]{};
    const auto n=debug ? GetEnvironmentVariableA("SD_LOADER_HEIGHT_TEST",value,sizeof value) : 0;
    return n && n<sizeof value && std::string_view(value,n)=="arm-only-v1";
}
inline bool Layout() {
    // Public 27535554. +8/+C are paired in that order before native Hold.
    // After Hold, low/high go to XMM2/XMM3. The step scales XMM2 by lift
    // rate and dt when float is off. HookCall checks the original call target.
    return loader_diagnostic::Layout() &&
        dtg::Is(0x3BC179,"c5fa104d00") && dtg::Is(0x3BC9D0,"c5fa104504") &&
        dtg::Is(0x3B2190,"4883ec58488b81a01000004989d14885") &&
        dtg::Is(0x3BC40B,"c5fa104508c4417810d5c5782fe87704c5225dd0c5fa10450c") &&
        dtg::Is(0x3BC441,"c52814d1") && dtg::Is(0x3BC527,"c578139370140000c57a11ab78140000") &&
        dtg::Is(0x3BC75D,"c5f96ed6c5f857c048c1ee20c5f82e83e8060000c5f96ede") &&
        dtg::Is(0x3BC803,"c5fa114424284889fa4889d9c57a11442430c57a116c2420") &&
        dtg::Is(0x3BACD0,"4157415641554154555756534881ecd8") &&
        dtg::Is(0x3BAD58,"c57810e2c5f810fb") && dtg::Is(0x3BB340,"c4411a59f6");
}
inline bool Stock(uintptr_t site,uintptr_t m,uintptr_t& tool) {
    uintptr_t table=0,tick=0,pose=0;
    char name[224]{};
    const auto base=uintptr_t(dtg::g_ib);
    return site && m && Layout() && Vehicle(site)==m && loader_diagnostic::NativeLoader(site,m) &&
        dtg::Rd(m,&table) && table==base+0x1F41C30 &&
        dtg::Rd(table+0x18,&tick) && tick==base+0x3BBF40 &&
        dtg::Rd(table+0x278,&pose) && pose==base+0x3B2190 &&
        grade_vehicle::Mounted(site,m,tool) && tool && dtg::g_ml->MachineName &&
        dtg::g_ml->MachineName(tool,name,sizeof name) && std::string_view(name)=="large_loader_bucket";
}
inline bool Near(const trial::Edge& e,const trial::Errors& err) {
    const double gap=Clearance(err);
    return trial::Valid(e) && std::abs(e.width-2.7198f)<=.01f && std::abs(e.dy*e.width)<=.025 &&
        std::abs(gap)<=.12 && std::abs(err.centre-gap)<=.025 &&
        std::abs(err.plus-gap)<=.025 && std::abs(err.minus-gap)<=.025;
}
inline Stop Guard(const Session& s,float lift,float tilt,float aux) {
    const auto site=s.run->site,m=s.run->machine;
    int seat=-1,mode=0,pending=0;
    uint8_t online=1,floating=1;
    uintptr_t tool=0,inputs=0;
    uint64_t count=0;
    float throttle=0,steer=0;
    float rawLift=0,rawTilt=0;
    if (dtg::g_b!=&dtg::kPublic || !site || !m || !s.run->project || s.mode!=Mode::Elevation ||
        !dtg::Rd(site+0x163B8,&online) || online || !dtg::Rd(site+0x15E28,&pending) || pending!=-1 ||
        !dtg::Rd(site+dtg::kPublic.seat,&seat) || seat<0 || dtg::MachineAt(site,seat)!=m ||
        !dtg::Rd(site+dtg::kPublic.seat+4,&mode) || mode!=2 ||
        !dtg::Rd(site+0x15958,&inputs) || !inputs || !dtg::Rd(site+0x15960,&count) ||
        count>4096 || uint64_t(seat)>=count) return Stop::Seat;
    if (!s.mountedTool || !grade_vehicle::Mounted(site,m,tool) || tool!=s.mountedTool) return Stop::Pose;
    const auto row=inputs+uintptr_t(seat)*0xE4;
    if (!dtg::Rd(row,&throttle) || throttle!=0 || !dtg::Rd(row+4,&steer) || steer!=0 ||
        !dtg::Rd(m+0xCFC,&floating) || floating || !dtg::Rd(m+0x1470,&rawLift) ||
        !dtg::Rd(m+0x1474,&rawTilt) || rawLift!=0 || rawTilt!=0 ||
        lift!=0 || tilt!=0 || aux!=0) return Stop::Manual;
    return Stop::None;
}
inline Stop Correction(Session& s,float dt,float& command) {
    trial::Edge edge{};
    trial::Errors err{};
    if (!trial::Pose(s.run->machine,&edge)) return Stop::Pose;
    if (!trial::Sample(*s.run,edge,0,&err)) return Stop::Coverage;
    auto& a=s.loader;
    const double gap=Clearance(err),distance=std::abs(gap);
    s.lift=float(-gap);
    if (!Near(edge,err) || std::hypot(edge.x-a.anchor.x,edge.z-a.anchor.z)>.12 ||
        std::hypot(edge.dx-a.anchor.dx,edge.dz-a.anchor.dz)>.015) return Stop::Guard;
    a.elapsed+=dt;
    if (a.elapsed>2.5) return Stop::Guard;
    if (!a.direction) {
        // Require a quiet approach before sending even the first command.
        if (std::hypot(edge.x-a.anchor.x,edge.z-a.anchor.z)>.01 ||
            std::abs(edge.y-a.anchor.y)>.005) return Stop::Guard;
        if (a.elapsed<.15) return Stop::None;
        a.direction=gap>0 ? -1 : 1;
        a.best=distance;
        a.progressAt=a.elapsed;
    }
    if (distance<=.012) return Stop::Settled;
    if (a.direction*gap>=0 || distance>a.best+.008 || a.elapsed-a.progressAt>.45) return Stop::Guard;
    if (distance<=a.best-.002) { a.best=distance; a.progressAt=a.elapsed; }
    // One approach only. No reversal, integral, powered reacquisition or curl.
    command=float(a.direction*std::min({.12,2.0*distance,.6*(a.elapsed-.15)}));
    return Stop::None;
}

using Step=void (*)(uintptr_t,uintptr_t,float,float,float,float,float);
inline Step original=nullptr;
inline void Drive(uintptr_t m,uintptr_t world,float lift,float tilt,float aux,float speed,float dt) {
    auto s=active.load();
    if (s && Matches(*s,m,Driver::Loader)) {
        const auto now=GetTickCount64();
        s->inputLift=lift; s->inputTilt=tilt; s->loader.output=0;
        float command=0;
        auto stop=Guard(*s,lift,tilt,aux);
        if (stop==Stop::None && (!(dt>0 && dt<=.05f && speed>0 && speed<=1) ||
            now-s->start>4000 || now-std::max(s->start,s->last.load())>300)) stop=Stop::Guard;
        if (stop==Stop::None && Available(*s)) {
            stop=Correction(*s,dt,command);
            s->last=now; ++s->updates;
        }
        if (stop!=Stop::None) s->Cancel(stop);
        else if (command!=0 && s->stopped==Stop::None && active.load()==s) {
            lift=command;
            s->loader.output=command;
            ++s->loader.commands;
        }
    }
    original(m,world,lift,tilt,aux,speed,dt);
}
inline Driver Install(const MLApi* api,const char* mod) {
    if (!api || api->version<5 || !api->HookCall || !Layout()) return Driver::None;
    if (!original && !(api->HookCall(mod,0x3BC81B,0x3BACD0,(void*)Drive,(void**)&original) && original))
        return Driver::None;
    return Driver::Loader;
}
inline void Record(evidence::Object& row,const Session& s) {
    row.Add("sd_lift_command",s.loader.output.load()).Add("sd_lift_steps",s.loader.commands.load())
       .Add("sd_lift_error_m",s.lift.load());
}
} // namespace loader_height
